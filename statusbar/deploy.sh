#!/bin/sh
# Деплой statusbar: display.json из живого Android (query-display.sh), QML, обёртка, шрифты.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HA="$(dirname "$HERE")"
R=/data/local/tmp/hypr

adb shell "su -c 'test -x $R/bin/quickshell'" 2>/dev/null \
  || { echo "нет $R/bin/quickshell на устройстве — сначала sh scripts/deploy.sh"; exit 1; }

adb shell "su -c 'mkdir -p $R/statusbar/fonts $R/statusbar/xdg/data $R/statusbar/xdg/state $R/statusbar/xdg/cache'"

# геометрия (cutout/углы) — только при живом Android; иначе QML возьмёт дефолты
sh "$HERE/query-display.sh" || echo "  (dumpsys недоступен — display.json не обновлён)"

adb push "$HERE/shell.qml" "$HERE/statusbar.sh" "$R/statusbar/" >/dev/null
adb shell "su -c 'cp /system/fonts/Roboto-Regular.ttf $R/statusbar/fonts/ 2>/dev/null; cp /system/fonts/Roboto-Medium.ttf $R/statusbar/fonts/ 2>/dev/null; chmod -R a+rX $R/statusbar; chmod 755 $R/statusbar/statusbar.sh'"
echo "deployed to $R/statusbar"
