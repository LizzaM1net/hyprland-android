#!/bin/sh
# Деплой оболочки: shell.qml + компоненты + обёртка + шрифты + display.json.
# Quickshell (бинарь + qml/Quickshell) едет со стеком — scripts/deploy.sh.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
R=/data/local/tmp/hypr

adb shell "su -c 'test -x $R/bin/quickshell'" 2>/dev/null \
  || { echo "нет $R/bin/quickshell на устройстве — сначала sh scripts/deploy.sh"; exit 1; }

adb shell "su -c 'mkdir -p $R/shell/fonts $R/shell/xdg/data $R/shell/xdg/state $R/shell/xdg/cache'"

# геометрия (cutout/углы) — только при живом Android; иначе QML возьмёт дефолты
sh "$HERE/query-display.sh" || echo "  (dumpsys недоступен — display.json не обновлён)"

adb push "$HERE/shell.qml" "$HERE/StatusBar.qml" "$HERE/PowerMenu.qml" "$HERE/Screenshot.qml" "$HERE/shell.sh" "$HERE/display.json" "$R/shell/" >/dev/null
adb shell "su -c 'cp /system/fonts/Roboto-Regular.ttf $R/shell/fonts/ 2>/dev/null; cp /system/fonts/Roboto-Medium.ttf $R/shell/fonts/ 2>/dev/null; cp /system/fonts/NotoColorEmoji.ttf $R/shell/fonts/ 2>/dev/null; chmod -R a+rX $R/shell; chmod 755 $R/shell/shell.sh; rm -rf $R/powermenu $R/statusbar'"
echo "deployed to $R/shell"
