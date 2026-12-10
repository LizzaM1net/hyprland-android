#!/system/bin/sh
# Private mount namespace only. Stops surfaceflinger, runs the glibc
# Hyprland from /data/local/tmp/rootfs through start-hyprland (watchdog:
# crash -> restart in safe mode; without it Hyprland warns about a direct
# launch), and brings Android back on exit.
# Hold volume-down for 5s to leave.
R=/data/local/tmp/rootfs
LOG=/data/local/tmp/hyprland-glibc.log

svc_state() { getprop "init.svc.$1"; }

stop_stack() {
	for s in zygote zygote_next vendor.hwcomposer-3 surfaceflinger; do
		setprop ctl.stop "$s"
		i=0
		while [ "$(svc_state "$s")" != "stopped" ] && [ "$i" -lt 100 ]; do
			sleep 0.05
			i=$((i + 1))
		done
	done
}

start_stack() {
	for s in vendor.hwcomposer-3 surfaceflinger zygote zygote_next; do
		try=0
		while [ "$(svc_state "$s")" != "running" ] && [ "$try" -lt 10 ]; do
			setprop ctl.start "$s"
			i=0
			while [ "$(svc_state "$s")" != "running" ] && [ "$i" -lt 40 ]; do
				sleep 0.05
				i=$((i + 1))
			done
			try=$((try + 1))
		done
	done
}

cleanup() {
	# watchdog first: SIGKILLing Hyprland without its «end» would make
	# start-hyprland raise it again
	pkill -TERM -x start-hyprland 2>/dev/null
	pkill -TERM -x Hyprland 2>/dev/null
	i=0
	while { pgrep -x start-hyprland >/dev/null || pgrep -x Hyprland >/dev/null; } && [ "$i" -lt 30 ]; do
		sleep 0.1
		i=$((i + 1))
	done
	pkill -KILL -x start-hyprland 2>/dev/null
	pkill -KILL -x Hyprland 2>/dev/null
	pkill -x keywatch 2>/dev/null
	pkill -x systemd-udevd 2>/dev/null
	start_stack
}
trap cleanup EXIT

mkdir -p "$R/dev" "$R/proc" "$R/sys" "$R/system" "$R/vendor" "$R/apex" "$R/odm" "$R/tmp" "$R/run" "$R/root/.config/hypr"
chmod 1777 "$R/tmp"
chmod 700 "$R/run"
ln -sfn usr/lib "$R/lib"
mount --rbind /dev "$R/dev"
mount --rbind /proc "$R/proc"
mount --rbind /sys "$R/sys"
mount --rbind /system "$R/system"
mount --rbind /vendor "$R/vendor"
mount --rbind /apex "$R/apex"
if [ -d /odm ]; then
	mount --rbind /odm "$R/odm"
fi

# glibc-сессия: свой конфиг (пути rootfs), не bionic-домашний.
# hyprpaper: конфиг с chroot-путём + обои (файл берём из bionic-share, он там один).
cp "$R/usr/share/hypr/hyprland-phone.lua" "$R/root/.config/hypr/hyprland.lua"
cat >"$R/root/.config/hypr/hyprpaper.conf" <<'EOF2'
splash = 0
ipc = 1

wallpaper {
    monitor = *
    path = /root/.config/hypr/wallpaper.jpg
    fit_mode = cover
}
EOF2
[ -f "$R/root/.config/hypr/wallpaper.jpg" ] ||
	cp /data/local/tmp/glibc-bin/wallpaper.jpg "$R/root/.config/hypr/wallpaper.jpg"

# Окружение сессии — одно на всех: /etc/profile.d/hypr-session.sh внутри chroot.
# Его же подхватывают login-шеллы (chroot ... /bin/bash -l).

# Мёртвые каталоги инстансов (сокет на месте, процесс нет): hyprctl без -i
# ходит в первый попавшийся и ломается. Живой каталог (первая строка лока —
# pid, comm = Hyprland) не трогаем. Внутри nsprivate /proc смонтирован.
for d in "$R/run/hypr"/*/; do
  [ -d "$d" ] || continue
  lpid=$(head -1 "${d}hyprland.lock" 2>/dev/null | tr -cd '0-9')
  if [ -n "$lpid" ] && [ "$(cat "/proc/$lpid/comm" 2>/dev/null)" = "Hyprland" ]; then
    continue
  fi
  rm -rf "$d"
done

# Мёртвые инстансы quickshell: копятся через сессии и сводят discovery
# `qs list`/`ipc call` с ума. Сессия стартует, когда прежний композитор
# уже мёртв, так что можно снести весь runtime-каталог.
rm -rf "$R/run/quickshell"

# Мёртвые инстансы quickshell (сокет на месте, процесс нет): копятся через

if [ -x /data/local/tmp/glibc-bin/keywatch ]; then
	# terminate the watchdog, not Hyprland: its SIGTERM handler stops Hyprland cleanly
	/data/local/tmp/glibc-bin/keywatch /dev/input/event0 start-hyprland 5000 >>"$LOG" 2>&1 &
fi

input keyevent KEYCODE_WAKEUP
stop_stack
echo "=== $(date) starting glibc Hyprland ===" >>"$LOG"
# udevd: настоящий udev-база — стоковый libinput принимает устройства только
# инициализированными им (ID_INPUT_* / initialized). udevadm trigger/settle
# в chroot отказываются работать ("Running in chroot"), поэтому uevent'ы
# переигрываем записью прямо в sysfs, а готовность ждём по файлам базы.
chroot "$R" /bin/sh -c '/usr/lib/systemd/systemd-udevd --daemon; sleep 1
for f in /sys/class/input/*/uevent; do echo add > "$f" 2>/dev/null; done
for dev in /sys/class/input/event*; do
  mm=$(cat "$dev/dev" 2>/dev/null) || continue
  set -- $mm
  i=0
  while [ ! -e "/run/udev/data/c$1:$2" ] && [ "$i" -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
done'
# окружение сессии берём изнутри chroot — не дублируем его на Android-стороне
chroot "$R" /bin/sh -c '. /etc/profile.d/hypr-session.sh; exec /usr/bin/start-hyprland --no-nixgl --path /usr/bin/Hyprland -- --i-am-really-stupid' >>"$LOG" 2>&1
echo "=== $(date) start-hyprland exited $? ===" >>"$LOG"
