#!/bin/bash
# Съёмка того, что реально показывает панель (запись идёт в бэкенде: AQ_PANEL_RECORD).
# Требует Hyprland, запущенного с AQ_PANEL_RECORD=<префикс> — так делает scripts/menu-test.sh.
#
#   sh scripts/panel-record.sh               # запустить GPU-меню, снять с первого его кадра, отчёт + PNG
#   sh scripts/panel-record.sh --sw          # то же для software-меню (arm вручную, с задержкой)
#   sh scripts/panel-record.sh --no-start    # не запускать меню, только снять (например, при тапах)
#   sh scripts/panel-record.sh --no-start --poke   # снять уже открытое статичное окно (SIGUSR1 → кадр)
#   sh scripts/panel-record.sh --wait 6      # ждать запись дольше (сек)
#
# Запись закрывается по числу кадров (AQ_PANEL_RECORD_FRAMES) или по таймауту от первого кадра
# (AQ_PANEL_RECORD_TIMEOUT_MS). Отчёт печатает scripts/panel-record.py.
set -u
HERE="$(cd "$(dirname "$0")/.." && pwd)"
R=/data/local/tmp/hypr
REC="$R/rec"
OUT="$HERE/logs/device"
SW=0; START=1; WAIT=10; POKE=0
while [ $# -gt 0 ]; do
  case "$1" in
    --sw) SW=1 ;;
    --no-start) START=0 ;;
    --poke) POKE=1 ;;   # SIGUSR1 клиенту: принудительный кадр (снять уже статичное окно)
    --wait) WAIT="${2:-10}"; shift ;;
  esac
  shift
done
mkdir -p "$OUT"

adb shell "su -c 'rm -f $REC.stripes $REC.[0-9]*.raw $REC.arm'" 2>/dev/null
if [ "$START" = 1 ]; then
  adb shell "su -c 'pkill -x hypr-menu; pkill -x hypr-menu-sw'" 2>/dev/null
  # menu.sh не запускает второй экземпляр (pgrep): даём старому процессу умереть
  for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do
    if ! adb shell "su -c 'pgrep -x hypr-menu >/dev/null || pgrep -x hypr-menu-sw >/dev/null && echo alive'" 2>/dev/null | grep -q alive; then break; fi
    sleep 0.2
  done
fi
if [ "$START" = 1 ]; then
  if [ "$SW" = 1 ]; then
    adb shell "su -c 'HYPR_MENU_SOFTWARE=1 sh $R/menu/menu.sh'"
    sleep 0.6
    adb shell "su -c 'touch $REC.arm'"
  else
    # GPU-клиент сам взводит запись перед своим первым кадром (HYPR_MENU_ARM)
    adb shell "su -c 'rm -f $R/menu/hypr-menu.log; HYPR_MENU_ARM=$REC.arm HYPR_MENU_DEBUG=1 sh $R/menu/menu.sh'"
  fi
else
  adb shell "su -c 'touch $REC.arm'"
fi
if [ "$POKE" = 1 ]; then
  sleep 0.4
  adb shell "su -c 'pkill -l USR1 -x hypr-menu; pkill -l USR1 -x hypr-menu-sw'" 2>/dev/null
fi
for i in $(seq 1 $((WAIT * 4))); do
  if adb shell "su -c 'ls $REC.stripes 2>/dev/null'" 2>/dev/null | grep -q stripes; then break; fi
  sleep 0.5
done
adb shell "su -c 'cat $REC.stripes'" > "$OUT/panel.stripes" 2>/dev/null
adb shell "su -c 'cat $R/menu/hypr-menu.log'" > "$OUT/panel-menu.log" 2>/dev/null
[ -s "$OUT/panel.stripes" ] || { echo "!!! запись не получена: Hyprland запущен без AQ_PANEL_RECORD? (scripts/menu-test.sh --no-deploy)"; exit 1; }
python3 "$HERE/scripts/panel-record.py" "$OUT/panel.stripes" --png "$OUT/panel-last.png"
FULLS="$(adb shell "su -c 'ls $REC.[0-9]*.raw 2>/dev/null'" 2>/dev/null | tr -d '\r')"
NF=0
for f in $FULLS; do
  case "$f" in
    *.rec.*.raw) n="$(printf '%s' "$f" | awk -F'[./]' '{print $(NF-2)}')" ;;
    *) continue ;;
  esac
  adb shell "su -c 'cat $f'" > "$OUT/panel-full.$n.raw" 2>/dev/null && NF=$((NF + 1))
done
[ "$NF" -gt 0 ] && echo "полные кадры: $OUT/panel-full.<N>.raw ($NF шт.)"
echo "--- hypr-menu.log ---"
tail -n 14 "$OUT/panel-menu.log"
