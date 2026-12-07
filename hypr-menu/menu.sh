#!/system/bin/sh
# Запуск hypr-menu под живым Hyprland'ом.
# GPU-путь: wayland-egl QPA → ws-egl (libEGLws.so) → вендор EGL → dmabuf → композитор.
R=/data/local/tmp/hypr

export XDG_RUNTIME_DIR="$R/run"
export WAYLAND_DISPLAY=wayland-1
export LD_LIBRARY_PATH="$R/lib/wsegl:$R/lib"
export HYBRIS_EGLPLATFORM_DIR="$R/lib/wsegl"
export HYPR_WS_LOG="${HYPR_WS_LOG:-0}"
export QT_PLUGIN_PATH="$R/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$R/plugins/platforms"
export QT_QPA_FONTDIR="$R/menu/fonts"
export QML_IMPORT_PATH="$R/qml"
export QML2_IMPORT_PATH="$R/qml"
export QT_FORCE_STDERR_LOGGING=1

pkill -x hypr-menu >/dev/null 2>&1
sleep 0.3

setsid "$R/menu/hypr-menu" </dev/null >>"$R/menu/hypr-menu.log" 2>&1 &
