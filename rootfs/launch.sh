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

P=/system/lib64:/vendor/lib64:/vendor/lib64/egl:/vendor/lib64/hw:/odm/lib64
P="$P:/apex/com.android.runtime/lib64/bionic:/apex/com.android.runtime/lib64"
for d in /apex/com.android.*/lib64 /apex/com.google.*/lib64; do
	case "$d" in
	*@*) ;;
	*) P="$P:$d" ;;
	esac
done

export HOME=/root
export XDG_CONFIG_HOME=/root/.config
export XDG_RUNTIME_DIR=/run
# Android-PATH не годится: exec-once зовёт hyprpaper и shell.sh из rootfs.
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
export LD_LIBRARY_PATH=/usr/lib
export HYBRIS_ANDROID_SDK_VERSION=29
export HYBRIS_LD_LIBRARY_PATH="$P"
export HYBRIS_LD_DEBUG=0
# композитор: passthrough EGL_DEFAULT_DISPLAY (null ws). Клиентам не мешает —
# Qt/wayland-egl просит EGL_PLATFORM_WAYLAND явно.
export HYBRIS_EGLPLATFORM=null
# GLES-lookup в egl.c делает dlopen этого пути; glvnd-стабы дали бы рекурсию
# в GLdispatch. Несуществующий путь → падение в вендорный eglGetProcAddress (PowerVR).
export HYBRIS_LIBGLESV2=/nonexistent-gles
export __EGL_VENDOR_LIBRARY_FILENAMES=/usr/share/glvnd/egl_vendor.d/10_hypr.json

if [ -x /data/local/tmp/glibc-bin/keywatch ]; then
	# terminate the watchdog, not Hyprland: its SIGTERM handler stops Hyprland cleanly
	/data/local/tmp/glibc-bin/keywatch /dev/input/event0 start-hyprland 5000 >>"$LOG" 2>&1 &
fi

input keyevent KEYCODE_WAKEUP
stop_stack
echo "=== $(date) starting glibc Hyprland ===" >>"$LOG"
chroot "$R" /usr/bin/start-hyprland --no-nixgl --path /usr/bin/Hyprland -- --i-am-really-stupid >>"$LOG" 2>&1
echo "=== $(date) start-hyprland exited $? ===" >>"$LOG"
