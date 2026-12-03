#!/bin/bash
set -euo pipefail

echo "================================================================="
echo "  BO1 ZOMBIES iOS: Build Release ARM64 e Geracao de IPA (iPhone 14 Pro)"
echo "================================================================="

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
cd "$PROJECT_ROOT"

if [ ! -f "$PROJECT_ROOT/BO1ZombiesiOS.xcodeproj/project.pbxproj" ] || [ ! -f "$PROJECT_ROOT/ios_app/Info.plist" ]; then
    echo "[ERRO] BO1ZombiesiOS.xcodeproj ou ios_app/Info.plist ausente."
    exit 1
fi

if ! command -v xcodebuild >/dev/null 2>&1; then
    echo "[ERRO] xcodebuild nao disponivel neste host ($(uname -s)/$(uname -m))."
    echo "A compilacao Release ARM64 e geracao do IPA exigem o runner mac_mini_m2 do Codemagic (Xcode macOS)."
    exit 1
fi

CONFIG="${CONFIGURATION:-Release}"
BUNDLE_ID="${BUNDLE_ID:-org.bo1port.zombies.ios}"
EXPORT_METHOD="${EXPORT_METHOD:-development}"
APPLE_TEAM_ID="${CM_APPLE_TEAM_ID:-${APPLE_TEAM_ID:-}}"
ALLOW_UNSIGNED_FALLBACK="${ALLOW_UNSIGNED_FALLBACK:-1}"
FORCE_UNSIGNED_IPA="${FORCE_UNSIGNED_IPA:-0}"

OUT_DIR="$PROJECT_ROOT/build-ipa"
ARCHIVE_PATH="$OUT_DIR/BO1ZombiesiOS.xcarchive"
EXPORT_DIR="$OUT_DIR/export"
EXPORT_PLIST="$OUT_DIR/ExportOptions.plist"
DECODED_PROFILE="$OUT_DIR/decoded_profile.plist"
PAYLOAD_DIR="$OUT_DIR/Payload"
BUILD_LOG="$OUT_DIR/xcodebuild_release_arm64.log"

rm -rf "$OUT_DIR"
rm -f "$PROJECT_ROOT"/BO1ZombiesiOS*.ipa
mkdir -p "$OUT_DIR" "$EXPORT_DIR"
: > "$BUILD_LOG"

echo "[1/5] Validando Info.plist para iOS 15.0+ ARM64 ($BUNDLE_ID)..."
plutil -lint "$PROJECT_ROOT/ios_app/Info.plist"

PROFILES_DIR="$HOME/Library/MobileDevice/Provisioning Profiles"
PROFILE_COUNT=0
if [ -d "$PROFILES_DIR" ]; then
    PROFILE_COUNT=$(find "$PROFILES_DIR" -maxdepth 1 -name "*.mobileprovision" 2>/dev/null | wc -l | tr -d ' ')
fi
SIGN_LINE=$(security find-identity -v -p codesigning 2>/dev/null | grep -E "Apple (Development|Distribution)|iPhone (Developer|Distribution)" | head -n 1 || true)

USE_SIGNED_BUILD=0
if [ "$FORCE_UNSIGNED_IPA" != "1" ] && [ "$PROFILE_COUNT" -gt 0 ] && [ -n "$SIGN_LINE" ]; then
    USE_SIGNED_BUILD=1
fi

if [ "$USE_SIGNED_BUILD" -eq 1 ]; then
    echo "[2/5] Credenciais Apple detectadas: executando build Release ASSINADO..."
    SIGN_IDENTITY=$(echo "$SIGN_LINE" | sed -E 's/.*"([^"]+)".*/\1/')
    FIRST_PROFILE=$(find "$PROFILES_DIR" -maxdepth 1 -name "*.mobileprovision" | head -n 1)
    security cms -D -i "$FIRST_PROFILE" > "$DECODED_PROFILE"

    PROFILE_UUID=$(/usr/libexec/PlistBuddy -c "Print :UUID" "$DECODED_PROFILE" 2>/dev/null || plutil -extract UUID raw -o - "$DECODED_PROFILE" 2>/dev/null || true)
    if [ -z "$APPLE_TEAM_ID" ]; then
        APPLE_TEAM_ID=$(/usr/libexec/PlistBuddy -c "Print :TeamIdentifier:0" "$DECODED_PROFILE" 2>/dev/null || plutil -extract TeamIdentifier.0 raw -o - "$DECODED_PROFILE" 2>/dev/null || true)
    fi

    if [ -z "$PROFILE_UUID" ] || [ -z "$APPLE_TEAM_ID" ]; then
        echo "[ERRO] Nao foi possivel extrair UUID ou TeamIdentifier do provisioning profile ($FIRST_PROFILE)."
        exit 1
    fi

    cat > "$EXPORT_PLIST" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>method</key>
    <string>${EXPORT_METHOD}</string>
    <key>teamID</key>
    <string>${APPLE_TEAM_ID}</string>
    <key>signingStyle</key>
    <string>manual</string>
    <key>signingCertificate</key>
    <string>${SIGN_IDENTITY}</string>
    <key>provisioningProfiles</key>
    <dict>
        <key>${BUNDLE_ID}</key>
        <string>${PROFILE_UUID}</string>
    </dict>
    <key>compileBitcode</key>
    <false/>
    <key>stripSwiftSymbols</key>
    <true/>
</dict>
</plist>
EOF

    echo "[3/5] Compilando Archive Release ARM64 (BO1ZombiesiOS.xcarchive)..."
    xcodebuild \
        -project BO1ZombiesiOS.xcodeproj \
        -scheme BO1ZombiesiOS \
        -sdk iphoneos \
        -destination "generic/platform=iOS" \
        -configuration "$CONFIG" \
        ARCHS=arm64 \
        PRODUCT_BUNDLE_IDENTIFIER="$BUNDLE_ID" \
        DEVELOPMENT_TEAM="$APPLE_TEAM_ID" \
        CODE_SIGN_STYLE=Manual \
        CODE_SIGN_IDENTITY="$SIGN_IDENTITY" \
        PROVISIONING_PROFILE_SPECIFIER="$PROFILE_UUID" \
        archive \
        -archivePath "$ARCHIVE_PATH" 2>&1 | tee -a "$BUILD_LOG"

    echo "[4/5] Exportando IPA assinado via xcodebuild -exportArchive..."
    xcodebuild -exportArchive \
        -archivePath "$ARCHIVE_PATH" \
        -exportPath "$EXPORT_DIR" \
        -exportOptionsPlist "$EXPORT_PLIST" 2>&1 | tee -a "$BUILD_LOG"

    GENERATED_IPA=$(find "$EXPORT_DIR" -maxdepth 1 -name "*.ipa" | head -n 1)
    if [ -z "$GENERATED_IPA" ] || [ ! -f "$GENERATED_IPA" ]; then
        echo "[ERRO] xcodebuild -exportArchive nao produziu nenhum arquivo .ipa em $EXPORT_DIR."
        exit 1
    fi

    FINAL_IPA="$PROJECT_ROOT/BO1ZombiesiOS.ipa"
    cp "$GENERATED_IPA" "$FINAL_IPA"

    echo "[5/5] Auditando binario ARM64 e assinatura do IPA gerado..."
    VERIFY_DIR="$OUT_DIR/verify"
    mkdir -p "$VERIFY_DIR"
    unzip -q "$FINAL_IPA" -d "$VERIFY_DIR"
    APP_BUNDLE=$(find "$VERIFY_DIR/Payload" -maxdepth 1 -name "*.app" | head -n 1)
    lipo -info "$APP_BUNDLE/BO1ZombiesiOS"
    codesign -dvv "$APP_BUNDLE" 2>&1 | grep -E "Authority|TeamIdentifier|Identifier|Format" || true
    rm -rf "$VERIFY_DIR"

    ls -lh "$FINAL_IPA"
    echo "[OK] IPA Release ARM64 ASSINADO gerado: $FINAL_IPA"
else
    if [ "$ALLOW_UNSIGNED_FALLBACK" != "1" ]; then
        echo "[ERRO] Certificado ou provisioning profile ausente (identidade='$SIGN_LINE', perfis=$PROFILE_COUNT)."
        exit 1
    fi

    echo "[2/5] Nenhum certificado Apple disponivel: gerando IPA Release ARM64 SEM ASSINATURA (pronto para sideload)..."
    echo "[3/5] Compilando BO1ZombiesiOS.app ($CONFIG) para iphoneos arm64 sem assinatura..."
    xcodebuild \
        -project BO1ZombiesiOS.xcodeproj \
        -scheme BO1ZombiesiOS \
        -sdk iphoneos \
        -arch arm64 \
        -configuration "$CONFIG" \
        SYMROOT="$OUT_DIR/Derived" \
        PRODUCT_BUNDLE_IDENTIFIER="$BUNDLE_ID" \
        CODE_SIGN_IDENTITY="" \
        CODE_SIGNING_REQUIRED=NO \
        CODE_SIGNING_ALLOWED=NO \
        build 2>&1 | tee -a "$BUILD_LOG"

    APP_PATH="$OUT_DIR/Derived/${CONFIG}-iphoneos/BO1ZombiesiOS.app"
    if [ ! -d "$APP_PATH" ] || [ ! -f "$APP_PATH/BO1ZombiesiOS" ]; then
        echo "[ERRO] Bundle .app ou binario ARM64 ausente em $APP_PATH"
        exit 1
    fi

    echo "[4/5] Preparando Payload/ para assinatura posterior (Sideloadly / AltStore / SideStore)..."
    mkdir -p "$PAYLOAD_DIR"
    cp -R "$APP_PATH" "$PAYLOAD_DIR/"
    rm -rf "$PAYLOAD_DIR/BO1ZombiesiOS.app/_CodeSignature"
    rm -f "$PAYLOAD_DIR/BO1ZombiesiOS.app/embedded.mobileprovision"

    lipo -info "$PAYLOAD_DIR/BO1ZombiesiOS.app/BO1ZombiesiOS"
    file "$PAYLOAD_DIR/BO1ZombiesiOS.app/BO1ZombiesiOS"
    plutil -extract UIApplicationSceneManifest.UISceneConfigurations.UIWindowSceneSessionRoleApplication.0.UISceneDelegateClassName raw -o - "$PAYLOAD_DIR/BO1ZombiesiOS.app/Info.plist"
    nm -gU "$PAYLOAD_DIR/BO1ZombiesiOS.app/BO1ZombiesiOS" | grep -E "SceneDelegate|AppDelegate|BO1ViewController|DB_ValidateFastFileHeader|Import_InspectFastFile" || true

    FINAL_IPA="$PROJECT_ROOT/BO1ZombiesiOS-unsigned-sideload.ipa"
    (cd "$OUT_DIR" && zip -qry "$FINAL_IPA" Payload)

    echo "[5/5] Auditando integridade do pacote IPA sem assinatura..."
    unzip -tq "$FINAL_IPA"
    ls -lh "$FINAL_IPA"
    echo "[OK] IPA Release ARM64 SEM ASSINATURA gerado (sideload): $FINAL_IPA"
    echo "[NOTA] Este IPA nao possui assinatura Apple; assine via Sideloadly, AltStore, SideStore ou Xcode para instalar no iPhone 14 Pro."
fi
