#!/bin/bash
# Полный прогон теста power-меню (powermenu на quickshell): деплой композитора и powermenu →
# перезапуск Hyprland → запуск powermenu.sh → разбор логов (dmabuf-биндинг композитора,
# мап layer-поверхности, ошибки клиента).
#   sh scripts/powermenu-test.sh                # полный прогон
#   (GPU-путь: стоковый wayland-egl QPA через ws-egl шим)
#   sh scripts/powermenu-test.sh --no-deploy    # только перезапуск+меню (деплой уже сделан)
#   sh scripts/powermenu-test.sh --timeout 60   # аварийный выход Hyprland через N с
# Выход из Hyprland на устройстве: volume-down 5 с (keywatch) или pkill -TERM -x Hyprland.
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
R=/data/local/tmp/hypr
LOGS="$HERE/logs/device"
mkdir -p "$LOGS"
DEPLOY=1; TIMEOUT=""
while [ $# -gt 0 ]; do
  case "$1" in
    --no-deploy) DEPLOY=0 ;;
    --timeout) TIMEOUT="$2"; shift ;;
  esac
  shift
done

adb get-state >/dev/null 2>&1 || { echo "!!! устройство не подключено (adb devices)"; exit 1; }

say() { printf '\n==> %s\n' "$*"; }

if [ "$DEPLOY" = 1 ]; then
  say "deploy: композитор (внимание: стирает $R/powermenu и $R/qt — меню деплоится следом)"
  sh "$HERE/scripts/deploy.sh" | tail -2
  say "deploy: powermenu"
  sh "$HERE/powermenu/deploy.sh" | tail -1
fi

say "restart: Hyprland (старый инстанс → Android → снова захват; включена запись кадров панели — scripts/panel-record.sh)"
adb shell "su -c 'pkill -TERM -x Hyprland'" 2>/dev/null || true
sleep 4
TIMEOUT_ENV=""
[ -n "$TIMEOUT" ] && TIMEOUT_ENV="HYPR_TIMEOUT=$TIMEOUT "
adb shell "su -c '${TIMEOUT_ENV}AQ_PANEL_RECORD=$R/rec AQ_PANEL_RECORD_FRAMES=64 AQ_PANEL_RECORD_FULL=8 setsid sh $R/hyprland.sh </dev/null >/dev/null 2>&1 &'"
sleep 14
adb shell "su -c 'pgrep -x Hyprland || echo NO-HYPR'" 2>/dev/null | tail -1
adb shell "su -c 'tail -c 300000 $R/hyprland.log'" > "$LOGS/powermenu-test-hyprland.log" 2>/dev/null

say "композитор: dmabuf"
grep -a -i "dmabuf\|DMA-BUF\|GPU Supports Format\|half float" "$LOGS/powermenu-test-hyprland.log" | head -12 || echo "  (строк не найдено)"

say "меню: запуск"
adb shell "su -c 'rm -f $R/powermenu/powermenu.log'"
adb shell "su -c 'sh $R/powermenu/powermenu.sh'"
sleep 8
adb shell "su -c 'cat $R/powermenu/powermenu.log'" > "$LOGS/powermenu-test-client.log" 2>/dev/null
echo "--- powermenu.log ---"
cat "$LOGS/powermenu-test-client.log" || echo "  (пусто)"

say "композитор: слой меню и dmabuf-буферы"
adb shell "su -c 'tail -c 300000 $R/hyprland.log'" > "$LOGS/powermenu-test-hyprland.log" 2>/dev/null
grep -a -i "quickshell\|powermenu\|Creating a dmabuf\|dmabuf" "$LOGS/powermenu-test-hyprland.log" | tail -20 || echo "  (строк не найдено)"

say "готово. логи: $LOGS/powermenu-test-{hyprland,client}.log"
echo "выход из Hyprland: adb shell \"su -c 'pkill -TERM -x Hyprland'\""
