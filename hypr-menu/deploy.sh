#!/bin/sh
# Деплой hypr-menu: бинарь + QML + обёртка + шрифты.
# Qt/plugins/qml уже в префиксе стека (scripts/deploy.sh копирует $R/lib, plugins, qml).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HA="$(dirname "$HERE")"
R=/data/local/tmp/hypr

[ -x "$HERE/build/hypr-menu" ] || { echo "не собран: sh hypr-menu/build.sh"; exit 1; }

adb shell "su -c 'mkdir -p $R/menu/fonts $R/lib/wsegl'"

adb push "$HERE/build/hypr-menu" "$R/menu/hypr-menu" >/dev/null
adb push "$HERE/main.qml" "$HERE/menu.sh" "$R/menu/" >/dev/null
adb shell "su -c 'cp /system/fonts/Roboto-Regular.ttf $R/menu/fonts/ 2>/dev/null; cp /system/fonts/NotoColorEmoji.ttf $R/menu/fonts/ 2>/dev/null; chmod -R a+rX $R/menu $R/lib/wsegl; chmod 755 $R/menu/hypr-menu $R/menu/menu.sh'"
echo "deployed to $R/menu"
