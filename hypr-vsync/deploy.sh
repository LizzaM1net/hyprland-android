#!/bin/sh
# Деплой собранного hypr-vsync на устройство (дерево rootfs уже залито целиком
# при деплое сессии; этот скрипт — для быстрой итерации поверх живого rootfs).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SYS="$HERE/../rootfs/system"

[ -x "$SYS/usr/bin/hypr-vsync" ] || { echo "не собран: sh hypr-vsync/build.sh"; exit 1; }

adb push "$SYS/usr/bin/hypr-vsync" /data/local/tmp/rootfs/usr/bin/hypr-vsync >/dev/null
adb push "$SYS/usr/share/hypr/vsync/main.qml" /data/local/tmp/rootfs/usr/share/hypr/vsync/main.qml >/dev/null
adb shell su -c 'chmod 755 /data/local/tmp/rootfs/usr/bin/hypr-vsync'
echo "deployed to /data/local/tmp/rootfs/usr/bin/hypr-vsync"
echo "запуск в сессии: sh hypr-vsync/vsync.sh"
