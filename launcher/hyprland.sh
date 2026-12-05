#!/system/bin/sh
# Лаунчер Hyprland на Android: остановить графический стек Android (surfaceflinger/hwc3/zygote), запустить
# Hyprland напрямую на дисплее (он берёт DRM master), при выходе вернуть Android без перезагрузки.
# Запуск откреплённо, чтобы обрыв adb-сессии не убил процесс:
#   adb shell "su -c 'setsid sh /data/local/tmp/hypr/hyprland.sh </dev/null >/dev/null 2>&1 &'"
# Выход:  pkill -TERM -x Hyprland; удержание «громкость-вниз» 5 с (keywatch, работает и при зависшем GPU);
#         HYPR_TIMEOUT=<сек> — аварийный выход по таймеру (для первых запусков).
# Пока Hyprland работает, Android нет: без уведомлений, экран не гаснет.
# Лог: /data/local/tmp/hypr/hyprland.log. Конфиг: /data/local/tmp/hypr/home/.config/hypr/hyprland.lua
#
# Переменные:
#   HYPR_TIMEOUT=30              завершить через 30 с
#   AQUAMARINE_TOUCH_AS_POINTER=1 тач двигает курсор (для клиентов без поддержки touch)
#   AQUAMARINE_DRM_CARD=/dev/dri/card0
#   HYPRLAND_ARGS="..."          доп. аргументы Hyprland
R=/data/local/tmp/hypr
LOG="$R/hyprland.log"
PIDFILE="$R/hyprland.pid"

export LD_LIBRARY_PATH="$R/lib"
export HOME="$R/home"
export XDG_CONFIG_HOME="$HOME/.config"
export XDG_CACHE_HOME="$HOME/.cache"
export XDG_RUNTIME_DIR="$R/run"
export XKB_CONFIG_ROOT="${XKB_CONFIG_ROOT:-$R/share/xkeyboard-config-2}"
export AQUAMARINE_TOUCH_AS_POINTER="${AQUAMARINE_TOUCH_AS_POINTER:-1}"
mkdir -p "$XDG_CONFIG_HOME/hypr" "$XDG_CACHE_HOME" "$XDG_RUNTIME_DIR" 2>/dev/null
chmod 700 "$XDG_RUNTIME_DIR" 2>/dev/null
# конфиг по умолчанию — телефонный
[ -f "$XDG_CONFIG_HOME/hypr/hyprland.lua" ] || [ -f "$XDG_CONFIG_HOME/hypr/hyprland.conf" ] || cp "$R/share/hypr/hyprland-phone.lua" "$XDG_CONFIG_HOME/hypr/hyprland.lua" 2>/dev/null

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
    # аварийный выход не должен оставить мёртвый процесс держащим дисплей
    pkill -TERM -x Hyprland 2>/dev/null
    i=0
    while pgrep -x Hyprland >/dev/null && [ $i -lt 30 ]; do sleep 0.1; i=$((i+1)); done
    pkill -KILL -x Hyprland 2>/dev/null
    pkill -x keywatch 2>/dev/null
    pkill -x powerwatch 2>/dev/null
    pkill -x sleep_watchdog 2>/dev/null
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
echo "=== $(date) starting Hyprland ===" >> "$LOG"
[ -x "$R/bin/keywatch" ] && "$R/bin/keywatch" /dev/input/event0 Hyprland "${HYPR_EXIT_HOLD_MS:-5000}" >> "$LOG" 2>&1 &
# долгое удержание кнопки питания → меню сессии (hypr-menu)
[ -x "$R/bin/powerwatch" ] && "$R/bin/powerwatch" /dev/input/event0 "${POWER_MENU_HOLD_MS:-700}" &
[ -n "$HYPR_TIMEOUT" ] && ( sleep "$HYPR_TIMEOUT"; echo "=== $(date) HYPR_TIMEOUT=$HYPR_TIMEOUT: terminating ===" >> "$LOG"; pkill -TERM -x Hyprland ) &
# имя процесса для pkill watchdog-а — sleep; пометим, чтобы cleanup мог его убить
./bin/Hyprland $HYPRLAND_ARGS >> "$LOG" 2>&1
echo "=== $(date) Hyprland exited rc=$? ===" >> "$LOG"
cleanup
start_stack
trap - EXIT
rm -f "$PIDFILE"
