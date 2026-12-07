#!/bin/bash
# Запись каждого кадра панели во время hypr-vsync (то, что уходит в PAGE_FLIP).
#
#   sh scripts/vsync-record.sh              # рестарт Hyprland с записью, 180 кадров, PNG + отчёт
#   sh scripts/vsync-record.sh --no-restart # композитор уже с AQ_PANEL_RECORD — только arm+меню
#   sh scripts/vsync-record.sh --frames 120 --step 8 --wait 4
#
# Кадры: logs/device/vsync-frames/fXXX.png
# Подозрительные (ступенька на диагонали / пропуск vsync): suspects.txt
set -u
HERE="$(cd "$(dirname "$0")/.." && pwd)"
R=/data/local/tmp/hypr
REC="$R/rec"
OUT="$HERE/logs/device"
FRAMES=180
STEP=8
WAIT=6
RESTART=1
while [ $# -gt 0 ]; do
  case "$1" in
    --no-restart) RESTART=0 ;;
    --frames) FRAMES="${2:-180}"; shift ;;
    --step) STEP="${2:-8}"; shift ;;
    --wait) WAIT="${2:-6}"; shift ;;
  esac
  shift
done
mkdir -p "$OUT/vsync-frames"
ADB="${ADB:-adb}"

$ADB get-state >/dev/null 2>&1 || { echo "!!! устройство не подключено"; exit 1; }

if [ "$RESTART" = 1 ]; then
  echo "==> рестарт Hyprland с AQ_PANEL_RECORD ($FRAMES кадров, шаг строк $STEP)"
  $ADB shell "su -c 'pkill -TERM -x Hyprland; pkill -x hypr-vsync; pkill -x quickshell'" 2>/dev/null || true
  sleep 5
  $ADB shell "su -c 'rm -f $REC.stripes $REC.arm $REC.[0-9]*.raw'"
  $ADB shell "su -c 'env AQ_PANEL_RECORD=$REC AQ_PANEL_RECORD_FRAMES=$FRAMES AQ_PANEL_RECORD_STEP=$STEP AQ_PANEL_RECORD_TIMEOUT_MS=4000 AQ_PANEL_RECORD_FULL=-1 setsid sh $R/hyprland.sh </dev/null >/dev/null 2>&1 &'"
  sleep 12
  $ADB shell "su -c 'pgrep -x Hyprland || echo NO-HYPR'" | grep -qv NO-HYPR || { echo "!!! Hyprland не стартовал"; exit 1; }
fi

echo "==> hypr-vsync"
$ADB shell "su -c 'rm -f $R/vsync/hypr-vsync.log; sh $R/vsync/vsync.sh'"
sleep 2
echo "==> arm записи"
$ADB shell "su -c 'rm -f $REC.stripes; touch $REC.arm'"
for i in $(seq 1 $((WAIT * 5))); do
  if $ADB shell "su -c 'ls $REC.stripes 2>/dev/null'" 2>/dev/null | grep -q stripes; then break; fi
  sleep 0.2
done
$ADB shell "su -c 'cat $REC.stripes'" > "$OUT/vsync.stripes" 2>/dev/null
[ -s "$OUT/vsync.stripes" ] || { echo "!!! нет $REC.stripes — Hyprland без AQ_PANEL_RECORD?"; exit 1; }
echo "==> разбор $(du -h "$OUT/vsync.stripes" | cut -f1)"
rm -f "$OUT/vsync-frames"/f*.png "$OUT/vsync-frames/suspects.txt"
python3 "$HERE/scripts/panel-record.py" "$OUT/vsync.stripes" --png-all "$OUT/vsync-frames" --tears --scale 2
echo "кадры: $OUT/vsync-frames/fXXX.png"
echo "спросить про кадр: открой PNG или пришли номер fNNN"
