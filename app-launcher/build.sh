#!/bin/bash
# Сборка APK лаунчера без Gradle: aapt2 → javac → d8 → zip → zipalign → apksigner.
#   ./app-launcher/build.sh            # собрать build/hyprlauncher-signed.apk
#   ./app-launcher/build.sh --install  # и поставить на устройство
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SDK="${ANDROID_SDK:-$HOME/Development/sdk}"
BT="$SDK/build-tools/36.1.0"
PLAT="$SDK/platforms/android-35/android.jar"
OUT="$HERE/build"

mkdir -p "$OUT/classes" "$OUT/dex"

"$BT/aapt2" link -o "$OUT/base.apk" -I "$PLAT" --manifest "$HERE/AndroidManifest.xml" \
    --min-sdk-version 31 --target-sdk-version 35 --auto-add-overlay

find "$HERE/src" -name '*.java' > "$OUT/sources.txt"
javac -source 1.8 -target 1.8 -bootclasspath "$PLAT" -classpath "$PLAT" -d "$OUT/classes" \
    @"$OUT/sources.txt" 2>&1 | grep -v "deprecated\|deprecat" || true
[ -d "$OUT/classes/ru" ] || { echo "javac failed"; exit 1; }

"$BT/d8" --release --lib "$PLAT" --min-api 31 --output "$OUT/dex" $(find "$OUT/classes" -name '*.class')
(cd "$OUT/dex" && zip -q -j "$OUT/base.apk" classes.dex)

"$BT/zipalign" -f 4 "$OUT/base.apk" "$OUT/hyprlauncher.apk"

KS="$HERE/keys/debug.keystore"
mkdir -p "$HERE/keys"
[ -f "$KS" ] || keytool -genkeypair -keystore "$KS" -storetype PKCS12 -alias hypr -keyalg RSA -keysize 2048 \
    -validity 10000 -storepass hyprland -keypass hyprland -dname "CN=Hyprland Launcher" >/dev/null 2>&1

"$BT/apksigner" sign --ks "$KS" --ks-pass pass:hyprland --key-pass pass:hyprland \
    --out "$OUT/hyprlauncher-signed.apk" "$OUT/hyprlauncher.apk"

echo "OK: $OUT/hyprlauncher-signed.apk"

if [ "${1:-}" = "--install" ]; then
    adb install -r "$OUT/hyprlauncher-signed.apk"
    adb shell am start -n ru.slujak.hyprlauncher/.MainActivity
fi
