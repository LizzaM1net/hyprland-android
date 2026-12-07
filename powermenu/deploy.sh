#!/bin/sh
# Деплой powermenu: QML-конфиг + обёртка + шрифты.
# Quickshell (бинарь + qml/Quickshell) едет со стеком — scripts/deploy.sh.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HA="$(dirname "$HERE")"
R=/data/local/tmp/hypr

adb shell "su -c 'test -x $R/bin/quickshell'" 2>/dev/null \
  || { echo "нет $R/bin/quickshell на устройстве — сначала sh scripts/deploy.sh"; exit 1; }

adb shell "su -c 'mkdir -p $R/powermenu/fonts $R/powermenu/xdg/data $R/powermenu/xdg/state $R/powermenu/xdg/cache'"

adb push "$HERE/shell.qml" "$HERE/powermenu.sh" "$R/powermenu/" >/dev/null
adb shell "su -c 'cp /system/fonts/Roboto-Regular.ttf $R/powermenu/fonts/ 2>/dev/null; cp /system/fonts/NotoColorEmoji.ttf $R/powermenu/fonts/ 2>/dev/null; chmod -R a+rX $R/powermenu; chmod 755 $R/powermenu/powermenu.sh'"
echo "deployed to $R/powermenu"
