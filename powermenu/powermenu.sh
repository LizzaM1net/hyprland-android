#!/system/bin/sh
# powermenu — запуск QML-конфига quickshell ($R/powermenu/shell.qml). Логика toggle:
# живой инстанс закрывается через IPC, иначе открывается.
R=/data/local/tmp/hypr
QS="$R/powermenu"

export XDG_RUNTIME_DIR="$R/run"
export HOME="$QS/xdg"
export XDG_DATA_HOME="$QS/xdg/data"
export XDG_STATE_HOME="$QS/xdg/state"
export XDG_CACHE_HOME="$QS/xdg/cache"
mkdir -p "$XDG_DATA_HOME" "$XDG_STATE_HOME" "$XDG_CACHE_HOME"

export WAYLAND_DISPLAY=wayland-1
export LD_LIBRARY_PATH="$R/lib/wsegl:$R/lib"
export HYBRIS_EGLPLATFORM_DIR="$R/lib/wsegl"
export HYPR_WS_LOG="${HYPR_WS_LOG:-0}"
# Hyprland IPC (dispatch из shell.qml); из su окружение Hyprland не наследуется.
# После рестарта старые $R/run/hypr/<sig> остаются, и первый по glob hyprland.lock —
# мёртвый сокет: quickshell получает ConnectionRefused, кнопки меню ничего не делают.
sig=
pid=$(pgrep -x Hyprland 2>/dev/null | head -n 1)
if [ -n "$pid" ]; then
  sig=$(readlink /proc/$pid/fd/* 2>/dev/null | sed -n 's|.*/hypr/\([^/]*\)/hyprland\.log$|\1|p' | head -n 1)
fi
if [ -z "$sig" ]; then
  for d in "$R/run/hypr"/*/; do
    [ -f "${d}hyprland.lock" ] || continue
    lpid=$(sed -n '1p' "${d}hyprland.lock" | tr -cd '0-9')
    [ -n "$lpid" ] || continue
    [ "$(cat /proc/$lpid/comm 2>/dev/null)" = "Hyprland" ] || continue
    sig=$(basename "$d")
    break
  done
fi
[ -n "$sig" ] && export HYPRLAND_INSTANCE_SIGNATURE="$sig"
export QT_PLUGIN_PATH="$R/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$R/plugins/platforms"
export QT_QPA_FONTDIR="$QS/fonts"
export QML_IMPORT_PATH="$R/qml"
export QML2_IMPORT_PATH="$R/qml"
export QT_FORCE_STDERR_LOGGING=1

# живой инстанс — только по "id" в JSON: list без -j печатает «No running instances» в stdout
if "$R/bin/quickshell" -p "$QS" list -j 2>/dev/null | grep -q '"id"'; then
  "$R/bin/quickshell" -p "$QS" kill
  exit 0
fi

setsid "$R/bin/quickshell" -p "$QS" </dev/null >>"$QS/powermenu.log" 2>&1 &
