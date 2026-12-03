# Relatório Técnico — Fase 9: Integração do Gameplay (`BO1 Zombies iOS`)

**Projeto:** BO1 Zombies iOS (Adaptação Nativa ARM64 / Metal 3)  
**Escopo:** Diretório isolado `/bo1z-ios/` (projeto Android original integralmente preservado e verificado via `compile_applet`)  
**Arquitetura-alvo:** `arm64-apple-ios` / AArch64 (`ArenaPtr<T>` de 32 bits em Arena Hunk contígua)  
**Licença de Referência:** GPL-3.0 (código e ativos 100% independentes; zero arquivos proprietários da Activision incluídos)

---

## 1. Resumo Executivo

Na **Fase 9**, o runtime de gameplay da Fase 7 foi integrado ao pipeline de carregamento de assets e mapas binários da Fase 8 dentro de `/bo1z-ios/`, entregando uma demonstração FPS independente e funcional com os seguintes subsistemas integrados:

- **Carregador `MAP_ENTS` & Povoamento de Entidades (`bo1_map_loader`, `bo1_zones`, `bo1_spawner`):** Parsing do bloco binário `MAP_ENTS` (`ENTS`, `0x53544E45`) contendo definições de zonas (`BO1MapZoneBinary`), portas compráveis (`BO1MapDoorBinary`), pontos de spawn (`BO1MapSpawnerBinary`) e props interativos de wallbuy/perk (`BO1MapPropBinary`). Quando presente no FastFile ativo, `Zone_LoadMapLayout` invoca `MapLoader_PopulateEntities` para instanciar entidades e vínculos `DB_AddAssetRef` + `BO1ModelAsset*` via `ArenaPtr<void>`.
- **Modelos 3D, Texturas e Materiais em Entidades:** `DB_CreateSyntheticMapFastFile` gera 23 assets independentes comprimidos em Zlib (`6` texturas `16x16` RGBA8, `6` materiais, `5` XModels incluindo `xmodel/door_barricade_synth` e `xmodel/weapon_viewmodel_synth`, `GAMEWORLD_SP`, `CLIPMAP_SP` com 6 brushes / 36 `cplane_s`, e `MAP_ENTS`).
- **Colisões de Mapa para Jogador e Zumbis (`G_RunEntities`, `CM_ResolvePlayerMovement`):** Tanto `ET_PLAYER` (raio `15.0`) quanto `ET_ZOMBIE` (raio `16.0`) colidem contra os brushes sólidos (`contents & 1`) do `CLIPMAP_SP`, com desvio tangencial leve para zumbis contornarem pilares e paredes.
- **Armas, Raycast, Oclusão e Compras (`bo1_player_weapons`, `bo1_entity`):** `PW_FireActiveWeapon` testa oclusão contra o mundo (`CM_TraceRay`) antes de validar acerto contra zumbis (`G_TraceEntities`). `PW_TryInteractNearest` suporta abertura de portas, compra de perks (`PERK_JUGGERNOG`, `PERK_SPEED_COLA`) e aquisição/recarga de armas em wallbuys (`ET_WEAPON_PICKUP`), com prompt contextual exibido no HUD.
- **Progressão Automática de Ondas & Game Over (`bo1_spawner`, `bo1_gamestate`, `bo1_engine`):** O encerramento de cada onda transita automaticamente para `GS_ROUND_INTERMISSION` (`3.0s`) e inicia a onda seguinte sincronizando `Spawner_BeginRound(gs.current_round)` (ex.: Round 1: 6 zumbis / 150 HP -> Round 2: 10 zumbis / 250 HP). A derrota do jogador transita para `GS_GAME_OVER` com suporte a reinício completo via `BO1_Engine_RestartMatch()`.
- **Áudio Espacial Procedural & VFX Metal 3 (`bo1_audio_vfx`, `bo1_metal_pipeline`, `BO1ViewController.mm`):** Sintetizador PCM16 a `22.05 kHz` para 8 efeitos (`SFX_WEAPON_FIRE`, `SFX_WEAPON_RELOAD`, `SFX_HITMARKER`, `SFX_ZOMBIE_HIT`, `SFX_ZOMBIE_DEATH`, `SFX_DOOR_OPEN`, `SFX_ROUND_START`, `SFX_PLAYER_HURT`) conectado ao barramento `bo1_events`, emitindo eventos 3D com atenuação e pan estéreo (`AudioVFX_PollAudioEvent`) para o `AVAudioEngine` / `AVAudioPlayerNode` no iOS. No pipeline Metal 3, partículas (`VFX_MUZZLE_FLASH`, `VFX_TRACER_SPARK`, `VFX_ZOMBIE_BLOOD`, `VFX_DOOR_DUST`), iluminação de flash de disparo e o viewmodel 3D da arma em primeira pessoa (com recuo e oscilação de caminhada) são submetidos junto aos brushes e entidades do mapa.
- **HUD e Controles Touch Completos (`BO1ViewController.mm`):** HUD atualizado por quadro com Round, Zumbis Restantes, HP, Pontuação, Arma/Munição, retículo (`+`), hitmarker (`x`), flash vermelho de dano, botão contextual `USE`, `FIRE`, `RELOAD`, `ARMA` (troca), `PAUSE/RESUME`, `REINICIAR` e `Importar .ff`.

---

## 2. Arquivos Criados e Modificados (Exclusivamente em `/bo1z-ios/`)

| Arquivo | Tipo | Descrição das Alterações |
| :--- | :--- | :--- |
| `include/bo1_audio_vfx.h`, `src/bo1_audio_vfx.cpp` | Novo | Subsistema de áudio espacial procedural (`22.05 kHz` PCM16), fila `BO1AudioEvent`, partículas VFX 3D, timers de hitmarker/dano/muzzle flash e assinante do barramento `bo1_events`. |
| `include/bo1_map_loader.h`, `src/bo1_map_loader.cpp` | Atualizado | Estruturas empacotadas `#pragma pack(push, 4)` para `MAP_ENTS`, `MapLoader_PopulateEntities`, retorno booleano de colisão em `CM_ResolvePlayerMovement` e inclusão de `MAP_ENTS` + `door_barricade_synth` + `weapon_viewmodel_synth` em `DB_CreateSyntheticMapFastFile`. |
| `src/bo1_zones.cpp`, `include/bo1_spawner.h`, `src/bo1_spawner.cpp`, `src/bo1_entity.cpp` | Atualizado | Povoamento automático via `MAP_ENTS`, `Spawner_GetPointCountInZone`, sincronização automática de ondas no `Spawner_Update`, separação anti-sobreposição zumbi/jogador, transição `GS_GAME_OVER` e colisão `CLIPMAP_SP` com desvio tangencial para `ET_ZOMBIE`. |
| `include/bo1_player_weapons.h`, `src/bo1_player_weapons.cpp` | Atualizado | Integração `AudioVFX_NotifyImpact`, suporte a wallbuys/SpeedCola/Juggernog em `PW_TryInteractNearest`, clamp de pitch e exposição de estado completo do HUD (`current_round`, `zombies_remaining`, `hitmarker_active`, `damage_flash`, `interact_prompt`, `game_over`, `paused`). |
| `include/bo1_engine.h`, `src/bo1_engine.cpp` | Atualizado | Ciclo completo de `AudioVFX`, correção do cache de `usercmd_s` entre `HandleInput`/`Frame`, `BO1_Engine_RestartMatch()` e `BO1_Engine_StartIndependentSession()` carregando mapa sintético completo em Zlib + `MAP_ENTS`. |
| `src/bo1_metal_pipeline.cpp` | Atualizado | Submissão de partículas VFX ativas, viewmodel 3D com recuo/oscilação, pitch de câmera e iluminação dinâmica de muzzle flash em `MetalRenderer_BuildUniformsForPlayer`. |
| `ios_app/BO1ViewController.h`, `ios_app/BO1ViewController.mm` | Atualizado | Integração `AVAudioEngine`/`AVAudioPlayerNode` com `pan`/`volume`, HUD completo (round/zumbis/munição/hitmarker/dano) e botões touch (`FIRE`, `RELOAD`, `ARMA`, `USE` contextual, `PAUSE`, `REINICIAR`). |
| `src/xcode_gen.cpp`, `CMakeLists.txt`, `codemagic.yaml`, `scripts/build_arm64_ios.sh`, `scripts/run_arm64_tests.sh` | Atualizado | Inclusão de `bo1_audio_vfx.cpp`, `AVFoundation.framework` (`22` fontes, `8` frameworks no `BO1ZombiesiOS.xcodeproj`), `test_gameplay_integration` e `phase9_playable_demo`. |
| `tests/test_macho_abi.cpp` | Atualizado | Adicionados `static_assert`s Mach-O `arm64-apple-ios` para `BO1MapEntsHeader` (`20`), `BO1MapZoneBinary` (`80`), `BO1MapDoorBinary` (`136`), `BO1MapSpawnerBinary` (`20`) e `BO1MapPropBinary` (`156`). |
| `tests/test_gameplay_integration.cpp`, `src/phase9_playable_demo.cpp` | Novo | Suíte automatizada de integração de gameplay da Fase 9 e binário demonstrativo jogável em múltiplas ondas. |

---

## 3. Comandos Executados e Resultados Verificados

### 3.1 Compilação e Execução Nativa no Host (`x86_64`, Debug com `assert()` e `CHECK()` ativos)
Comandos:
```bash
cmake -B bo1z-ios/build bo1z-ios -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON
cmake --build bo1z-ios/build -j4
for t in test_ptr32_abi test_memory_low4gb test_hunk_allocator test_fastfile_loader \
  test_metal_pipeline test_entity_system test_gamestate_events test_zones_spawner \
  test_assets_weapons_metal test_fastfile_v2_integrity test_assets_textures_models_map \
  test_gameplay_integration phase7_integrated_runtime phase8_integrated_runtime phase9_playable_demo; do
  ./bo1z-ios/build/$t
done
```
Resultados observados:
- **22/22 alvos compilados** sem erros nem warnings.
- **12/12 testes unitários** aprovados com código de saída `0`.
- `test_gameplay_integration`: aprovou carregamento `MAP_ENTS` (`3` zonas, `2` portas, `4` spawners, `4` props, `0` refs ausentes/ciclos), colisão de jogador (`x <= 105.5`) e zumbi no pilar central, oclusão de raycast pelo pilar vs eliminação direta, `AudioVFX` + PCM non-null + `hitmarker_active == 1`, submissão Metal 3 (`6` brushes, `>=5` XModels), transição automática Round 1 (`6` zumbis, `150` HP) -> `GS_ROUND_INTERMISSION` -> Round 2 (`10` zumbis, `250` HP), compra de wallbuy/porta/Juggernog e `BO1_Engine_RestartMatch()`.
- `phase7_integrated_runtime`, `phase8_integrated_runtime` e `phase9_playable_demo`: aprovados (`phase9_playable_demo` alcançou Round 2, `DrawCalls=17`, `Triangulos=204`, `Brushes=6`, `XModels=7`, `AudioEvts=65`, `VFX=54`, testou `GAME_OVER` e `RestartMatch` com retorno limpo a `Round=1`, `HP=100/100`).

### 3.2 Compilação Cruzada ARM64, Mach-O `arm64-apple-ios` e Execução via QEMU ARM64
Comandos:
```bash
./bo1z-ios/scripts/build_arm64_ios.sh
./bo1z-ios/scripts/run_arm64_tests.sh
```
Resultados observados:
- `build_arm64_ios.sh`: compilou 20 objetos ARM64 (`bo1_map_loader.o`: `ELF 64-bit LSB relocatable, ARM aarch64`), gerou `libbo1z_engine.a` e validou `test_macho_abi.o` como `Mach-O 64-bit arm64 object` via `clang++ -target arm64-apple-ios -std=c++20 -O2 -ffreestanding`. Símbolos verificados com `llvm-nm`: `BO1_ZlibCompress`, `BO1_ZlibDecompress`, `DB_ValidateFastFileHeader`, `MapLoader_PopulateEntities`, `AudioVFX_Init`, `BO1_Engine_StartIndependentSession`.
- `run_arm64_tests.sh`: compilou com `aarch64-linux-gnu-g++` e executou sob `qemu-aarch64` todos os **12 testes unitários** + `phase7_integrated_runtime` + `phase8_integrated_runtime` + `phase9_playable_demo` com saída `0` (`TODOS OS 12 TESTES E RUNTIMES (FASE 9) PASSARAM NO ARM64!`).

### 3.3 Projeto Xcode e Preservação do Projeto Android
- `./bo1z-ios/build/bo1_device_validation_harness`: regenerou `bo1z-ios/BO1ZombiesiOS.xcodeproj/project.pbxproj` com **22 arquivos-fonte** e **8 frameworks** (incluindo `bo1_audio_vfx.cpp` e `AVFoundation.framework`).
- `compile_applet`: **Build succeeded** — projeto Android original preservado sem alterações.

---

## 4. Limitações Conhecidas e Distinção de Ambientes

1. **Execução em Linux/QEMU vs. Dispositivo Físico iPhone:** Todos os testes executados neste ambiente ocorreram em host Linux x86_64 e sob emulação `qemu-aarch64`, além da verificação estática de ABI Mach-O (`test_macho_abi.o` com `-target arm64-apple-ios`). Não há SDK `iphoneos` completo nem GPU física Apple Metal / hardware A16 Bionic neste container para executar `BO1ViewController.mm`, shaders `MTLRenderPipelineState` ou `AVAudioEngine` em um iPhone real.
2. **Empacotamento Final IPA:** Conforme diretriz desta fase, **não foi iniciada a distribuição final do `.ipa`**. A compilação nativa completa com `xcodebuild` e geração de IPA de desenvolvimento dependem de macOS/Codemagic (`bo1z-ios/codemagic.yaml`).
3. **Ausência de Arquivos Proprietários da Activision:** Nenhum FastFile, textura, som, modelo ou script proprietário de *Call of Duty: Black Ops* foi incluído no repositório. Todos os mapas, XModels, texturas RGBA8 e bancos PCM `22.05 kHz` executados na demonstração são 100% sintéticos/originais, mantendo não declarada a compatibilidade com FastFiles originais de varejo até que sejam testados com arquivos legalmente obtidos pelo usuário.
