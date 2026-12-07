#!/bin/sh
# Деплой hypr-vsync. Qt уже в префиксе стека.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
R=/data/local/tmp/hypr

[ -x "$HERE/build/hypr-vsync" ] || { echo "не собран: sh hypr-vsync/build.sh"; exit 1; }

adb shell "su -c 'mkdir -p $R/vsync $R/powermenu/fonts $R/lib/wsegl'"
adb push "$HERE/build/hypr-vsync" "$R/vsync/hypr-vsync" >/dev/null
adb push "$HERE/main.qml" "$HERE/vsync.sh" "$R/vsync/" >/dev/null
adb shell "su -c 'cp /system/fonts/Roboto-Regular.ttf $R/powermenu/fonts/ 2>/dev/null; chmod -R a+rX $R/vsync; chmod 755 $R/vsync/hypr-vsync $R/vsync/vsync.sh'"
echo "deployed to $R/vsync"
