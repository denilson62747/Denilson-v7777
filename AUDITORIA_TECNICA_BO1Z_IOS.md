# RELATÓRIO TÉCNICO DE AUDITORIA E PROPOSTA DE ARQUITETURA
## Projeto Independente: BO1 Zombies iOS (ARM64)

**Documento:** Auditoria Prévia, Engenharia Reversa e Arquitetura de Portabilidade  
**Data:** 02 de Dezembro de 2026  
**Repositório Base Auditado:** `https://github.com/jplot/bo1z-client`  
**Projetos Correlatos Analisados:** `SwagSoftware/KisakBlack`, `MisaDev4/bo1-zombies-decompiled`, `Zephelinn/BO1-Ascension-ARM64`, `vel.gg/bo1z`  
**Alvo:** Dispositivos Apple iPhone ARM64 (Foco: iPhone 14 Pro / A16 Bionic), compilação via Codemagic CI / GitHub Actions sem máquina local.

---

## 1. ANÁLISE COMPLETA DA ARQUITETURA DO REPOSITÓRIO `jplot/bo1z-client`

O repositório `jplot/bo1z-client` não é um motor de jogo reconstruído do zero, mas sim uma camada de aplicação cliente-servidor (Web/Relay) que encapsula, corrige em nível de bytecode e executa a compilação WebAssembly do motor de Call of Duty: Black Ops 1 criada pelo projeto `vel.gg`.

### 1.1 Divisão dos Subsistemas
* **Front-End (`client/`):**
  * Desenvolvido em **Vue 3** com **TypeScript** e empacotado via **Vite**.
  * Gerencia o ciclo de vida do jogo: menu principal (`menu/`), catálogo de mapas (`catalog.ts`), seleção de idioma (`i18n/`) e orquestração da sessão (`game/session.ts`).
  * Gerencia o download fracionado e streaming de assets via Origin Private File System (**OPFS**), permitindo que arquivos de mapa (`.ff` e packs) sejam armazenados em cache permanente no navegador sem sobrecarregar a memória RAM.
* **Camada de Adaptação do Motor (`client/game/`):**
  * `engine.ts`: Inicia o módulo Emscripten (`KisakBlack-web.mjs`), configura a alocação de memória no `SharedArrayBuffer`, monitora o heartbeat de threads secundárias e gerencia a saída do processo e crash logs.
  * `canvas.ts`: Inicializa o contexto gráfico (WebGL2 ou WebGPU) e controla o redimensionamento dinâmico e o Pointer Lock (captura de mouse).
  * `audio-worklet.ts`: Instancia um `AudioWorkletNode` de baixa latência para drenar o buffer de áudio em anel (`_KB_AudioRing`) do motor C++ diretamente para o subsistema Web Audio do navegador.
  * `input.ts`: Mapeia eventos de teclado, movimento relativo de mouse e botões para o protocolo numérico interno de entrada do motor (`_KB_Input`).
  * `loadbar.ts` & `pack.ts` (**Pack Gate**): Mecanismo crucial que intercepta as chamadas de leitura do motor (`_KB_PackExpect`, `_KB_PackReady`). Permite que o motor inicie a carga do mapa em segundo plano enquanto partes essenciais ainda estão sendo baixadas pela rede.
* **Binário do Motor (`engine/`):**
  * Contém `KisakBlack-web.wasm` (9.2 MB) e o glue code `KisakBlack-web.mjs` (270 KB).
  * O binário é uma compilação de 32 bits (`wasm32-emscripten`) do KisakBlack com adições para modo Zombies do repositório `MisaDev4/bo1-zombies-decompiled`.
  * **Ponto Crítico:** A camada de ponte para navegadores criada pelo `vel.gg` (`websys`, `webd3d`, `websound`) **NÃO possui código-fonte C++ aberto no repositório**. Trata-se de um artefato binário proprietário fechado.
* **Patcher Binário em Tempo de Build (`patch/`):**
  * `wasm.ts` & `engine.ts`: Um desassemblador e reescritor binário de WebAssembly feito em TypeScript.
  * Analisa o arquivo `KisakBlack-web.wasm`, localiza sequências de instruções e pontos de junção de funções internas da engine (`NET_SendPacket`, `NET_GetLoopPacket`, `NET_StringToAdr`, `Sys_IsLANAddress`, `Com_LoadLevelFastFiles`, `CGScr_LoadScripts`, `G_SP_FindActorAnimTree`, `CL_PauseGame`, etc.) e injeta instruções de baixo nível para:
    1. Redirecionar pacotes de rede para o JavaScript via novas funções importadas (`kb_net_send`, `kb_net_recv`).
    2. Impedir que a pausa congele o servidor em partidas multiplayer.
    3. Permitir que clientes sem mapa local inicializado conectem a sessões remotas sincronizando as tabelas de entidades (`zombiemode`) e as árvores de animação dos zumbis (`anim_tree`).
    4. Eliminar chamadas de stack trace JavaScript que consumiam 9% da thread principal em cada atualização de colisão.
* **Servidor de Relé e Cache (`server/`):**
  * Escrito em TypeScript sobre **Fastify**.
  * Provê um relay de sinalização WebRTC (`/signal`) para conectar jogadores P2P e uma ponte UDP (`NET_PORT=3074`) para interconexão com servidores dedicados e clientes fora da Web.
  * Atua como proxy de download e cache de dados de mapas a partir de servidores remotos (`vel.gg`).

---

## 2. O MOTOR C++, O CÓDIGO WEBASSEMBLY E DEPENDÊNCIAS

### 2.1 Identificação do Motor C++
* **Origem da Engine:** Treyarch IW 3.0 / IW 4.0 (derivada da arquitetura id Tech 3 / Quake 3).
* **Bases de Código Fonte Abertas Conhecidas:**
  1. `SwagSoftware/KisakBlack`: Foco na engenharia reversa do executável de Multiplayer (`BlackOpsMP.exe`). Código C++20, voltado originalmente para Win32 / DirectX 9 SDK (June 2010). Licenciado sob **GPL-3.0**.
  2. `MisaDev4/bo1-zombies-decompiled`: Descompilação e reconstrução da lógica específica de Singleplayer / Zombies (`BlackOps.exe`), contendo scripts GSC de zumbis, máquinas de perks, inteligência artificial de IA e entidades de mapas.
* **Características Arquiteturais do Motor Original:**
  * **Arquitetura Estritamente 32-bit (x86):** O motor foi projetado em 2010 assumindo ponteiros de 4 bytes (`sizeof(void*) == 4`). Estruturas internas (`gentity_t`, `cgs_t`, `client_t`), tabelas de ponteiros para FastFiles (`.ff`), alocador linear de hunk e heaps utilizam offsets rígidos com `static_assert` garantindo alinhamento e tamanhos em 32 bits.
  * **Graphics Pipeline:** Direct3D 9 (DX9c), dependente de bibliotecas fixas da Microsoft (`d3d9.h`, `d3dx9.h`).
  * **Audio Pipeline:** XAudio2 / DirectSound / Miles Sound System, decodificando áudio comprimido em formato **xWMA** e PCM estéreo.
  * **Sistema de Arquivos:** Carregamento de arquivos compilados `.ff` (FastFiles comprimidos com Zlib) e arquivos de arquivo `.iwd` (arquivos ZIP padrão com texturas `.iwi`, modelos `.xmodel` e sons).

### 2.2 O Código WebAssembly
* No `bo1z-client`, o arquivo `KisakBlack-web.wasm` funciona com estabilidade porque a especificação WebAssembly `wasm32` adota ponteiros de **32 bits** em um espaço de endereçamento linear contíguo de até 4 GB. Isso eliminou a necessidade de refatorar as estruturas de dados de 32 bits para 64 bits.
* A camada WebAssembly importa funções de host implementadas no `KisakBlack-web.mjs` para renderização em WebGL2 (mapeando primitivas OpenGL) e WebGPU.

### 2.3 Dependências Externas do Repositório
* **Build-time:** Node.js 22+, npm, Vite, TypeScript, Mojoshader (tradutor de bytecode D3D9 para GLSL ES), Naga (tradutor GLSL para WGSL).
* **Runtime Web:** API WebGL 2.0 / WebGPU, Web Audio API, Web Workers com `SharedArrayBuffer` (necessita cabeçalhos HTTP estritos de isolamento de origem COOP/COEP), WebRTC DataChannels.

---

## 3. REAPROVEITAMENTO PARA COMPILAÇÃO NATIVA iOS

| Componente no `bo1z-client` | Reaproveitável no iOS? | Justificativa Técnica |
| :--- | :---: | :--- |
| **`client/` (Vue 3, Vite, UI Web)** | ❌ **NÃO** | Código de interface web; deve ser substituído por UI nativa em **SwiftUI / UIKit**. |
| **`server/` (Fastify / Node.js)** | ❌ **NÃO** | Servidor de rede incompatível e desnecessário dentro do sandbox do iOS. |
| **`engine/KisakBlack-web.wasm`** | ❌ **NÃO** | Binário compilado para target `wasm32-emscripten`. Não roda como binário nativo Mach-O ARM64 sem um interpretador ou reescrita profunda. |
| **`engine/KisakBlack-web.mjs`** | ❌ **NÃO** | Cola JavaScript exclusiva para navegadores e V8/JSC. |
| **Lógica dos Patches (`patch/engine.ts`)** | ✅ **SIM (Lógica)** | As soluções de bugs (sincronização de anim trees, patches em `CL_PauseGame`, bypass de colisão) devem ser portadas diretamente para o código-fonte C++ nativo. |
| **Scripts GSC e Mod (`mod/`)** | ✅ **SIM (100%)** | Scripts de gameplay interpretados pela VM da engine original. Totalmente portáveis. |
| **Pipeline de Shaders MojoShader** | ✅ **SIM (Conceito)** | O pipeline de tradução de shaders D3D9 para GLSL ES 3.0 / Metal Shading Language é a base para o renderizador mobile. |

---

## 4. O QUE DEVE SER SUBSTITUÍDO OU ADAPTADO PARA iOS

### 4.1 WebAssembly $\rightarrow$ Binário Nativo ARM64 (O Desafio dos 32 bits no iOS)
* **O Problema:** O iOS é um sistema operacional estritamente **64-bit (LP64)** desde o iOS 11. Nele, ponteiros têm 8 bytes (`sizeof(void*) == 8`). Não há suporte a executáveis de 32 bits nem à ABI `aarch64_ilp32`.
* **Solução Comprovada na Comunidade (Projeto `Zephelinn/BO1-Ascension-ARM64`):**
  * Utilizar um pré-processador/ferramenta de reescrita via Clang LibTooling (`tools/p32`) que converte ponteiros de estruturas de dados para `__ptr32 __uptr` (4 bytes estendidos para zero ao carregar em registradores de 64 bits).
  * Alocar todo o heap e estruturas do jogo nos primeiros 4 GB do espaço virtual do processo.
  * **Atenção iOS:** No iOS, o endereço inicial do processo (`PAGEZERO`) ocupa por padrão os primeiros 4 GB (0x00000000 a 0xFFFFFFFF) para capturar ponteiros nulos, e o ASLR aloca a memória em endereços elevados (> 0x100000000). No iOS, para compilar nativamente via Mach-O, é necessário:
    * Reconfigurar o linker (`-Wl,-pagezero_size,0x1000` ou `-Wl,-seg1addr,0x10000000`) para liberar a faixa de memória baixa de 32 bits.
    * Ou usar um alocador de arena personalizada com offsets baseados em índices inteiros (`uint32_t offset`) em vez de ponteiros de memória direta.

### 4.2 WebGL2 / WebGPU $\rightarrow$ Metal / Graphics Subsystem
* No iOS, a Apple não suporta WebGL2 fora do Safari/WKWebView e não suporta Vulkan nativo.
* **Alternativas Técnicas:**
  1. **MetalANGLE (Google ANGLE compilado com backend Metal para iOS):** Como o KisakBlack já possui uma camada que traduz Direct3D 9 para OpenGL ES 3.0 via MojoShader, o **MetalANGLE** recebe as chamadas OpenGL ES 3.0 e as converte em comandos de desenho nativos do **Metal**. Essa é a abordagem mais rápida e estável.
  2. **MoltenVK (Vulkan sobre Metal) + DXVK:** Tentativa de rodar DXVK (D3D9 $\rightarrow$ Vulkan) sobre o MoltenVK. **Desvantagem:** O MoltenVK no iOS possui limitações críticas em extensões essenciais como `VK_EXT_robustness2` e gerenciamento de descritores de memória dinâmica, gerando instabilidades e quedas severas de framerate.
  3. **Reescrita Direta em Metal:** Reescrever `src/gfx_d3d` diretamente na API Metal. Tecnicamente superior em desempenho e consumo energético, porém exige centenas de horas de engenharia gráfica dedicada.

### 4.3 Áudio: Web Audio API $\rightarrow$ CoreAudio / AVAudioEngine
* Substituir `audio-worklet.ts` por uma fila de áudio nativa usando **CoreAudio (AudioUnit / RemoteIO)** ou **SDL2 Audio**.
* O motor gera buffers de áudio PCM a 44100 Hz / 48000 Hz estéreo.
* O motor de BO1 utiliza arquivos `.wav` e áudio comprimido em **xWMA**. Deve-se embutir a biblioteca de decodificação de WMA do **FFmpeg (libavcodec)** compilada para iOS ARM64 para decodificar diálogos, músicas e sons em tempo real.

### 4.4 Rede: WebRTC / DataChannels $\rightarrow$ Sockets POSIX BSD
* O motor original do CoD já possui subsistema nativo de sockets UDP (`NET_SendPacket`, `NET_GetPacket`).
* No iOS, utilizar diretamente `<sys/socket.h>`.
* **Requisito Obrigatório iOS:** No `Info.plist`, declarar a chave `NSLocalNetworkUsageDescription` e `NSBonjourServices` para que o sistema operacional permita que o app envie e receba pacotes UDP na rede local (Wi-Fi) para co-op em LAN.

### 4.5 Entrada: Teclado/Mouse $\rightarrow$ Touch Virtual e Game Controller
* **Controles Virtuais na Tela:** Criar uma camada de sobreposição em UIKit/SwiftUI/Metal com joysticks analógicos virtuais (movimentação e mira) e botões translúcidos configuráveis (Tiro, Mira, Recarga, Granada, Faca, Troca de Arma, Agachar, Pular, Interagir).
* **Game Controller Framework (`GCController`):** Suporte nativo a controles via Bluetooth / Lightning / USB-C (DualSense de PS5, DualShock 4, Xbox Wireless Controller, controles Backbone One e Razer Kishi). Mapeamento direto para os comandos analógicos e botões do motor.

### 4.6 Armazenamento: OPFS $\rightarrow$ Sistema de Arquivos do iOS
* Os dados do jogo devem residir no diretório de documentos do aplicativo:
  `FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)`.
* Configurar no `Info.plist`:
  * `UIFileSharingEnabled = YES`
  * `LSSupportsOpeningDocumentsInPlace = YES`
* Isso permite que o usuário conecte o iPhone ao computador ou use o aplicativo **Arquivos (Files)** no iOS para copiar sua pasta legítima do jogo (`zone/`, `main/`, `localization.txt`) diretamente para a pasta do app.

---

## 5. INVESTIGAÇÃO SOBRE O USO DE METAL NO IPHONE

1. **Acesso Direto à GPU da Apple:**
   * O chip A16 Bionic possui uma GPU de 5 núcleos projetada sob medida com arquitetura TBDR (Tile-Based Deferred Rendering).
   * O Metal fornece overhead de driver extremamente baixo em comparação a OpenGL ES e WebGL2.
2. **Estratégia de Implementação Gráfica:**
   * **Camada Recomendada:** **MetalANGLE (Direct3D 9 $\rightarrow$ GLES3 $\rightarrow$ Metal)**.
     * O motor KisakBlack já possui abstração para carregar shaders traduzidos via MojoShader para GLSL ES 3.0.
     * O MetalANGLE compila esses shaders para Metal Shading Language (MSL) e mapeia os buffers de vértices e texturas para `MTLBuffer` e `MTLTexture`.
   * **Taxas de Atualização (ProMotion 120 Hz):**
     * Através de `CAMetalLayer` e `CADisplayLink`, é possível sincronizar a apresentação de quadros até 120 FPS no display ProMotion do iPhone 14 Pro, com vsync suave e sem tearing.

---

## 6. ARQUIVOS DE DADOS DO JOGO E POLÍTICA DE DISTRIBUIÇÃO

### 6.1 Arquivos Proprietários Necessários (Fornecidos Pelo Usuário)
O projeto **NUNCA** deve incluir os assets binários protegidos da Activision. O aplicativo compilará apenas o executável do motor e o usuário final fornecerá os arquivos de sua cópia original (Steam PC):
1. **`localization.txt`**: Strings de menu, legendas e identificadores de idioma.
2. **Arquivos de Mapas (FastFiles `.ff`):**
   * `common.ff`, `common_zombie.ff` (assets básicos globais).
   * Mapas: `zombie_theater.ff` (Kino), `zombie_pentagon.ff` (Five), `zombie_cod5_prototype.ff` (Nacht), `zombie_cosmodrome.ff` (Ascension), `zombie_coast.ff` (Call of the Dead), `zombie_temple.ff` (Shangri-La), `zombie_moon.ff` (Moon), etc.
3. **Pacotes de Recursos (`main/`):**
   * Arquivos `iw_00.iwd` até `iw_42.iwd` (texturas, geometrias, malhas de colisão e arquivos de áudio).
4. **Cinemáticas de Abertura:** Arquivos `.bik` (formato proprietário Bink Video da RAD Game Tools). Podem ser ignorados ou reproduzidos via decodificador de vídeo alternativo/FFmpeg.

### 6.2 UX de Primeiro Acesso ("First Launch Setup")
Ao ser aberto pela primeira vez no iPhone, se os arquivos `.ff` não estiverem presentes no diretório `Documents/game/`, o app exibirá uma tela de instrução amigável:
> *"Arquivos de dados não encontrados. Conecte seu iPhone ao Mac/PC ou use o app Arquivos para transferir a pasta do seu jogo Call of Duty: Black Ops (Steam) para 'No Meu iPhone / BO1 Zombies iOS'."*

---

## 7. LICENÇA GPL-3.0 E OBRIGAÇÕES DE DISTRIBUIÇÃO

1. **Licenciamento do Código-Fonte do Motor:**
   * O projeto `SwagSoftware/KisakBlack` é distribuído sob **GNU General Public License v3.0 (GPL-3.0)**.
   * Quaisquer modificações, portas para iOS ou ferramentas criadas no projeto derivado devem manter o código aberto sob a mesma licença GPL-3.0.
2. **Conflito Inerente com a Apple App Store:**
   * As regras da Apple App Store (que impõem restrições de DRM e termos de distribuição proprietários) conflitam formalmente com os termos da seção 6 da GPL-3.0.
   * **Conclusão:** O projeto **NÃO PODE e NÃO DEVE** ser submetido à App Store comercial.
   * **Canais de Distribuição Apropriados:**
     * Sideloading através de **AltStore / SideStore / TrollStore**.
     * Instalação via **Xcode / iOS Developer Mode** com assinatura pessoal gratuita.
     * Artefatos de compilação gerados como `.ipa` nos Releases do GitHub.
3. **Propriedade Intelectual da Activision Publishing, Inc.:**
   * *Call of Duty* e *Black Ops* são marcas registradas da Activision.
   * O projeto deve conter um disclaimer explícito de engenharia reversa não comercial para fins educacionais e de preservação (`NOTICE.md`), sem fins lucrativos e sem nenhum asset proprietário redistribuído.

---

## 8. AVALIAÇÃO DE VIABILIDADE TÉCNICA NO iPHONE 14 PRO

| Recurso | Especificação iPhone 14 Pro | Requisito do BO1 Zombies | Veredito de Viabilidade |
| :--- | :--- | :--- | :---: |
| **Processador (CPU)** | Apple A16 Bionic (2x 3.46 GHz + 4x 2.02 GHz) | CPU dual-core 2.4 GHz de 2010 | **Excelente (Sobram recursos)** |
| **Placa Gráfica (GPU)** | 5-core Apple GPU com Metal 3 | Direct3D 9c com Pixel Shader 3.0 | **Excelente (Suficiente para 120 FPS)** |
| **Memória RAM** | 6 GB LPDDR5 | ~1.5 GB em jogo ativo (Kino der Toten) | **Totalmente Viável (Limite Jetsam ~3.5 GB)** |
| **Taxa de Atualização** | ProMotion 10 Hz - 120 Hz | 60 Hz nativo (ou desbloqueado) | **Totalmente Suportado** |
| **Armazenamento** | 128 GB a 1 TB NVMe | ~11 GB com todos os mapas e DLCs | **Viável** |
| **Gestão Térmica** | Refrigeração passiva de alumínio/vidro | Carga contínua em 3D | **Requer travamento em 60 FPS para evitar thermal throttling** |

---

## 9. MATRIZ DE MATURIDADE: O QUE É POSSÍVEL, O QUE EXIGE DESENVOLVIMENTO E O QUE NÃO ESTÁ COMPROVADO

### Categoria A: 100% Possível e Comprovado
* **Execução da Lógica C++ no ARM64:** O motor roda de forma comprovada em arquitetura ARM64 (demonstrado nos projetos Android em Snapdragon 8 Elite e AArch64 Linux).
* **Capacidade de Hardware do A16 Bionic:** O chip possui poder computacional muito superior ao PlayStation 3 e Xbox 360 originais onde o jogo rodava em 720p a 60 FPS.
* **Leitura de FastFiles e Scripts GSC:** A lógica de parsing de arquivos `.ff`, decompilação e execução de scripts de zumbis é estável e portável.
* **Entrada de Controles Físicos:** O framework `GCController` da Apple fornece suporte perfeito plug-and-play para gamepads Bluetooth.
* **Compilação Remota sem Mac Local via Codemagic:** A esteira de CI/CD do Codemagic possui runners macOS reais (`mac_mini_m1` / `mac_mini_m2`) capazes de executar CMake, Xcodebuild e gerar pacotes `.ipa` sem a necessidade de hardware Mac local.

### Categoria B: Exige Desenvolvimento Substancial de Engenharia
* **Compatibilização de Ponteiros de 32 bits no Mach-O 64-bit do iOS:**
  * Adaptação da ferramenta `p32` (baseada em Clang LibTooling) para o toolchain do Apple Clang / Xcode, garantindo que o heap do jogo caiba no espaço de endereçamento compatível do iOS.
* **Pipeline Gráfico via MetalANGLE no iOS:**
  * Integrar o projeto MetalANGLE ao build system em CMake, configurar os shaders convertidos pelo MojoShader e compilar as pipelines de renderização sem travamentos em tempo de execução.
* **Interface de Usuário Nativa e Controles Touch na Tela:**
  * Desenvolvimento do overlay HUD de controles por toque responsivos aos gestos multitouch do iOS com editor de posicionamento na tela.
* **Substituição de I/O de Áudio e Decodificação xWMA:**
  * Integração de AudioUnit/AVAudioEngine com libavcodec (FFmpeg) para processar os efeitos sonoros da arma, gemidos dos zumbis e vozes dos personagens em tempo real.
* **Gestão de Rede Local e Matchmaking Co-op:**
  * Implementação de sockets BSD UDP com tratamento das permissões do iOS de rede local.

### Categoria C: Não Comprovado / Alto Risco Técnico
* **Estabilidade de Longo Prazo do Gerenciamento de Memória (Jetsam iOS):**
  * O iOS fecha sumariamente processos que sofrem picos de alocação de memória virtual fragmentada. Garantir que a engine desalavanque mapas sem vazamento de memória é crucial.
* **Performance do MojoShader em Cenários Complexos de Iluminação Dinâmica:**
  * Shaders de iluminação complexos de mapas avançados (ex: Moon, Shangri-La) podem demandar adaptações manuais de precisão de float no Metal.
* **Compilação Estável e Assinatura Automatizada no Codemagic:**
  * Configurar a cadeia de compilação cruzada (LLVM customizado com suporte a `__ptr32` + CMake + Xcode SDK) em um runner efêmero de CI sem interface gráfica exige um script de provisionamento rigoroso e determinístico.

---

## 10. PROPOSTA DE ARQUITETURA DE ENGENHARIA PARA O PROJETO

```
┌────────────────────────────────────────────────────────┐
│             BO1 ZOMBIES iOS (Camada Nativa)            │
│  ┌───────────────────────┐   ┌──────────────────────┐  │
│  │ SwiftUI / UIKit       │   │ Game Controller      │  │
│  │ (Touch HUD & Menus)   │   │ (MFi / PS5 / Xbox)   │  │
│  └───────────┬───────────┘   └──────────┬───────────┘  │
│              ▼                          ▼              │
│  ┌──────────────────────────────────────────────────┐  │
│  │               CAMADA DE PONTE NATIVA             │  │
│  │     (Event Loop, POSIX Sockets, CoreAudio)       │  │
│  └───────────────────────┬──────────────────────────┘  │
│                          ▼                             │
│  ┌──────────────────────────────────────────────────┐  │
│  │            MOTOR KISAKBLACK / BO1 C++            │  │
│  │      (P32 / 32-bit Memory Layout, VM GSC)        │  │
│  └───────────┬──────────────────────────┬───────────┘  │
│              ▼                          ▼              │
│  ┌───────────────────────┐   ┌──────────────────────┐  │
│  │ MojoShader (HLSL->GL) │   │ FFmpeg (libavcodec)  │  │
│  │          +            │   │ (xWMA -> PCM Audio)  │  │
│  │ MetalANGLE (GL->Metal)│   └──────────┬───────────┘  │
│  └───────────┬───────────┘              ▼              │
│              ▼                   CoreAudio Output      │
│     Apple Metal 3 API                                  │
└────────────────────────────────────────────────────────┘
```

### Pipeline de Compilação Remota (Codemagic CI)
O workflow no Codemagic (`codemagic.yaml`) será configurado com:
1. **VM Instance:** macOS M2 (`mac_mini_m2`).
2. **Dependências:** CMake, Ninja, LLVM 21 (com patches p32), MetalANGLE, SDL2 para iOS.
3. **Passos de Build:**
   * Geração da árvore de código com ponteiros de 32 bits (`tools/p32`).
   * Compilação dos binários da biblioteca do motor (`libbo1.a` / `libbo1.dylib`).
   * Compilação do projeto Xcode nativo (Objective-C++ / Swift) empacotando os frameworks MetalANGLE e FFmpeg.
   * Criação do pacote `.ipa` assinado para desenvolvimento / ad-hoc ou não assinado para TrollStore/AltStore.
   * Publicação automática do artefato `.ipa` como release no GitHub.

---
**Fim do Relatório Técnico de Auditoria.**  
Aguardando revisão e aprovação das diretrizes arquiteturais para prosseguir para a próxima etapa.
