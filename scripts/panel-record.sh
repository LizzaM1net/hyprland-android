#!/bin/bash
# Съёмка того, что реально показывает панель (запись идёт в бэкенде: AQ_PANEL_RECORD).
# Требует Hyprland, запущенного с AQ_PANEL_RECORD=<префикс> — так делает scripts/powermenu-test.sh.
#
#   sh scripts/panel-record.sh               # открыть power-меню, снять его кадры, отчёт + PNG
#   sh scripts/panel-record.sh --no-start    # не запускать меню, только снять (например, при тапах)
#   sh scripts/panel-record.sh --wait 6      # ждать запись дольше (сек)
#
# Запись закрывается по числу кадров (AQ_PANEL_RECORD_FRAMES) или по таймауту от первого кадра
# (AQ_PANEL_RECORD_TIMEOUT_MS). Клиентские крючки старого hypr-menu (HYPR_MENU_ARM/SIGUSR1)
# не существуют — запись взводится вручную (touch $REC.arm) перед запуском меню.
# Отчёт печатает scripts/panel-record.py.
set -u
HERE="$(cd "$(dirname "$0")/.." && pwd)"
R=/data/local/tmp/hypr
REC="$R/rec"
OUT="$HERE/logs/device"
START=1; WAIT=10
while [ $# -gt 0 ]; do
  case "$1" in
    --no-start) START=0 ;;
    --wait) WAIT="${2:-10}"; shift ;;
  esac
  shift
done
mkdir -p "$OUT"

adb shell "su -c 'rm -f $REC.stripes $REC.[0-9]*.raw $REC.arm'" 2>/dev/null
if [ "$START" = 1 ]; then
  # powermenu.sh — toggle: закрывает живой экземпляр через IPC quickshell
  adb shell "su -c 'sh $R/powermenu/powermenu.sh'" >/dev/null 2>&1 || true
  sleep 0.5
fi
# взводим запись и открываем меню (quickshell не знает про запись — армим снаружи)
adb shell "su -c 'touch $REC.arm'"
if [ "$START" = 1 ]; then
  adb shell "su -c 'rm -f $R/powermenu/powermenu.log; sh $R/powermenu/powermenu.sh'"
fi
for i in $(seq 1 $((WAIT * 4))); do
  if adb shell "su -c 'ls $REC.stripes 2>/dev/null'" 2>/dev/null | grep -q stripes; then break; fi
  sleep 0.5
done
adb shell "su -c 'cat $REC.stripes'" > "$OUT/panel.stripes" 2>/dev/null
adb shell "su -c 'cat $R/powermenu/powermenu.log'" > "$OUT/panel-menu.log" 2>/dev/null
[ -s "$OUT/panel.stripes" ] || { echo "!!! запись не получена: Hyprland запущен без AQ_PANEL_RECORD? (scripts/powermenu-test.sh --no-deploy)"; exit 1; }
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
echo "--- powermenu.log ---"
tail -n 14 "$OUT/panel-menu.log"
