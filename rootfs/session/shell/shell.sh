#!/bin/sh
# Оболочка quickshell (glibc rootfs): qs из pacman, шрифты через fontconfig,
# плагины Qt на штатных путях — весь bionic-обвес (LD_LIBRARY_PATH,
# QT_PLUGIN_PATH, QT_QPA_FONTDIR) не нужен.
#   shell.sh            — старт, если ещё не запущена (hyprland.start)
#   shell.sh powermenu  — показать меню (удержание питания); уже открытое не трогает
#   shell.sh screenshot — кадр экрана (quickshell просит wlr-screencopy)
#   shell.sh dismiss|exit|reboot|powerOff
QS=/usr/share/hypr/shell

# Скрипт зовут из любой среды (adb chroot-шелл с Android-PATH в том числе),
# поэтому PATH и дисплей задаём сами; сессия даёт то же самое через profile.d.
export PATH=/usr/bin:/bin:/usr/sbin:/sbin:$PATH
export XDG_RUNTIME_DIR=/run
export WAYLAND_DISPLAY="${WAYLAND_DISPLAY:-wayland-1}"
export HOME=/root
export XDG_CACHE_HOME=/root/.cache
export QT_FORCE_STDERR_LOGGING=1
# GPU-путь чинён: bionic errno-блок ставится per-glibc-thread из gralloc_ahb
# (hypr_bionic_tls_install) — рендер-поток Qt больше не падает в mapper HAL.
# Если вдруг вернётся SEGV в QSGRenderThread — временно вернуть
# export QT_QUICK_BACKEND=software.

running() {
	qs -p "$QS" list -j 2>/dev/null | grep -q '"id"'
}

start() {
	setsid qs -p "$QS" </dev/null >>"$QS/shell.log" 2>&1 &
}

wait_running() {
	i=0
	while [ "$i" -lt 50 ]; do
		running && return 0
		sleep 0.1
		i=$((i + 1))
	done
	return 1
}

case "${1:-}" in
	powermenu|screenshot|dismiss|exit|reboot|powerOff)
		running || start
		wait_running || exit 1
		exec qs -p "$QS" ipc call shell "$1"
		;;
	*)
		start
		;;
esac
