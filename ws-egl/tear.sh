#!/system/bin/sh
# Запуск tear-egl / tear-shm под живым Hyprland.
#   adb shell "su -c 'sh /data/local/tmp/hypr/tear/tear.sh egl'"
#   adb shell "su -c 'sh /data/local/tmp/hypr/tear/tear.sh shm'"
R=/data/local/tmp/hypr
MODE="${1:-egl}"

export XDG_RUNTIME_DIR="$R/run"
export WAYLAND_DISPLAY=wayland-1
export LD_LIBRARY_PATH="$R/lib/wsegl:$R/lib"
export HYBRIS_EGLPLATFORM_DIR="$R/lib/wsegl"
export HYPR_WS_LOG="${HYPR_WS_LOG:-0}"

pkill -x hypr-vsync >/dev/null 2>&1
pkill -x quickshell >/dev/null 2>&1
pkill -x tear-egl >/dev/null 2>&1
pkill -x tear-shm >/dev/null 2>&1
sleep 0.3

case "$MODE" in
  shm)
    setsid "$R/tear/tear-shm" </dev/null >>"$R/tear/tear.log" 2>&1 &
    ;;
  *)
    setsid "$R/tear/tear-egl" </dev/null >>"$R/tear/tear.log" 2>&1 &
    ;;
esac
