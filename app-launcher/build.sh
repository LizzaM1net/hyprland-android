#!/bin/bash
# Сборка APK без Gradle: aapt2 → javac → d8 → zip → zipalign → apksigner.
#   ./app-launcher/build.sh            # собрать build/hyprlauncher-signed.apk
#   ./app-launcher/build.sh --install  # и поставить на устройство
# libxposed stubs только на compile classpath, в dex не попадают.
# META-INF/xposed/* — формат модуля Vector 2.x (API 101+).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SDK="${ANDROID_SDK:-$HOME/Development/sdk}"
BT="$SDK/build-tools/36.1.0"
PLAT="$SDK/platforms/android-35/android.jar"
OUT="$HERE/build"

rm -rf "$OUT/classes" "$OUT/dex" "$OUT/stubs" "$OUT/res.zip"
mkdir -p "$OUT/classes" "$OUT/dex" "$OUT/stubs"

"$BT/aapt2" compile --dir "$HERE/res" -o "$OUT/res.zip"
"$BT/aapt2" link -o "$OUT/base.apk" -I "$PLAT" --manifest "$HERE/AndroidManifest.xml" \
    --min-sdk-version 31 --target-sdk-version 35 --auto-add-overlay \
    "$OUT/res.zip"

find "$HERE/libxposed-stubs" -name '*.java' > "$OUT/stub-sources.txt"
javac -source 1.8 -target 1.8 -bootclasspath "$PLAT" -classpath "$PLAT" -d "$OUT/stubs" \
    @"$OUT/stub-sources.txt"

find "$HERE/src" -name '*.java' > "$OUT/sources.txt"
javac -source 1.8 -target 1.8 -bootclasspath "$PLAT" \
    -classpath "$PLAT:$OUT/stubs" -d "$OUT/classes" \
    @"$OUT/sources.txt"
[ -d "$OUT/classes/ru" ] || { echo "javac failed"; exit 1; }

"$BT/d8" --release --lib "$PLAT" --min-api 31 --output "$OUT/dex" $(find "$OUT/classes" -name '*.class')
(cd "$OUT/dex" && zip -q -j "$OUT/base.apk" classes.dex)
(cd "$HERE/xposed-meta" && zip -q -r "$OUT/base.apk" META-INF)

"$BT/zipalign" -f 4 "$OUT/base.apk" "$OUT/hyprlauncher.apk"

KS="$HERE/keys/debug.keystore"
mkdir -p "$HERE/keys"
[ -f "$KS" ] || keytool -genkeypair -keystore "$KS" -storetype PKCS12 -alias hypr -keyalg RSA -keysize 2048 \
    -validity 10000 -storepass hyprland -keypass hyprland -dname "CN=Hyprland Launcher" >/dev/null 2>&1

"$BT/apksigner" sign --ks "$KS" --ks-pass pass:hyprland --key-pass pass:hyprland \
    --out "$OUT/hyprlauncher-signed.apk" "$OUT/hyprlauncher.apk"

echo "OK: $OUT/hyprlauncher-signed.apk"

if [ "${1:-}" = "--install" ]; then
    adb install --no-incremental -r "$OUT/hyprlauncher-signed.apk"
    adb shell su -c '/data/adb/lspd/cli modules enable ru.slujak.hyprlauncher'
    adb shell su -c '/data/adb/lspd/cli scope set ru.slujak.hyprlauncher com.android.systemui/0'
    adb shell su -c 'kill $(pidof com.android.systemui) 2>/dev/null || true'
    echo "Vector: module enabled, scope=SystemUI, SystemUI restarted"
fi
