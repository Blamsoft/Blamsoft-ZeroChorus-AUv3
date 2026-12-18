#!/bin/bash
# Archive the native macOS Zero Chorus app and upload it to TestFlight
# processing. The App Store Connect app id is MAC_ASC_APP_ID when that env var
# is set, otherwise the id looked up for com.blamsoft.ZeroChorusMac
# (SKU ZeroChorusMac, version 1.0).
# Signs with Apple Distribution certificate 3YV6Y99BS6 and the Mac Installer
# Distribution identity in MAC_INSTALLER_P12_BASE64. Does not create or revoke
# certificates, submit for review, change pricing, or add testers.
# Secrets are read from the environment and are never printed.
set -euo pipefail

ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

: "${ASC_KEY_ID:?}"
: "${ASC_ISSUER_ID:?}"
: "${ASC_KEY_P8:?}"
: "${IOS_DIST_P12_BASE64:?}"
: "${IOS_DIST_P12_PASSWORD:?}"
: "${MAC_INSTALLER_P12_BASE64:?}"
: "${MAC_INSTALLER_P12_PASSWORD:?}"

TEAM="572SWLVR4Z"
MAC_ASC_APP_ID="${MAC_ASC_APP_ID:-}"
WORK="${RUNNER_TEMP:-/tmp}/zerochorus-mac-testflight"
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
LOOKED_UP="$(python3 "$ROOT/scripts/asc_api.py" mac-prereq)"
if [ -n "${MAC_ASC_APP_ID}" ] && [ "$LOOKED_UP" != "$MAC_ASC_APP_ID" ]; then
    echo "com.blamsoft.ZeroChorusMac resolved to ${LOOKED_UP}, MAC_ASC_APP_ID is ${MAC_ASC_APP_ID}"
    exit 1
fi
MAC_ASC_APP_ID="$LOOKED_UP"
echo "Mac App Store Connect app: $MAC_ASC_APP_ID"
python3 "$ROOT/scripts/asc_api.py" refresh-mac-profiles "$WORK/signing"

echo "Checking for a Mac Installer Distribution certificate"
set +e
python3 "$ROOT/scripts/asc_api.py" mac-installer-certs >"$WORK/installer-certs.txt"
installer_status=$?
set -e
if [ "$installer_status" -ne 0 ]; then
    cat <<'EOF'
No Mac Installer Distribution certificate is on the team.

The Mac App Store profiles for com.blamsoft.ZeroChorusMac and
com.blamsoft.ZeroChorusMac.AppExtension were created for Apple Distribution
certificate 3YV6Y99BS6. The package still has to be signed with a Mac Installer
Distribution certificate. This workflow does not create one and does not revoke
any certificate. Create that certificate on the Apple Developer site and export
its private key before uploading.
EOF
    exit "$installer_status"
fi
echo "Mac Installer Distribution certificate ids:"
cat "$WORK/installer-certs.txt"

printf '%s' "$IOS_DIST_P12_BASE64" | tr -d '[:space:]' | base64 -D > "$WORK/signing/dist.p12"
chmod 600 "$WORK/signing/dist.p12"
printf '%s' "$MAC_INSTALLER_P12_BASE64" | tr -d '[:space:]' | base64 -D > "$WORK/signing/installer.p12"
chmod 600 "$WORK/signing/installer.p12"
# Secrets stay mode 600. Everything created after this, including the archive
# and the installer package, must be readable or App Store Connect rejects the
# package with error 90255.
umask 022
if [ ! -s "$WORK/signing/dist.p12" ] || [ ! -s "$WORK/signing/installer.p12" ]; then
    echo "A signing secret did not decode to a certificate file"
    exit 1
fi

KC="$WORK/build.keychain"
KCPASS="$(openssl rand -hex 16)"
security create-keychain -p "$KCPASS" "$KC"
security default-keychain -s "$KC"
security unlock-keychain -p "$KCPASS" "$KC"
security set-keychain-settings -lut 3600 "$KC"
security list-keychains -d user -s "$KC"
security import "$WORK/signing/dist.p12" -k "$KC" -P "$IOS_DIST_P12_PASSWORD" -f pkcs12 -A \
    -T /usr/bin/codesign -T /usr/bin/security -T /usr/bin/productbuild -T /usr/bin/xcodebuild >/dev/null
security import "$WORK/signing/installer.p12" -k "$KC" -P "$MAC_INSTALLER_P12_PASSWORD" -f pkcs12 -A \
    -T /usr/bin/codesign -T /usr/bin/security -T /usr/bin/productbuild -T /usr/bin/xcodebuild >/dev/null
security set-key-partition-list -S apple-tool:,apple:,codesign:,productbuild: -s -k "$KCPASS" "$KC" >/dev/null
security find-identity -v -p codesigning "$KC" | grep -e 'Apple Distribution' -e 'valid identities' || true

INSTALLER_NAME="$(security find-identity -v -p basic "$KC" | sed -n 's/.*"\(3rd Party Mac Developer Installer:.*\)"/\1/p; s/.*"\(Mac Installer Distribution:.*\)"/\1/p' | head -n 1)"
if [ -z "$INSTALLER_NAME" ]; then
    cat <<'EOF'
A Mac Installer Distribution certificate exists on the team, but its private key
was not imported from MAC_INSTALLER_P12_BASE64. IOS_DIST_P12_BASE64 holds Apple
Distribution 3YV6Y99BS6 only. This workflow will not create another certificate.
Export the installer certificate and its private key into MAC_INSTALLER_P12_BASE64
before the .pkg can be signed.
EOF
    echo "Installer certificate ids on the team:"
    cat "$WORK/installer-certs.txt"
    exit 2
fi
echo "installer identity: $INSTALLER_NAME"

PROFILES="$HOME/Library/MobileDevice/Provisioning Profiles"
mkdir -p "$PROFILES"
for prov in "$WORK/signing/app.provisionprofile" "$WORK/signing/extension.provisionprofile"; do
    security cms -D -i "$prov" > "$WORK/profile.plist"
    UUID="$(/usr/libexec/PlistBuddy -c 'Print UUID' "$WORK/profile.plist")"
    cp "$prov" "$PROFILES/$UUID.provisionprofile"
    echo "installed profile $UUID"
done

ARCHIVE="$WORK/ZeroChorusMac.xcarchive"
rm -rf "$ARCHIVE"
set +e
xcodebuild \
    -project "$ROOT/ZeroChorus/AudioUnit/ZeroFXChorus.xcodeproj" \
    -scheme ZeroChorusMac \
    -configuration Release \
    -destination "generic/platform=macOS" \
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

VERSION="$(/usr/libexec/PlistBuddy -c 'Print :ApplicationProperties:CFBundleShortVersionString' "$ARCHIVE/Info.plist")"
BUILD="$(/usr/libexec/PlistBuddy -c 'Print :ApplicationProperties:CFBundleVersion' "$ARCHIVE/Info.plist")"
echo "archived ZeroChorusMac $VERSION ($BUILD)"

# App Store Connect rejects a Mac app without an ICNS icon that includes
# 512pt@2x (error 90236). The Mac target has no asset catalog, so add the icon
# built from the existing 1024x1024 App Store icon and sign the archive again.
APP="$ARCHIVE/Products/Applications/ZeroChorusMac.app"
mkdir -p "$APP/Contents/Resources"
cp "$ROOT/ZeroChorus/AudioUnit/ZeroChorusMac/AppIcon.icns" "$APP/Contents/Resources/AppIcon.icns"
/usr/libexec/PlistBuddy -c 'Delete :CFBundleIconFile' "$APP/Contents/Info.plist" >/dev/null 2>&1 || true
/usr/libexec/PlistBuddy -c 'Add :CFBundleIconFile string AppIcon' "$APP/Contents/Info.plist"
DIST_ID="$(security find-identity -v -p codesigning "$KC" | sed -n 's/.*) \([0-9A-F]*\) "Apple Distribution:.*/\1/p' | head -n 1)"
if [ -z "$DIST_ID" ]; then
    echo "Apple Distribution identity not found for re-signing"
    exit 1
fi
APPEX="$APP/Contents/PlugIns/ZeroChorusMacExtension.appex"
FW="$APP/Contents/Frameworks/ZeroFXChorusFramework.framework"
if [ -d "$FW" ]; then
    codesign --force --timestamp --sign "$DIST_ID" "$FW"
fi
codesign --force --timestamp --options runtime --entitlements "$ROOT/ZeroChorus/AudioUnit/ZeroChorusMacExtension/ZeroChorusMacExtension.entitlements" --sign "$DIST_ID" "$APPEX"
codesign --force --timestamp --options runtime --entitlements "$ROOT/ZeroChorus/AudioUnit/ZeroChorusMac/ZeroChorusMac.entitlements" --sign "$DIST_ID" "$APP"
codesign --verify --deep --strict "$APP"
echo "added AppIcon.icns and re-signed the archive"

# App Store Connect rejects packages holding files only root can read (error
# 90255). Make sure every file and directory in the archived app is readable.
chmod -R a+rX "$APP"
echo "---- archived app files that are not world-readable ----"
find "$APP" ! -perm -a+r -print
echo "---- ls -l@ of those files ----"
find "$APP" ! -perm -a+r -exec ls -l@ {} \;
echo "---- archived app mode summary ----"
find "$APP" -print0 | xargs -0 ls -ld@ | awk '{print $1}' | sort | uniq -c

cat >"$WORK/ExportOptions.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>method</key>
  <string>app-store-connect</string>
  <key>destination</key>
  <string>export</string>
  <key>signingStyle</key>
  <string>manual</string>
  <key>teamID</key>
  <string>${TEAM}</string>
  <key>signingCertificate</key>
  <string>Apple Distribution</string>
  <key>installerSigningCertificate</key>
  <string>${INSTALLER_NAME}</string>
  <key>uploadSymbols</key>
  <true/>
  <key>manageAppVersionAndBuildNumber</key>
  <false/>
  <key>provisioningProfiles</key>
  <dict>
    <key>com.blamsoft.ZeroChorusMac</key>
    <string>Zero Chorus Mac App Store</string>
    <key>com.blamsoft.ZeroChorusMac.AppExtension</key>
    <string>Zero Chorus Mac Extension App Store</string>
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
    >>"$WORK/xcodebuild.log" 2>&1
export_status=$?
set -e
if [ "$export_status" -ne 0 ]; then
    echo "export failed"
    fail_logs
    exit "$export_status"
fi

PKG="$(find "$WORK/export" -name '*.pkg' -print | head -n 1)"
if [ -z "$PKG" ]; then
    echo "export did not produce a package"
    find "$WORK/export" -print
    exit 1
fi
echo "exported $PKG"

EXPANDED="$WORK/pkg-expanded"
rm -rf "$EXPANDED"
pkgutil --expand-full "$PKG" "$EXPANDED"
echo "---- package payload files that are not world-readable ----"
find "$EXPANDED" ! -perm -a+r -print
echo "---- ls -l@ of those package files ----"
find "$EXPANDED" ! -perm -a+r -exec ls -l@ {} \;
UNREADABLE="$(find "$EXPANDED" ! -perm -a+r | wc -l | tr -d ' ')"
if [ "$UNREADABLE" != "0" ]; then
    echo "package payload has $UNREADABLE unreadable files; repairing and re-signing"
    chmod -R a+rX "$EXPANDED"
    FLAT="$WORK/resigned-unsigned.pkg"
    SIGNED="$WORK/resigned.pkg"
    pkgutil --flatten "$EXPANDED" "$FLAT"
    productsign --sign "$INSTALLER_NAME" "$FLAT" "$SIGNED"
    PKG="$SIGNED"
    rm -rf "$EXPANDED"
    pkgutil --expand-full "$PKG" "$EXPANDED"
    echo "---- unreadable files after repair ----"
    find "$EXPANDED" ! -perm -a+r -print
fi

# altool looks for AuthKey_<id>.p8 under private_keys in the working directory.
(
    cd "$WORK"
    xcrun altool --upload-app -f "$PKG" -t osx \
        --apiKey "$ASC_KEY_ID" --apiIssuer "$ASC_ISSUER_ID"
)
echo "uploaded (manual) $VERSION ($BUILD) to app $MAC_ASC_APP_ID"
