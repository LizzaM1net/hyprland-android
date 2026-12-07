#!/system/bin/sh
# powermenu — запуск QML-конфига quickshell ($R/powermenu/shell.qml) под живым Hyprland'ом.
# GPU-путь: wayland-egl QPA → ws-egl (libEGLws.so) → вендор EGL → dmabuf → композитор.
# Логика — toggle: живой экземпляр закрывается, иначе открывается.
R=/data/local/tmp/hypr
QS="$R/powermenu"

export XDG_RUNTIME_DIR="$R/run"
# QStandardPaths quickshell (instance-info/логи/кэш) — под руку, чтобы не зависеть от HOME
export HOME="$QS/xdg"
export XDG_DATA_HOME="$QS/xdg/data"
export XDG_STATE_HOME="$QS/xdg/state"
export XDG_CACHE_HOME="$QS/xdg/cache"
mkdir -p "$XDG_DATA_HOME" "$XDG_STATE_HOME" "$XDG_CACHE_HOME"

export WAYLAND_DISPLAY=wayland-1
export LD_LIBRARY_PATH="$R/lib/wsegl:$R/lib"
export HYBRIS_EGLPLATFORM_DIR="$R/lib/wsegl"
export HYPR_WS_LOG="${HYPR_WS_LOG:-0}"
# Hyprland IPC (Hyprland.dispatch из shell.qml): signature берём из run-dir —
# каталог с живым hyprland.lock (в run/hypr/ лежат и старые, мёртвые подписи).
# Из adb/su окружение Hyprland не наследуется, поэтому только так.
for d in "$R/run/hypr"/*/; do
  [ -f "${d}hyprland.lock" ] && export HYPRLAND_INSTANCE_SIGNATURE="$(basename "$d")" && break
done
export QT_PLUGIN_PATH="$R/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$R/plugins/platforms"
export QT_QPA_FONTDIR="$QS/fonts"
export QML_IMPORT_PATH="$R/qml"
export QML2_IMPORT_PATH="$R/qml"
export QT_FORCE_STDERR_LOGGING=1

# живой экземпляр этого конфига? → закрыть (toggle)
# NB: `list` без -j на пустой список печатает "No running instances for …" в stdout,
# поэтому непустой вывод — не признак живого инстанса. Смотрим JSON-список: "id" есть
# только у реальных инстансов (grep -q '"id"').
if "$R/bin/quickshell" -p "$QS" list -j 2>/dev/null | grep -q '"id"'; then
  "$R/bin/quickshell" -p "$QS" kill
  exit 0
fi

setsid "$R/bin/quickshell" -p "$QS" </dev/null >>"$QS/powermenu.log" 2>&1 &
