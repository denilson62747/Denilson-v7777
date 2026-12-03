# FASE 7 — RELATÓRIO TÉCNICO: INTEGRAÇÃO DOS SISTEMAS DO MOTOR (BO1 ZOMBIES iOS)

**Data:** 2026-12-02  
**Diretório de Trabalho:** `/bo1z-ios/` (projeto Android existente 100% preservado)  
**Alvo:** `arm64-apple-ios` (iPhone 14 Pro / A16 Bionic — via CI macOS M2 no Codemagic + validação cruzada ARM64 local)

---

## 1. Resumo Executivo

A **Fase 7** concluiu a arquitetura integrada dos subsistemas centrais do motor independente dentro de `/bo1z-ios/`, conectando gerenciamento de entidades (`gentity_s` / `gclient_s`), máquina de estados formais, barramento de eventos + comandos de console, grafo de zonas e portas, diretor de ondas e IA de zumbis, integração de armas/jogador com raycast AABB, auditoria de dependências de assets, submissão dinâmica de geometria para Metal 3, implementação nativa Objective-C++ do aplicativo iOS (`BO1ViewController.mm`, `AppDelegate.mm`, `main.mm`) e geração automatizada de projeto Xcode + script de empacotamento `.ipa`.

Nenhum arquivo proprietário da Activision foi incluído e nenhuma compatibilidade integral com mapas comerciais do BO1 foi declarada antecipadamente.

---

## 2. Arquitetura Integrada Implementada

| Subsistema | Arquivos | Responsabilidades Principais |
| :--- | :--- | :--- |
| **Entidades e Clientes** | `include/bo1_entity.h`, `src/bo1_entity.cpp` | Pool `MAX_GENTITIES=1024` (`139.264 bytes`) e `MAX_CLIENTS=4` (`768 bytes`) alocados no Hunk; ABI 32-bit via `ArenaPtr<T>`; interseção Raio-AABB (`G_TraceEntities`), dano crítico (`G_Damage`), vinculação bidirecional jogador/cliente. |
| **Máquina de Estados** | `include/bo1_gamestate.h`, `src/bo1_gamestate.cpp` | Estados `GS_BOOT`, `GS_FRONTEND_MENU`, `GS_LOADING_ZONE`, `GS_COUNTDOWN`, `GS_PLAYING`, `GS_PAUSED`, `GS_ROUND_INTERMISSION`, `GS_GAME_OVER`, `GS_SHUTDOWN` com validação estrita de transições (`GS_CanTransition`), pausa/retomada preservando rodada e temporizadores. |
| **Eventos & Comandos** | `include/bo1_events.h`, `src/bo1_events.cpp` | Fila circular de `256` eventos tipados (`EVT_GAME_STATE_CHANGED`, `EVT_ZONE_UNLOCKED`, `EVT_DOOR_OPENED`, `EVT_ENTITY_SPAWNED`, `EVT_ENTITY_DAMAGED`, `EVT_ENTITY_KILLED`, `EVT_WEAPON_FIRED`, `EVT_WEAPON_RELOADED`, `EVT_ROUND_STARTED`, `EVT_ROUND_ENDED`, `EVT_ASSET_MISSING`, `EVT_PLAYER_DOWNED`) e ponte com comandos de console (`spawn_zombie`, `open_door`, `give_points`, `next_round`, `gamestate`, `list_entities`, `list_zones`, `asset_audit`). |
| **Mapas & Zonas** | `include/bo1_zones.h`, `src/bo1_zones.cpp` | Registro de zonas (`BO1ZoneDef`), portas compráveis (`BO1DoorLink`) com triggers `ET_DOOR_TRIGGER`, desbloqueio de zonas adjacentes e ativação dinâmica de spawners. |
| **Spawner & IA Zumbis** | `include/bo1_spawner.h`, `src/bo1_spawner.cpp` | Diretor de ondas (`Spawner_BeginRound`, escala de HP por rodada, limite de ativos `24`), spawn restrito a zonas ativas, máquina de estados IA (`ZAI_APPROACH_BARRICADE` → `ZAI_BREACH_BARRICADE` → `ZAI_CHASE_PLAYER` → `ZAI_ATTACK_PLAYER` → `ZAI_DEAD`) e intermission automático ao zerar a onda. |
| **Armas & Jogador** | `include/bo1_player_weapons.h`, `src/bo1_player_weapons.cpp` | Catálogo de 4 armas independentes, disparo com cooldown e raycast contra `gentity_s`, recarga com redução por `PERK_SPEED_COLA`, troca de slot, interação `+activate` para portas e máquinas de perk (`PERK_JUGGERNOG`). |
| **Assets & Dependências** | `include/bo1_assets.h`, `src/bo1_assets.cpp` | Manifesto de dependências obrigatórias e opcionais por zona (`Assets_LoadAndAuditZone`), emissão de `EVT_ASSET_MISSING` quando FastFiles estiverem ausentes, sem crashes. |
| **Orquestrador & Metal 3** | `include/bo1_engine.h`, `src/bo1_engine.cpp`, `include/bo1_metal_pipeline.h`, `src/bo1_metal_pipeline.cpp` | Integra todos os subsistemas em `BO1_Engine_Init/LoadZone/Frame/HandleInput/Pause/Resume/Shutdown`; `MetalRenderScene_SubmitWorld()` converte piso + entidades ativas em `MetalVertex3D` e gera `MetalUniforms` column-major (`P * V`) para o pipeline Metal. |
| **App iOS & Pipeline IPA** | `ios_app/{BO1ViewController.mm, AppDelegate.mm, main.mm}`, `src/xcode_gen.cpp`, `scripts/package_ipa.sh`, `codemagic.yaml` | Controlador MetalKit 120 Hz com compilação de shaders MSL, upload dinâmico em `MTLBuffer`, HUD e controles multitouch; gerador completo de `BO1ZombiesiOS.xcodeproj` + `BO1ZombiesiOS.xcscheme`; pipeline Codemagic macOS M2 para gerar `BO1ZombiesiOS-dev.ipa`. |

---

## 3. Resultados Reais de Compilação e Testes

### 3.1 Compilação Host (`x86_64`, CMake 3.25.1, Clang 14.0.6, `-std=c++20`)
- Comando: `cmake -B bo1z-ios/build bo1z-ios -DBUILD_TESTS=ON && cmake --build bo1z-ios/build -j4`
- Resultado: **Sucesso (código 0, sem erros/warnings)** em todos os alvos (`bo1z_engine`, 9 executáveis de teste e 7 harnesses/runtimes).

### 3.2 Execução dos Testes Unitários e Runtimes (Host `x86_64` + ARM64 via `aarch64-linux-gnu-g++` e `qemu-aarch64`)

Todos os testes abaixo foram compilados e executados tanto nativamente no host quanto em binários ARM64 reais via QEMU (`./bo1z-ios/scripts/run_arm64_tests.sh`):

1. `test_ptr32_abi` — **PASSOU** (`cplane_s=20B`, `float44=64B`, `hunkHeader_t=16B`, `fileData_s=12B`, `AssetList=12B`, `usercmd_s=44B`, `playerState_s=84B`).
2. `test_memory_low4gb` — **PASSOU** (resiliência `ArenaPtr` em endereços altos de 64 bits validada).
3. `test_hunk_allocator` — **PASSOU** (250 blocos Low Hunk + High Hunk temporário sem corrupção).
4. `test_fastfile_loader` — **PASSOU** (FastFile sintético `TAff` v417, 4 assets, rejeição graciosa de ausentes/corrompidos).
5. `test_metal_pipeline` — **PASSOU** (`2556x1179`, MSL vertex/fragment válido, `120.0 FPS`).
6. `test_entity_system` — **PASSOU** (`gentity_s=136B`, `gclient_s=192B`, `offsetof(client)=0x74`, `offsetof(parent)=0x78`, raycast `G_TraceEntities`, dano crítico e liberação).
7. `test_gamestate_events` — **PASSOU** (transição inválida bloqueada, ciclo completo + pause/resume, 19 eventos despachados, comandos `give_points`/`spawn_zombie`/`next_round`/`gamestate`).
8. `test_zones_spawner` — **PASSOU** (3 zonas, 2 portas, bloqueio de spawn em zona inativa, abertura de `door_east_wing`, transição `ZAI_APPROACH_BARRICADE -> ZAI_CHASE_PLAYER/ATTACK`, `ROUND_INTERMISSION -> Round 2`).
9. `test_assets_weapons_metal` — **PASSOU** (auditoria com FastFile ausente + FastFile sintético `4/4`, dano tronco `45` + kill MP40, recarga completa, projeção `P*V` Metal column-major em NDC válido, `10 entidades`, `122 triângulos`).
10. `phase7_integrated_runtime` — **PASSOU** (`BO1ZombiesiOS.xcodeproj` gerado com 17 fontes e 6 frameworks; ciclo de 60 quadros; `PLAYING (Round 1)`, `2/3` zonas ativas, `12` entidades ativas, `26` eventos despachados, `10` entidades e `122` triângulos submetidos ao Metal 3).
11. `bo1z_app_test_harness`, `bo1_device_validation_harness`, `demo_3d_independence_harness`, `gameplay_fps_harness`, `polishing_stress_harness` — **TODOS PASSARAM (código 0)**.

### 3.3 Validação Mach-O iOS ARM64 (`arm64-apple-ios`) e Biblioteca Estática
- Script `./bo1z-ios/scripts/build_arm64_ios.sh` executado com **código 0**:
  - `bo1_entity.o`: `ELF 64-bit LSB relocatable, ARM aarch64`
  - `libbo1z_engine.a`: `current ar archive` contendo símbolos `G_InitEntities`, `GS_SetState`, `Evt_DispatchAll`, `Zone_OpenDoor`, `Spawner_Update`, `Assets_AuditCurrent`, `PW_FireActiveWeapon`.
  - `test_macho_abi.o`: `Mach-O 64-bit arm64 object, flags:<|SUBSECTIONS_VIA_SYMBOLS>` (valida `static_assert`s de todas as estruturas de 32 bits no target oficial `arm64-apple-ios`).

### 3.4 Preservação do Projeto Android
- `compile_applet` executado após todas as alterações em `/bo1z-ios/`: **Build succeeded - the applet is compiled**. Nenhum arquivo do projeto Android foi alterado.

---

## 4. Limitações Conhecidas e Próximos Passos

1. **Geração Física do `.ipa` no Container Linux:** O ambiente atual executa em Linux x86_64 sem `xcodebuild` ou SDK `iphoneos` da Apple. O projeto `BO1ZombiesiOS.xcodeproj`, os fontes Objective-C++ (`BO1ViewController.mm`, `AppDelegate.mm`, `main.mm`), o script `scripts/package_ipa.sh` e o workflow `codemagic.yaml` estão configurados e prontos para compilar o `.app` e empacotar `BO1ZombiesiOS-dev.ipa` no runner `mac_mini_m2` do Codemagic.
2. **Testes em Dispositivo Real e FastFiles Oficiais:** Os testes locais validam toda a lógica C++ e a geração de buffers Metal 3 no host e sob emulação QEMU ARM64, porém a renderização real na GPU Apple A16, a latência de toque no MTKView e o carregamento de FastFiles comerciais legítimos fornecidos pelo usuário dependem da execução do `.ipa` gerado via Codemagic no iPhone 14 Pro.
3. **Licenciamento GPL-3.0:** Componentes derivados de `KisakBlack` seguem sob GPL-3.0; distribuição pública exige disponibilização do código-fonte correspondente e o empacotamento `.ipa` destina-se a instalação/desenvolvimento (sideloading), incompatível com DRM da App Store.
