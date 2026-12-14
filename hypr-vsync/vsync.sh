#!/system/bin/sh
# Запуск hypr-vsync в живой glibc-сессии. Всё окружение даёт profile.d
# chroot'а (session-env.sh): WAYLAND_DISPLAY, qt6-плагины, шрифты.
#   adb shell su -c 'sh /data/local/tmp/vsync.sh'
pkill -x hypr-vsync 2>/dev/null
sleep 0.3
chroot /data/local/tmp/rootfs /bin/bash -lc 'setsid hypr-vsync </dev/null >>/tmp/hypr-vsync.log 2>&1 &'
echo "запущен; лог: /tmp/hypr-vsync.log"
