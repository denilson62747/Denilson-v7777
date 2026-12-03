# Relatório Técnico — Fase 8: Sistema de Assets e Mapas (`BO1 Zombies iOS`)

**Projeto:** BO1 Zombies iOS (Adaptação Nativa ARM64 / Metal 3)  
**Escopo:** Diretório isolado `/bo1z-ios/` (projeto Android original integralmente preservado e verificado via `compile_applet`)  
**Arquitetura-alvo:** `arm64-apple-ios` / AArch64 (`ArenaPtr<T>` de 32 bits em Arena Hunk contígua)  
**Licença de Referência:** GPL-3.0 (código limpo e independente; zero ativos proprietários da Activision incluídos)

---

## 1. Resumo Executivo

Na **Fase 8**, o runtime da Fase 7 foi estendido para suportar um pipeline completo de carregamento, validação e renderização de assets e mapas binários em **ARM64**:

- **Parser FastFile v2 & Zlib Próprio:** Codec RFC 1950/1951 (DEFLATE) + CRC32 IEEE + Adler32 em C++ puro (`bo1_zlib.h/.cpp`), sem dependência externa de `libz` no sysroot ARM64.
- **Validação Rígida de Cabeçalhos & Integridade:** `DB_ValidateFastFileHeader` valida magic (`TAff`/`TAfu`), versão `417` (`0x01A1`), limites de payload (`MAX_FASTFILE_ASSETS`, `MAX_FASTFILE_PAYLOAD`), truncamento e CRC32 antes da leitura do payload.
- **Grafo de Referências Cruzadas:** `XAssetRefLink` (`16 B` na Arena Hunk via `ArenaPtr<T>`) conecta `GAMEWORLD_SP -> CLIPMAP_SP / MATERIAL`, `XMODEL -> MATERIAL -> IMAGE`, com detecção DFS de ciclos e links ausentes via `DB_ResolveDependencies`.
- **Loaders de Texturas RGBA8, Materiais e XModels 3D:** `Tex_LoadFromAsset` (`TEX8`), `Mat_LoadFromAsset` (`MAT1` com técnicas `BO1ShaderTechnique`) e `Model_LoadFromAsset` (`XMD1` com validação de limites de vértices/índices) alocados integralmente na **Arena Hunk** (`Hunk_AllocLow`) para compatibilidade estrita com `ArenaPtr<void>` em `gentity_s::model_asset`.
- **Carregador de Mapas & Colisões (`cplane_s`):** `MapLoader_LoadFromDB` carrega `GAMEWORLD_SP` (`GWSP`) e `CLIPMAP_SP` (`CLIP`, 6 planos `cplane_s` de 20 B por brush). `CM_TraceRay` realiza oclusão de projéteis em `PW_FireActiveWeapon` e `CM_ResolvePlayerMovement` resolve deslizamento AABB/cilíndrico em `G_RunEntities`.
- **Metal 3 Texturizado & Alinhado:** `MetalUniforms` alinhado a 16 bytes SIMD (`float4x4` e `float4`, sem mismatch de `float3x3`), `bo1_fragment_textured` (`texture2d<float>` + `sampler`) e registro/upload de texturas RGBA8 no `BO1ViewController.mm`.
- **Importação Legal via iOS Files:** `bo1_ios_import.h/.cpp` + `UIDocumentPickerDelegate` + botão `"Importar .ff"` em `BO1ViewController.mm` (usando `UniformTypeIdentifiers` para copiar e validar `.ff` fornecidos pelo usuário em `Documents/zone/`).

---

## 2. Arquitetura e Módulos Adicionados / Atualizados

| Subsistema | Arquivos | Responsabilidade Principal |
| :--- | :--- | :--- |
| **Codec Zlib & CRC32** | `include/bo1_zlib.h`, `src/bo1_zlib.cpp` | `BO1_CRC32`, `BO1_Adler32`, `BO1_ZlibCompress`, `BO1_ZlibDecompress` (stored/fixed/dynamic Huffman). |
| **FastFile v2 & Grafo Refs** | `include/bo1_fastfile.h`, `src/bo1_fastfile.cpp` | Validação de cabeçalho/CRC32, descompressão zlib, registro `XAssetEntry` e grafo `XAssetRefLink` (`DB_ResolveDependencies`). |
| **Texturas, Materiais & XModels** | `include/bo1_asset_loaders.h`, `src/bo1_asset_loaders.cpp` | Parsing `TEX8` (RGBA8888), `MAT1`, `XMD1`, tabelas em Hunk Arena, builders procedurais independentes. |
| **Mapas & Colisões (`cplane_s`)** | `include/bo1_map_loader.h`, `src/bo1_map_loader.cpp` | Parsing `GWSP`/`CLIP`, geração de 6 `cplane_s` por brush, `CM_TraceRay`, `CM_ResolvePlayerMovement`, `DB_CreateSyntheticMapFastFile`. |
| **Importador iOS Files** | `include/bo1_ios_import.h`, `src/bo1_ios_import.cpp` | Inspeção, cópia segura para `Documents/zone/` e varredura de arquivos `.ff` importados pelo usuário. |
| **Metal 3 & ViewController** | `include/bo1_metal_pipeline.h`, `src/bo1_metal_pipeline.cpp`, `ios_app/BO1ViewController.h/.mm` | Shader MSL `bo1_fragment_textured`, `MetalUniforms` 16B-aligned, upload `MTLTexture` RGBA8 e `UIDocumentPickerViewController`. |
| **Integração Gameplay & Build** | `src/bo1_engine.cpp`, `src/bo1_entity.cpp`, `src/bo1_player_weapons.cpp`, `src/bo1_spawner.cpp`, `src/bo1_zones.cpp`, `src/bo1_assets.cpp`, `src/xcode_gen.cpp`, `CMakeLists.txt`, `codemagic.yaml` | Colisão jogador/parede, oclusão de disparos, vinculação `model_asset`, geração Xcode (21 fontes, 7 frameworks) e pipeline Codemagic. |

---

## 3. Garantias de ABI 32-bit em `arm64-apple-ios` (Mach-O)

Validado diretamente com `clang++ -target arm64-apple-ios -std=c++20 -O2 -ffreestanding -c tests/test_macho_abi.cpp`:

- `sizeof(FastFileHeader) == 24`
- `sizeof(XAssetEntry) == 16` (`ArenaPtr<const char>`, `ArenaPtr<void>`)
- `sizeof(XAssetRefLink) == 16`
- `sizeof(BO1TextureBinaryHeader) == 20` / `sizeof(BO1TextureAsset) == 28`
- `sizeof(BO1MaterialBinary) == 88` / `sizeof(BO1MaterialAsset) == 32`
- `sizeof(BO1ModelBinaryHeader) == 100` / `sizeof(BO1ModelAsset) == 48`
- `sizeof(BO1MapBrushBinary) == 96` / `sizeof(BO1MapWorldHeader) == 68` / `sizeof(BO1ClipMapHeader) == 12`
- `sizeof(BO1LoadedBrush) == 160` (inclui `cplane_s planes[6]`)
- `sizeof(gentity_s) == 136` (`model_asset` em `0x84` como `ArenaPtr<void>` de 4 bytes apontando para `BO1ModelAsset` alocado na Arena Hunk)

---

## 4. Resultados de Compilação e Testes Automatizados

### 4.1 Compilação Cruzada ARM64 & Mach-O (`scripts/build_arm64_ios.sh`)
- `bo1_map_loader.o`: `ELF 64-bit LSB relocatable, ARM aarch64`
- `libbo1z_engine.a`: `current ar archive` (20 objetos compilados com `clang++ -target aarch64-linux-gnu`)
- `test_macho_abi.o`: `Mach-O 64-bit arm64 object` (`clang++ -target arm64-apple-ios -ffreestanding`)
- Símbolos Fase 8 confirmados via `llvm-nm`: `BO1_ZlibCompress`, `BO1_ZlibDecompress`, `DB_ValidateFastFileHeader`, `Tex_LoadFromAsset`, `Mat_LoadFromAsset`, `Model_LoadFromAsset`, `MapLoader_LoadFromDB`, `CM_TraceRay`, `Import_CopyLegitimateFastFile`.

### 4.2 Execução Nativa x86_64 e Emulação ARM64 (`aarch64-linux-gnu-g++` + `qemu-aarch64`)
Todos os **11 testes unitários** e **2 runtimes integrados** passaram sem falhas tanto no host quanto em ARM64 via QEMU:

| Executável | Escopo Validado | Resultado (Host & ARM64 QEMU) |
| :--- | :--- | :--- |
| `test_ptr32_abi` .. `test_assets_weapons_metal` | Regressão completa Fases 2–7 (ABI, Hunk, FastFile, Metal, Entidades, Estados, Zonas, Armas) | **PASSOU (9/9)** |
| `test_fastfile_v2_integrity` | CRC32, roundtrip Zlib + rejeição de corrupção, validação negativa (`NOT_FOUND`, `BAD_MAGIC`, `VERSION`, `BOUNDS`, `CRC_MISMATCH`), grafo de refs (válido, ausente, ciclo) e `bo1_ios_import` | **PASSOU** |
| `test_assets_textures_models_map` | FastFile sintético de mapa comprimido em Zlib (`16 assets`, `9609 B -> 1351 B`), texturas `16x16` RGBA8, materiais, XModels + rejeição de índice fora de bounds, 6 brushes / 36 `cplane_s`, `CM_TraceRay`, `CM_ResolvePlayerMovement` e submissão Metal 3 (`6 brushes`, `1 XModel`, `72 vértices`, `324 índices`) | **PASSOU** |
| `phase7_integrated_runtime` | Compatibilidade retroativa do runtime Fase 7 | **PASSOU** |
| `phase8_integrated_runtime` | Fluxo completo: geração de `.ff` Zlib -> cópia via `Import_CopyLegitimateFastFile` -> `BO1_Engine_LoadZone` -> verificação de 16 assets / 4 texturas / 4 materiais / 3 modelos / 6 brushes -> bloqueio de tiro por pilar central -> dano em linha limpa -> colisão sem atravessar pilar -> 60 frames Metal 3 | **PASSOU** |
| Projeto Android (`compile_applet`) | Preservação integral do aplicativo Android original | **Build succeeded** |

---

## 5. Limitações Conhecidas e Conformidade Legal (GPL-3.0)

1. **Geração Física de `.ipa` / Xcode:** Este container opera em Linux x86_64 (sem `xcodebuild` ou SDK proprietário `iphoneos` completo). A compilação `.mm` (Objective-C++), linkagem com `Metal.framework` / `UniformTypeIdentifiers.framework` e empacotamento do `BO1ZombiesiOS-dev.ipa` permanecem configurados em `codemagic.yaml` (`mac_mini_m2`) e `scripts/package_ipa.sh`, usando o `BO1ZombiesiOS.xcodeproj` regenerado com 21 arquivos-fonte e 7 frameworks.
2. **Compatibilidade com FastFiles Comerciais da Activision:** Nenhum arquivo proprietário da Activision (FastFiles originais, IWD, texturas, áudios ou scripts de *Black Ops 1*) foi incorporado ao repositório. Os formatos `TAff` v417, `TEX8`, `MAT1`, `XMD1`, `GWSP` e `CLIP` foram implementados como formatos binários documentados/sintéticos para testes independentes; **não se declara compatibilidade binária com FastFiles originais de varejo** sem inspeção e testes específicos em arquivos legalmente obtidos pelo usuário.
3. **Obrigações GPL-3.0:** O repositório de referência utiliza licença GPL-3.0; toda derivação ou distribuição pública de binários `.ipa` exige disponibilização integral do código-fonte correspondente e dos scripts de build sob os termos da GPL-3.0, mantendo separação estrita entre código-fonte aberto e ativos proprietários externos fornecidos apenas pelo usuário final em `Documents/zone/`.
