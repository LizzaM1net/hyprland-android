#!/bin/bash
# Геометрия экрана из живого Android (dumpsys display: cutout, rounded corners, статусбар-инсеты)
# → display.json на устройстве, statusbar/shell.qml читает его через FileView.
# Запускать при живом system_server (обычный Android); в Hyprland-сессии dumpsys недоступен —
# QML при отсутствии файла берёт дефолты. Пересчёт: координаты Android (displayWidth-пространство)
# ÷ physicalPixelDisplaySizeRatio → панель 1344×2992 → ÷ SCALE → логические пиксели сессии.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
R=/data/local/tmp/hypr
SCALE="${SCALE:-3.2}" # scale композитора Hyprland

dump="$(adb shell dumpsys display | tr -d '\r')"

ratio="$(sed -n 's/.*physicalPixelDisplaySizeRatio=\([0-9.]*\).*/\1/p' <<<"$dump" | head -1)"
top="$(sed -n 's/.*cutout DisplayCutout{insets=Rect(0, \([0-9]*\).*/\1/p' <<<"$dump" | head -1)"
x1="$(sed -n 's/.*boundingRect={Bounds=\[Rect[(]0, 0 - 0, 0[)], Rect[(]\([0-9]*\), 0 - \([0-9]*\), [0-9]*[)].*/\1/p' <<<"$dump" | head -1)"
x2="$(sed -n 's/.*boundingRect={Bounds=\[Rect[(]0, 0 - 0, 0[)], Rect[(]\([0-9]*\), 0 - \([0-9]*\), [0-9]*[)].*/\2/p' <<<"$dump" | head -1)"
radius="$(sed -n 's/.*TopLeft, radius=\([0-9]*\).*/\1/p' <<<"$dump" | head -1)"

[ -n "$ratio" ] && [ -n "$top" ] && [ -n "$x1" ] && [ -n "$x2" ] && [ -n "$radius" ] \
  || { echo "не распарсил dumpsys display — Android жив? (system_server)"; exit 1; }

awk -v r="$ratio" -v top="$top" -v x1="$x1" -v x2="$x2" -v rad="$radius" -v s="$SCALE" 'BEGIN{
  k = 1 / r / s;  # px в 1080-пространстве Android → логические px сессии
  printf "{\n  \"barHeight\": %d,\n  \"cornerRadius\": %d,\n  \"cutoutCenterX\": %d,\n  \"cutoutWidth\": %d\n}\n", \
    int(top*k + 0.5), int(rad*k + 0.5), int((x1+x2)/2*k + 0.5), int((x2-x1)*k + 0.5)
}' > "$HERE/display.json"

adb push "$HERE/display.json" "$R/statusbar/display.json" >/dev/null
echo "display.json: $(cat "$HERE/display.json" | tr '\n' ' ')"
