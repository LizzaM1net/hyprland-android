#!/bin/bash
# Полный прогон теста GPU-меню: деплой композитора и hypr-menu → перезапуск Hyprland → запуск
# menu.sh → разбор логов (dmabuf-биндинг композитора, мап окна, ошибки клиента).
#   sh scripts/menu-test.sh                # полный прогон
#   sh scripts/menu-test.sh --sw           # резервный software-путь (HYPR_MENU_SOFTWARE=1)
#   sh scripts/menu-test.sh --no-deploy    # только перезапуск+меню (деплой уже сделан)
#   sh scripts/menu-test.sh --timeout 60   # аварийный выход Hyprland через N с
# Выход из Hyprland на устройстве: volume-down 5 с (keywatch) или pkill -TERM -x Hyprland.
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
R=/data/local/tmp/hypr
LOGS="$HERE/logs/device"
mkdir -p "$LOGS"
SW=0; DEPLOY=1; TIMEOUT=""
while [ $# -gt 0 ]; do
  case "$1" in
    --sw) SW=1 ;;
    --no-deploy) DEPLOY=0 ;;
    --timeout) TIMEOUT="$2"; shift ;;
  esac
  shift
done

adb get-state >/dev/null 2>&1 || { echo "!!! устройство не подключено (adb devices)"; exit 1; }

say() { printf '\n==> %s\n' "$*"; }

if [ "$DEPLOY" = 1 ]; then
  say "deploy: композитор (внимание: стирает $R/menu и $R/qt — меню деплоится следом)"
  sh "$HERE/scripts/deploy.sh" | tail -2
  say "deploy: hypr-menu"
  sh "$HERE/hypr-menu/deploy.sh" | tail -1
fi

say "restart: Hyprland (старый инстанс → Android → снова захват; включена запись кадров панели — scripts/panel-record.sh)"
adb shell "su -c 'pkill -TERM -x Hyprland'" 2>/dev/null || true
sleep 4
TIMEOUT_ENV=""
[ -n "$TIMEOUT" ] && TIMEOUT_ENV="HYPR_TIMEOUT=$TIMEOUT "
adb shell "su -c '${TIMEOUT_ENV}AQ_PANEL_RECORD=$R/rec AQ_PANEL_RECORD_FRAMES=64 AQ_PANEL_RECORD_FULL=8 setsid sh $R/hyprland.sh </dev/null >/dev/null 2>&1 &'"
sleep 14
adb shell "su -c 'pgrep -x Hyprland || echo NO-HYPR'" 2>/dev/null | tail -1
adb shell "su -c 'tail -c 300000 $R/hyprland.log'" > "$LOGS/menu-test-hyprland.log" 2>/dev/null

say "композитор: dmabuf"
grep -a -i "dmabuf\|DMA-BUF\|GPU Supports Format\|half float" "$LOGS/menu-test-hyprland.log" | head -12 || echo "  (строк не найдено)"

say "меню: запуск"
adb shell "su -c 'rm -f $R/menu/hypr-menu.log'"
if [ "$SW" = 1 ]; then
  adb shell "su -c 'HYPR_MENU_SOFTWARE=1 sh $R/menu/menu.sh'"
else
  adb shell "su -c 'sh $R/menu/menu.sh'"
fi
sleep 8
adb shell "su -c 'cat $R/menu/hypr-menu.log'" > "$LOGS/menu-test-client.log" 2>/dev/null
echo "--- hypr-menu.log ---"
cat "$LOGS/menu-test-client.log" || echo "  (пусто)"

say "композитор: окно меню и dmabuf-буферы"
adb shell "su -c 'tail -c 300000 $R/hyprland.log'" > "$LOGS/menu-test-hyprland.log" 2>/dev/null
grep -a -i "hypr-menu\|Creating a dmabuf\|dmabuf" "$LOGS/menu-test-hyprland.log" | tail -20 || echo "  (строк не найдено)"

say "готово. логи: $LOGS/menu-test-{hyprland,client}.log"
echo "выход из Hyprland: adb shell \"su -c 'pkill -TERM -x Hyprland'\""
