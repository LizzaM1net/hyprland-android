#!/system/bin/sh
# Запуск pixel-test в живой glibc-сессии. Всё окружение даёт profile.d
# chroot'а (session-env.sh): WAYLAND_DISPLAY, qt6-плагины, шрифты.
#   adb shell su -c 'sh /data/local/tmp/pixel.sh'
#
# Грабли (тот же, что у vsync.sh): launch.sh монтирует /system /vendor /apex
# в ПРИВАТНОМ mount-namespace сессии — голый chroot из adb-shell их не видит,
# libhybris не находит вендорный libEGL.so («library "libEGL.so" not found»),
# Qt падает в «Failed to create RHI (backend 2)». Поэтому nsenter в mount-ns
# композитора перед chroot.
pkill -x pixel-test 2>/dev/null
sleep 0.3
HY=$(pgrep -x Hyprland | head -1)
[ -n "$HY" ] || { echo "Hyprland не запущен — сначала сессия (launch.sh)"; exit 1; }
chroot /data/local/tmp/rootfs /usr/bin/nsenter -t "$HY" -m /bin/sh -c \
	'chroot /data/local/tmp/rootfs /bin/bash -lc "setsid pixel-test </dev/null >>/tmp/pixel-test.log 2>&1 &"'
echo "запущен; лог: /tmp/pixel-test.log"
