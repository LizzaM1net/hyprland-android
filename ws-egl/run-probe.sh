#!/bin/sh
# Прогон wsegl-probe на устройстве: деплой шима + запуск поверх живого Hyprland.
# Требует: Hyprland запущен (scripts/powermenu-test.sh), wayland-1 в $R/run.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
BUILD="$(dirname "$HERE")/build/ws-egl"
R=/data/local/tmp/hypr

adb get-state >/dev/null 2>&1 || { echo "!!! устройство не подключено"; exit 1; }

echo "==> deploy ws-egl -> $R/lib/wsegl/"
adb shell "su -c 'mkdir -p $R/lib/wsegl && rm -f $R/lib/wsegl/libEGL.so'"
adb push "$BUILD/libEGLws.so" "$BUILD/eglplatform_wayland.so" "$BUILD/wsegl-probe" "$R/lib/wsegl/" | tail -1

echo "==> run wsegl-probe"
adb shell "su -c 'LD_LIBRARY_PATH=$R/lib/wsegl:$R/lib \
    HYBRIS_EGLPLATFORM_DIR=$R/lib/wsegl \
    HYPR_WS_LOG=debug \
    XDG_RUNTIME_DIR=$R/run WAYLAND_DISPLAY=wayland-1 \
    timeout 25 $R/lib/wsegl/wsegl-probe 2>&1'" | tail -45
