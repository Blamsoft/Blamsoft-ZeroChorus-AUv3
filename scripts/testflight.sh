#!/bin/bash
# Archive Zero Chorus and upload it to TestFlight processing.
# App Store Connect app 1056863629 (com.blamsoft.ZeroChorus).
# Signs with the Apple Distribution certificate in IOS_DIST_P12_BASE64
# (3YV6Y99BS6). Does not create or revoke certificates, submit for review,
# change metadata, or add testers. Secrets are never printed.
set -euo pipefail

ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

: "${ASC_KEY_ID:?}"
: "${ASC_ISSUER_ID:?}"
: "${ASC_KEY_P8:?}"
: "${IOS_DIST_P12_BASE64:?}"
: "${IOS_DIST_P12_PASSWORD:?}"

TEAM="572SWLVR4Z"
WORK="${RUNNER_TEMP:-/tmp}/zerochorus-testflight"
rm -rf "$WORK"
mkdir -p "$WORK/private_keys" "$WORK/signing"
umask 077
printf '%s\n' "$ASC_KEY_P8" > "$WORK/private_keys/AuthKey_${ASC_KEY_ID}.p8"
chmod 600 "$WORK/private_keys/AuthKey_${ASC_KEY_ID}.p8"
export ASC_KEY_PATH="$WORK/private_keys/AuthKey_${ASC_KEY_ID}.p8"

scrub() {
    grep -v -e 'BEGIN PRIVATE' -e 'BEGIN CERTIFICATE' -e 'BEGIN RSA' -e 'END PRIVATE' -e 'END CERTIFICATE' -e 'END RSA' || true
}

fail_logs() {
    echo "---- xcodebuild (tail) ----"
    if [ -f "$WORK/xcodebuild.log" ]; then
        tail -n 80 "$WORK/xcodebuild.log" | scrub
    fi
}

echo "Team ID: $TEAM"

printf '%s' "$IOS_DIST_P12_BASE64" | tr -d '[:space:]' | base64 -D > "$WORK/signing/dist.p12"
chmod 600 "$WORK/signing/dist.p12"
if [ ! -s "$WORK/signing/dist.p12" ]; then
    echo "IOS_DIST_P12_BASE64 did not decode to a certificate file"
    exit 1
fi

python3 "$ROOT/scripts/asc_api.py" refresh-ios-profiles "$WORK/signing"

KC="$WORK/build.keychain"
KCPASS="$(openssl rand -hex 16)"
security create-keychain -p "$KCPASS" "$KC"
security default-keychain -s "$KC"
security unlock-keychain -p "$KCPASS" "$KC"
security set-keychain-settings -lut 3600 "$KC"
security list-keychains -d user -s "$KC"
security import "$WORK/signing/dist.p12" -k "$KC" -P "$IOS_DIST_P12_PASSWORD" -f pkcs12 -A \
    -T /usr/bin/codesign -T /usr/bin/security -T /usr/bin/xcodebuild >/dev/null
security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$KCPASS" "$KC" >/dev/null
echo "imported Apple Distribution identity"
security find-identity -v -p codesigning "$KC" | grep -e 'Apple Distribution' -e 'valid identities' || true

PROFILES="$HOME/Library/MobileDevice/Provisioning Profiles"
mkdir -p "$PROFILES"
for prov in "$WORK/signing/app.mobileprovision" "$WORK/signing/extension.mobileprovision"; do
    security cms -D -i "$prov" > "$WORK/profile.plist"
    UUID="$(/usr/libexec/PlistBuddy -c 'Print UUID' "$WORK/profile.plist")"
    cp "$prov" "$PROFILES/$UUID.mobileprovision"
    echo "installed profile $UUID"
done

ARCHIVE="$WORK/ZeroChorus.xcarchive"
rm -rf "$ARCHIVE"
set +e
xcodebuild \
    -project "$ROOT/ZeroChorus/AudioUnit/ZeroFXChorus.xcodeproj" \
    -scheme ZeroFXChorusApp \
    -configuration Release \
    -destination 'generic/platform=iOS' \
    -archivePath "$ARCHIVE" \
    archive \
    CODE_SIGN_STYLE=Manual \
    "CODE_SIGN_IDENTITY=Apple Distribution" \
    DEVELOPMENT_TEAM="$TEAM" \
    >"$WORK/xcodebuild.log" 2>&1
archive_status=$?
set -e
if [ "$archive_status" -ne 0 ]; then
    echo "archive failed"
    fail_logs
    exit "$archive_status"
fi

cat >"$WORK/ExportOptions.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>method</key>
  <string>app-store-connect</string>
  <key>destination</key>
  <string>upload</string>
  <key>signingStyle</key>
  <string>manual</string>
  <key>teamID</key>
  <string>${TEAM}</string>
  <key>signingCertificate</key>
  <string>Apple Distribution</string>
  <key>uploadSymbols</key>
  <true/>
  <key>manageAppVersionAndBuildNumber</key>
  <false/>
  <key>provisioningProfiles</key>
  <dict>
    <key>com.blamsoft.ZeroChorus</key>
    <string>Zero Chorus App Store</string>
    <key>com.blamsoft.ZeroChorus.AppExtension</key>
    <string>Zero Chorus Extension App Store</string>
  </dict>
</dict>
</plist>
EOF

set +e
xcodebuild \
    -exportArchive \
    -archivePath "$ARCHIVE" \
    -exportPath "$WORK/export" \
    -exportOptionsPlist "$WORK/ExportOptions.plist" \
    -authenticationKeyPath "$ASC_KEY_PATH" \
    -authenticationKeyID "$ASC_KEY_ID" \
    -authenticationKeyIssuerID "$ASC_ISSUER_ID" \
    >>"$WORK/xcodebuild.log" 2>&1
export_status=$?
set -e
if [ "$export_status" -ne 0 ]; then
    echo "export/upload failed"
    fail_logs
    exit "$export_status"
fi
echo "uploaded (manual) to app 1056863629"
