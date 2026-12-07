#!/system/bin/sh
# Запуск hypr-vsync под живым Hyprland:
#   adb shell "su -c 'sh /data/local/tmp/hypr/vsync/vsync.sh'"
R=/data/local/tmp/hypr

export XDG_RUNTIME_DIR="$R/run"
export WAYLAND_DISPLAY=wayland-1
export LD_LIBRARY_PATH="$R/lib/wsegl:$R/lib"
export HYBRIS_EGLPLATFORM_DIR="$R/lib/wsegl"
export HYPR_WS_LOG="${HYPR_WS_LOG:-0}"
export QT_PLUGIN_PATH="$R/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$R/plugins/platforms"
export QT_QPA_FONTDIR="$R/powermenu/fonts"
export QML_IMPORT_PATH="$R/qml"
export QML2_IMPORT_PATH="$R/qml"
export QT_FORCE_STDERR_LOGGING=1

pkill -x hypr-vsync >/dev/null 2>&1
sleep 0.3

setsid "$R/vsync/hypr-vsync" </dev/null >>"$R/vsync/hypr-vsync.log" 2>&1 &
