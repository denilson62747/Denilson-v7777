# Relatório Técnico — Fase 11 & Correção de Crash UIKit Scene Lifecycle (`BO1 Zombies iOS`)

**Projeto:** BO1 Zombies iOS (Adaptação Nativa ARM64 / Metal 3 — Alvo: iPhone 14 Pro / iOS 15.0 .. 27.3 Beta)  
**Escopo:** `/bo1z-ios/` e `/codemagic.yaml` (projeto Android original integralmente preservado e verificado via `compile_applet`)  
**Status Real da Geração de IPA neste Host:** **NÃO GERADO NESTE AMBIENTE (`Linux/x86_64`)** — `package_ipa.sh` encerrou com `PACKAGE_IPA_EXIT=1` por ausência de `xcodebuild`/SDK Apple neste container; a compilação Release ARM64 via `xcodebuild`, geração do `.ipa` (assinado ou `BO1ZombiesiOS-unsigned-sideload.ipa`) e teste físico no iPhone 14 Pro dependem da execução do workflow `bo1z-ios-arm64-release-ipa` no runner `mac_mini_m2` do Codemagic.

---

## 1. Causa Raiz Real do Crash na Inicialização (`SIGTRAP` / `EXC_BREAKPOINT`)

- **Assinatura do Crash:** `___UIApplicationEvaluateRuntimeIssueForNoSceneLifecycleAdoption_block_invoke` na Thread 0 durante a criação da Scene pelo UIKit (`iPhone15,2` / iOS 27.3 Beta, Bundle ID re-assinado `org.bo1port.zombies.ios.L76LBW53NG`).
- **O que estava errado no projeto:**
  1. **`bo1z-ios/ios_app/Info.plist`:** Ausência total da chave **`UIApplicationSceneManifest`** (`UIApplicationSupportsMultipleScenes` e `UISceneConfigurations` -> `UIWindowSceneSessionRoleApplication` -> `UISceneDelegateClassName`).
  2. **`bo1z-ios/ios_app/AppDelegate.h` e `AppDelegate.mm`:** Implementação exclusiva do ciclo legado pré-iOS 13 (`UIWindow` criada com `[[UIWindow alloc] initWithFrame:[[UIScreen mainScreen] bounds]]` em `application:didFinishLaunchingWithOptions:` e eventos `applicationWillResignActive:` / `applicationDidEnterBackground:` / `applicationWillEnterForeground:` / `applicationDidBecomeActive:`), sem `UISceneDelegate` e sem `application:configurationForConnectingSceneSession:options:`.
  3. **Impacto no iOS 27.3 Beta:** O UIKit avalia a adoção do ciclo de vida `UIScene` após `didFinishLaunchingWithOptions:` (`_UIApplicationEvaluateRuntimeIssueForNoSceneLifecycleAdoption`) e dispara `EXC_BREAKPOINT` (`SIGTRAP`) encerrando o aplicativo imediatamente quando `UIApplicationSceneManifest` / `UIWindowSceneDelegate` não estão presentes.

---

## 2. Correções Implementadas (Preservando Motor, Metal, Áudio e Gameplay)

| Arquivo | Alteração Realizada |
| :--- | :--- |
| `bo1z-ios/ios_app/SceneDelegate.h` e `SceneDelegate.mm` *(Novos)* | Implementado `SceneDelegate <UIWindowSceneDelegate>` com criação única de `UIWindow` via `[[UIWindow alloc] initWithWindowScene:windowScene]`, instância compartilhada única `s_sharedRootViewController` (`BO1ViewController`), `[self.window makeKeyAndVisible]` e delegação de `sceneWillResignActive:`, `sceneDidEnterBackground:`, `sceneWillEnterForeground:`, `sceneDidBecomeActive:` e `sceneDidDisconnect:` para `pauseRenderingAndAudioForBackground` / `resumeRenderingAndAudioFromBackground`. |
| `bo1z-ios/ios_app/AppDelegate.h` e `AppDelegate.mm` | Removida propriedade `UIWindow *window` e criação legada via `UIScreen.mainScreen.bounds`; implementado `application:configurationForConnectingSceneSession:options:` retornando `UISceneConfiguration` (`Default Configuration`, `[SceneDelegate class]`) e removidos os callbacks duplicados de foreground/background para evitar conflito com o `SceneDelegate`. |
| `bo1z-ios/ios_app/Info.plist` | Adicionada chave `UIApplicationSceneManifest` (`UIApplicationSupportsMultipleScenes = false`, `UIWindowSceneSessionRoleApplication` -> `UISceneConfigurationName = Default Configuration`, `UISceneDelegateClassName = SceneDelegate`), preservando `MinimumOSVersion = 15.0` e demais permissões/capacidades. |
| `bo1z-ios/ios_app/BO1ViewController.mm` | Adicionada guarda de inicialização única (`BO1_Engine_GetStatus()`, `MetalRenderer_GetStats()`) em `viewDidLoad` com viewport fallback (`2556x1179`) antes do primeiro layout, além de `viewDidLayoutSubviews` para alinhar `metalView.frame` e `damageOverlay.frame` após conexão da `UIWindowScene`. |
| `bo1z-ios/src/xcode_gen.cpp` & `BO1ZombiesiOS.xcodeproj/project.pbxproj` | Adicionado `SceneDelegate.mm` (`F10023` / `B10023`) aos alvos Xcode (**23 fontes**, **8 frameworks**). |
| `bo1z-ios/scripts/package_ipa.sh` | Adicionada verificação pós-build de `UIApplicationSceneManifest` no `Info.plist` empacotado e dos símbolos `SceneDelegate`/`AppDelegate`/`BO1ViewController` no binário Mach-O ARM64, mantendo modo assinado (`BO1ZombiesiOS.ipa`) e fallback sem assinatura para sideload (`BO1ZombiesiOS-unsigned-sideload.ipa`). |

---

## 3. Verificações Reais Executadas Neste Container (`Linux x86_64` + `QEMU AArch64`)

1. **Validação `Info.plist` (`plistlib`):** `INFO_PLIST_SCENE_MANIFEST_OK` (`UIApplicationSupportsMultipleScenes=False`, `UISceneConfigurationName='Default Configuration'`, `UISceneDelegateClassName='SceneDelegate'`, `MinimumOSVersion='15.0'`).
2. **CMake Release + `test_ios_stability_audit` + `phase9_playable_demo` + `bo1_device_validation_harness`:** todos executados e aprovados (`exit 0`); `BO1ZombiesiOS.xcodeproj/project.pbxproj` regenerado contendo `SceneDelegate.mm`.
3. **Compilação ARM64 (`./bo1z-ios/scripts/build_arm64_ios.sh`):** `exit 0` (`libbo1z_engine.a` em AArch64 e `test_macho_abi.o` em `Mach-O 64-bit arm64 object`).
4. **Testes e Runtimes AArch64 sob QEMU (`./bo1z-ios/scripts/run_arm64_tests.sh`):** todos os **13 testes** + **3 runtimes integrados** aprovados (`exit 0`).
5. **Empacotamento IPA neste container (`./bo1z-ios/scripts/package_ipa.sh`):** `PACKAGE_IPA_EXIT=1` (`[ERRO] xcodebuild nao disponivel neste host (Linux/x86_64).`).
6. **Preservação do Projeto Android (`compile_applet`):** compilação Android aprovada sem alterações fora do escopo iOS/Codemagic.

---

## 4. Limitações e Próximos Passos Reais para Emissão do IPA e Teste no iPhone 14 Pro

- **Por que não há `.ipa` nem confirmação física ainda:** este ambiente Linux não possui `xcodebuild`, compilador Objective-C++ da Apple, SDK `iphoneos` nem runner `mac_mini_m2` conectado. Portanto, **não** declaramos que o IPA foi gerado nem que a abertura no iPhone 14 Pro (iOS 27.3 Beta) foi testada ainda.
- **Execução no Codemagic (`mac_mini_m2`):** ao enviar o commit ao GitHub e disparar o workflow **`bo1z-ios-arm64-release-ipa`** (presente em `/codemagic.yaml` e `bo1z-ios/codemagic.yaml`), o runner `mac_mini_m2` compilará os 23 arquivos (incluindo `SceneDelegate.mm`, `AppDelegate.mm`, `BO1ViewController.mm` e shaders Metal) para `arm64` Release e publicará o artefato **`BO1ZombiesiOS.ipa`** (se assinado) ou **`BO1ZombiesiOS-unsigned-sideload.ipa`** (sem assinatura, compatível com Sideloadly / AltStore / SideStore) em `output/` e `bo1z-ios/`.
