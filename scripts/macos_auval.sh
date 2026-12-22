#!/bin/bash
# Build the native macOS AUv3, validate it with auval, and run the shared DSP harness.
# Component type / subtype / manufacturer: aufx / fltr / BLAM.
# BLAM matches the iOS Zero Chorus component. Zero Reverb uses Blam.
set -euo pipefail

ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

echo "---- host-free DSP harness ----"
CXX="${CXX:-clang++}" bash "$ROOT/tests/run_kernel_tests.sh"

echo "---- macOS app ----"
DERIVED="$ROOT/build/macos"
rm -rf "$DERIVED"
xcodebuild \
    -project "$ROOT/ZeroChorus/AudioUnit/ZeroFXChorus.xcodeproj" \
    -scheme ZeroChorusMac \
    -configuration Debug \
    -destination "platform=macOS" \
    -derivedDataPath "$DERIVED" \
    build \
    CODE_SIGN_IDENTITY="-" \
    CODE_SIGN_STYLE=Manual \
    ENABLE_HARDENED_RUNTIME=NO

APP="$(find "$DERIVED" -type d -name 'ZeroChorusMac.app' | head -n 1)"
if [ -z "$APP" ]; then
    echo "ZeroChorusMac.app was not produced"
    exit 1
fi
echo "Built $APP"

STAGE="${RUNNER_TEMP:-/tmp}/ZeroChorusMac.app"
rm -rf "$STAGE"
cp -R "$APP" "$STAGE"
EXT="$STAGE/Contents/PlugIns/ZeroChorusMacExtension.appex"
if [ ! -d "$EXT" ]; then
    echo "Audio Unit extension was not embedded"
    find "$STAGE" -maxdepth 4 -type d -print
    exit 1
fi
# Re-sign inside out and keep the sandbox entitlements. A bare ad-hoc
# signature drops them, and auval then cannot open the extension (-50).
codesign --force --sign - \
    "$STAGE/Contents/Frameworks/ZeroFXChorusFramework.framework"
codesign --force --sign - \
    --entitlements "$ROOT/ZeroChorus/AudioUnit/ZeroChorusMacExtension/ZeroChorusMacExtension.entitlements" \
    "$EXT"
codesign --force --sign - \
    --entitlements "$ROOT/ZeroChorus/AudioUnit/ZeroChorusMac/ZeroChorusMac.entitlements" \
    "$STAGE"

pluginkit -a -v "$EXT" || true
killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true
sleep 2

set +e
perl -e 'alarm 180; exec @ARGV' auval -v aufx fltr BLAM
status=$?
set -e
if [ "$status" -ne 0 ]; then
    echo "---- auval -a (Zero Chorus / BLAM) ----"
    auval -a 2>/dev/null | grep -i -e 'zero chorus' -e BLAM -e fltr || true
    echo "---- pluginkit ----"
    pluginkit -m -A 2>/dev/null | grep -i -e zerochorus -e blamsoft || true
    exit "$status"
fi
echo "auval passed"
