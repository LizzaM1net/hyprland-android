#!/system/bin/sh
# Лаунчер Hyprland на Android: остановить графический стек Android (surfaceflinger/hwc3/zygote), запустить
# Hyprland через start-hyprland (watchdog) на дисплее (он берёт DRM master), при выходе вернуть Android.
# Запуск откреплённо, чтобы обрыв adb-сессии не убил процесс:
#   adb shell "su -c 'setsid sh /data/local/tmp/hypr/hyprland.sh </dev/null >/dev/null 2>&1 &'"
# Выход:  pkill -TERM -x start-hyprland (или Hyprland); удержание «громкость-вниз» 5 с (keywatch);
#         HYPR_TIMEOUT=<сек> — аварийный выход по таймеру (для первых запусков).
# Пока Hyprland работает, Android нет: без уведомлений, экран не гаснет.
# Лог: /data/local/tmp/hypr/hyprland.log. Конфиг: /data/local/tmp/hypr/home/.config/hypr/hyprland.lua
#
# Переменные:
#   HYPR_TIMEOUT=30              завершить через 30 с
#   тач идёт нативно: libinput → ITouch → Hyprland → wl_touch (Qt обрабатывает сам)
#   AQUAMARINE_DRM_CARD=/dev/dri/card0
#   HYPRLAND_ARGS="..."          доп. аргументы Hyprland
R=/data/local/tmp/hypr
LOG="$R/hyprland.log"
PIDFILE="$R/hyprland.pid"

export LD_LIBRARY_PATH="$R/lib"
export PATH="$R/bin:$PATH"
export HOME="$R/home"
export XDG_CONFIG_HOME="$HOME/.config"
export XDG_CACHE_HOME="$HOME/.cache"
export XDG_RUNTIME_DIR="$R/run"
export XKB_CONFIG_ROOT="${XKB_CONFIG_ROOT:-$R/share/xkeyboard-config-2}"
mkdir -p "$XDG_CONFIG_HOME/hypr" "$XDG_CACHE_HOME" "$XDG_RUNTIME_DIR" 2>/dev/null
chmod 700 "$XDG_RUNTIME_DIR" 2>/dev/null
# конфиг по умолчанию — телефонный (уже лежащий home lua не трогаем)
[ -f "$XDG_CONFIG_HOME/hypr/hyprland.lua" ] || [ -f "$XDG_CONFIG_HOME/hypr/hyprland.conf" ] || cp "$R/share/hypr/hyprland-phone.lua" "$XDG_CONFIG_HOME/hypr/hyprland.lua" 2>/dev/null
# обои: hyprpaper.conf + картинка (сначала текущие обои Android, иначе комплектные)
[ -f "$XDG_CONFIG_HOME/hypr/hyprpaper.conf" ] || cp "$R/share/hypr/hyprpaper.conf" "$XDG_CONFIG_HOME/hypr/hyprpaper.conf" 2>/dev/null
if [ ! -f "$XDG_CONFIG_HOME/hypr/wallpaper.jpg" ]; then
    if [ -f /data/system/users/0/wallpaper_orig ]; then
        cp /data/system/users/0/wallpaper_orig "$XDG_CONFIG_HOME/hypr/wallpaper.jpg"
    elif [ -f /data/system/users/0/wallpaper ]; then
        cp /data/system/users/0/wallpaper "$XDG_CONFIG_HOME/hypr/wallpaper.jpg"
    elif [ -f "$R/share/hypr/wallpaper.jpg" ]; then
        cp "$R/share/hypr/wallpaper.jpg" "$XDG_CONFIG_HOME/hypr/wallpaper.jpg"
    fi
fi

svc_state() { getprop "init.svc.$1"; }

stop_stack() {
    # zygote первым (system_server умрёт вместе с ним), SF последним (его onrestart перезапускает zygote)
    for s in zygote zygote_next vendor.hwcomposer-3 surfaceflinger; do
        setprop ctl.stop "$s"
        i=0
        while [ "$(svc_state $s)" != "stopped" ] && [ $i -lt 100 ]; do sleep 0.05; i=$((i+1)); done
    done
}

start_stack() {
    # hwc3 → SF → zygote: в этом порядке они поднимаются штатно; добиваемся «running» с повторами
    for s in vendor.hwcomposer-3 surfaceflinger zygote zygote_next; do
        try=0
        while [ "$(svc_state $s)" != "running" ] && [ $try -lt 10 ]; do
            setprop ctl.start "$s"
            i=0
            while [ "$(svc_state $s)" != "running" ] && [ $i -lt 40 ]; do sleep 0.05; i=$((i+1)); done
            try=$((try+1))
        done
    done
}

cleanup() {
    # сначала watchdog: иначе SIGKILL Hyprland без «end» заставит start-hyprland поднять его снова
    pkill -TERM -x start-hyprland 2>/dev/null
    pkill -TERM -x Hyprland 2>/dev/null
    i=0
    while { pgrep -x start-hyprland >/dev/null || pgrep -x Hyprland >/dev/null; } && [ $i -lt 30 ]; do sleep 0.1; i=$((i+1)); done
    pkill -KILL -x start-hyprland 2>/dev/null
    pkill -KILL -x Hyprland 2>/dev/null
    pkill -x keywatch 2>/dev/null
    pkill -x powerwatch 2>/dev/null
    pkill -x sleep_watchdog 2>/dev/null
    pkill -x hyprpaper 2>/dev/null
}

# HYPR_NO_TAKEOVER=1 — тестовый режим: графический стек Android не трогаем, кадры не показываются
if [ -n "$HYPR_NO_TAKEOVER" ]; then
    stop_stack() { :; }
    start_stack() { :; }
fi
# root на устройстве — Hyprland без этого флага отказывается стартовать
HYPRLAND_ARGS="--i-am-really-stupid $HYPRLAND_ARGS"
export HYPRLAND_ARGS
trap 'exit 0' TERM INT HUP
trap 'cleanup; start_stack; rm -f "$PIDFILE"; trap - EXIT' EXIT
echo $$ > "$PIDFILE"
# не даём LMK убить нас по памяти
printf '%s\n' -1000 > /proc/self/oom_score_adj 2>/dev/null
input keyevent KEYCODE_WAKEUP
stop_stack
cd "$R" || exit 1
# Мёртвые каталоги инстансов (сокет на месте, процесс нет). Клиент, взявший первый
# hyprland.lock, ходит в никуда — power-меню открывается, dispatch падает.
for d in "$XDG_RUNTIME_DIR/hypr"/*/; do
  [ -d "$d" ] || continue
  lpid=
  [ -f "${d}hyprland.lock" ] && lpid=$(sed -n '1p' "${d}hyprland.lock" | tr -cd '0-9')
  if [ -n "$lpid" ] && [ "$(cat /proc/$lpid/comm 2>/dev/null)" = "Hyprland" ]; then
    continue
  fi
  rm -rf "$d"
done
echo "=== $(date) starting Hyprland ===" >> "$LOG"
[ -x "$R/bin/keywatch" ] && "$R/bin/keywatch" /dev/input/event0 start-hyprland "${HYPR_EXIT_HOLD_MS:-5000}" >> "$LOG" 2>&1 &
[ -n "$HYPR_TIMEOUT" ] && ( sleep "$HYPR_TIMEOUT"; echo "=== $(date) HYPR_TIMEOUT=$HYPR_TIMEOUT: terminating ===" >> "$LOG"; pkill -TERM -x start-hyprland; pkill -TERM -x Hyprland ) &
# watchdog: краш композитора → restart в safe mode; чистый SIGTERM → выход
./bin/start-hyprland --no-nixgl --path ./bin/Hyprland -- $HYPRLAND_ARGS >> "$LOG" 2>&1
echo "=== $(date) start-hyprland exited rc=$? ===" >> "$LOG"
cleanup
start_stack
trap - EXIT
rm -f "$PIDFILE"
