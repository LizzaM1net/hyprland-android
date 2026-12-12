#!/bin/sh
# Деплой собранного pixel-test на устройство (дерево rootfs уже залито целиком
# при деплое сессии; этот скрипт — для быстрой итерации поверх живого rootfs).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SYS="$HERE/../rootfs/system"

[ -x "$SYS/usr/bin/pixel-test" ] || { echo "не собран: sh pixel-test/build.sh"; exit 1; }

adb push "$SYS/usr/bin/pixel-test" /data/local/tmp/rootfs/usr/bin/pixel-test >/dev/null
adb push "$SYS/usr/share/hypr/pixel-test/main.qml" /data/local/tmp/rootfs/usr/share/hypr/pixel-test/main.qml >/dev/null
adb shell su -c 'chmod 755 /data/local/tmp/rootfs/usr/bin/pixel-test'
echo "deployed to /data/local/tmp/rootfs/usr/bin/pixel-test"
echo "запуск в сессии: adb shell su -c 'sh /data/local/tmp/pixel.sh'"
