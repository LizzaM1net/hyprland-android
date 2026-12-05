#!/bin/sh
# Сборка (если нужно) и деплой tear-egl / tear-shm. Hyprland уже должен работать.
#   sh ws-egl/deploy-tear.sh          # egl
#   sh ws-egl/deploy-tear.sh shm
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(dirname "$HERE")"
BUILD="$REPO/build/ws-egl"
R=/data/local/tmp/hypr
MODE="${1:-egl}"

adb get-state >/dev/null 2>&1 || { echo "!!! устройство не подключено"; exit 1; }
[ -x "$BUILD/tear-egl" ] && [ -x "$BUILD/tear-shm" ] || {
  echo "==> build tear clients"
  sh "$HERE/build.sh"
}

echo "==> deploy tear-egl/tear-shm -> $R/tear/"
adb shell "su -c 'mkdir -p $R/tear $R/lib/wsegl'"
adb push "$BUILD/libEGLws.so" "$BUILD/eglplatform_wayland.so" "$R/lib/wsegl/" >/dev/null
adb push "$BUILD/tear-egl" "$BUILD/tear-shm" "$HERE/tear.sh" "$R/tear/" >/dev/null
adb push "$REPO/conf/hyprland-phone.lua" /tmp/hyprland-phone.lua >/dev/null
adb shell "su -c 'cp /tmp/hyprland-phone.lua $R/share/hypr/hyprland-phone.lua
  cp /tmp/hyprland-phone.lua $R/home/.config/hypr/hyprland.lua
  chmod 755 $R/tear/tear-egl $R/tear/tear-shm $R/tear/tear.sh
  rm -f $R/tear/tear.log
  sh $R/tear/tear.sh $MODE
  sleep 1
  pgrep -x tear-egl || pgrep -x tear-shm || echo NO-TEAR
  tail -n 20 $R/tear/tear.log'"
echo "running $MODE. tap the red bar to exit. log: $R/tear/tear.log"
