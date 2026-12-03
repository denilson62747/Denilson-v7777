# BO1 Zombies iOS — Relatório Técnico (Fase 12: Integração IWff T5, Painel Diagnóstico & Pipeline IPA)

## 1. Resumo das Alterações

1. **Validação estrita e diagnóstico completo (`bo1z-ios/include/bo1_fastfile.h`, `bo1z-ios/src/bo1_fastfile.cpp`, `bo1z-ios/src/bo1_assets.cpp`, `bo1z-ios/include/bo1_ios_import.h`, `bo1z-ios/src/bo1_ios_import.cpp`):**
   - Adicionado `FF_ERR_NO_SUPPORTED_ASSETS` e `DB_GetLastFastFileStatus`.
   - `DB_LoadFastFile` (ramo `IWff`) agora só marca `loaded = 1` e retorna `1` quando **ao menos 1 asset decodificável** foi registrado no Hunk (`loaded_count > 0`). Se o cabeçalho/stream zlib (`IWffu100` / `IWff0100` não cifrado) for reconhecido, mas todos os assets pertencerem a pools T5 ainda não decodificados (`XModel`, `GfxImage`, `ClipMap`, `Sound`), `loaded` permanece `0` e o retorno é `0`.
   - `Assets_LoadAndAuditZone` passou a verificar o retorno real de `DB_LoadFastFile` (`!ff_loaded || !ff_stat.loaded || ff_stat.asset_count == 0`) antes de liberar `ready_for_gameplay`.
   - `BO1ImportedFileInfo` foi expandido para expor: `magic` (`0x66665749` / `0x54416666`), `magic_str` (`IWff0100`, `IWffu100`, `TAff`, `TAfu`), `version`, `protection_type`, `decompression_status`, `decompressed_ok`, `compressed_size`, `uncompressed_size`, `xfile_size`, `asset_count` (declarados), `loaded_asset_count` (carregados no motor), `script_string_count`, `depend_count`, `valid_header`, `loaded_into_engine`, `validation_label` e `status_message`.
   - Nenhuma lógica de remoção de assinatura ou descriptografia foi adicionada para `IWff0100` protegido (RSA-2048/Salsa20).

2. **Painel de Diagnóstico FastFile no App iOS (`bo1z-ios/ios_app/BO1ViewController.mm`):**
   - Adicionado botão **`Diag .ff`** no HUD superior e painel modal **`Diagnostico FastFile (.ff)`** (com abertura automática após seleção via `Importar .ff` / `UIDocumentPickerViewController` e botões `Selecionar .ff`, `Reescanear zone/` e `Fechar`).
   - O painel exibe: arquivo/tamanho, magic ASCII + hexadecimal, versão, tipo de proteção, resultado da descompactação zlib + tamanho do `XFile`, contagem de assets carregados vs. declarados (`strings` e `deps`), resultado da validação e separação explícita entre `Cabecalho=RECONHECIDO/REJEITADO` e `Carga=SIM/NAO`.
   - Em falha de carga de um `.ff` importado (ex.: `IWff0100` cifrado/assinado ou `IWffu100` sem assets decodificáveis), o app mantém a sessão independente jogável e exibe o diagnóstico completo sem tratar o arquivo como carregado.

3. **Integração no Xcode & Pipeline Codemagic (`BO1ZombiesiOS.xcodeproj/project.pbxproj`, `src/xcode_gen.cpp`, `scripts/package_ipa.sh`, `bo1z-ios/codemagic.yaml`, `codemagic.yaml`):**
   - Cabeçalhos principais (`bo1_fastfile.h`, `bo1_zlib.h`, `bo1_ios_import.h`, `bo1_engine.h`, `BO1ViewController.h`) referenciados no grupo do projeto Xcode mantendo todos os 19 arquivos `.cpp` do motor (incluindo `bo1_zlib.cpp`, `bo1_fastfile.cpp`, `bo1_ios_import.cpp`) e os 4 arquivos Objective-C++ (`main.mm`, `AppDelegate.mm`, `BO1ViewController.mm`, `SceneDelegate.mm`) em `ARCHS = arm64`, `IPHONEOS_DEPLOYMENT_TARGET = 15.0`, `CLANG_CXX_LANGUAGE_STANDARD = c++20`.
   - `scripts/package_ipa.sh` atualizado para gravar log completo do `xcodebuild` em `build-ipa/xcodebuild_release_arm64.log` e auditar símbolos `DB_ValidateFastFileHeader` e `Import_InspectFastFile` no binário ARM64.
   - `bo1z-ios/codemagic.yaml` e `codemagic.yaml` (raiz) atualizados para o workflow `bo1z-ios-arm64-release-ipa` (`mac_mini_m2`), executando os 17 alvos de teste/runtime, compilando `libbo1z_engine.a` para `arm64-apple-ios`, gerando o `.ipa` (assinado se houver credenciais Apple ou `BO1ZombiesiOS-unsigned-sideload.ipa` via fallback), e publicando `.ipa`, `.a`, `logs/*.log` e relatórios como artefatos (preservando `bo1z-ios-arm64-build` e todo o projeto Android).

---

## 2. Resultados Reais dos Testes neste Ambiente (Linux x86_64 + QEMU AArch64)

| Verificação | Resultado | Observações |
| --- | --- | --- |
| Build CMake Release + 17 alvos nativos (incluindo `test_fastfile_v2_integrity` e `test_ios_stability_audit`) | **PASSOU (exit 0)** | Zero avisos em `bo1_ios_import.cpp`; validados `IWffu100` v473, `IWff0100` v453, rejeição `FF_ERR_ENCRYPTED_OR_SIGNED`, rejeição `FF_ERR_NO_SUPPORTED_ASSETS` e preservação `TAff` v417. |
| Build estático ARM64 + Mach-O ABI (`./bo1z-ios/scripts/build_arm64_ios.sh`) | **PASSOU (exit 0)** | `libbo1z_engine.a` (ARM64) e `test_macho_abi.o` (`Mach-O 64-bit object arm64`) gerados. |
| Suíte ARM64 em QEMU (`./bo1z-ios/scripts/run_arm64_tests.sh`) | **PASSOU (exit 0)** | Todos os **13 testes unitários e 3 runtimes** executados em `qemu-aarch64` passaram. Log salvo em `bo1z-ios/phase12_arm64_build_tests.log`. |
| Validação sintática YAML (`codemagic.yaml` e `bo1z-ios/codemagic.yaml`) | **PASSOU (exit 0)** | Workflows válidos no parser PyYAML. |
| Projeto Android (`compile_applet`) | **PASSOU** | Build Android íntegro; nenhum arquivo Android modificado. |
| Empacotamento Xcode / `.ipa` local (`./bo1z-ios/scripts/package_ipa.sh`) | **NÃO EXECUTÁVEL NESTE HOST** | `[ERRO] xcodebuild nao disponivel neste host (Linux/x86_64)` — exige runner `mac_mini_m2` do Codemagic (Xcode/iOS SDK). |

---

## 3. Limitações e Próximo Passo para Obter o `.ipa`

* **Ausência de Xcode/macOS neste container:** nenhum `.ipa` foi produzido localmente neste ambiente Linux; portanto, nenhum arquivo `.ipa` é declarado como gerado aqui.
* **Execução no Codemagic (`mac_mini_m2`):** execute o workflow **`bo1z-ios-arm64-release-ipa`** no Codemagic a partir do repositório atualizado para compilar `BO1ViewController.mm` + shaders Metal 3 + `AVAudioEngine` com o SDK `iphoneos` ARM64 e coletar os artefatos `.ipa` e `output/logs/*.log`.
* **FastFiles comerciais reais (`common.ff` / `common_zombie.ff`):** arquivos protegidos (`IWff0100` com assinatura/cifra retail) continuarão sendo bloqueados de forma explícita com diagnóstico `FF_ERR_ENCRYPTED_OR_SIGNED` no painel **Diag .ff**, pois não há remoção de assinatura nem descriptografia implementada.
