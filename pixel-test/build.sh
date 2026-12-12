#!/bin/sh
# pixel-test — сканер физических пикселей панели: QImage 1344×2992, один белый
# пиксель на строку; DONE красит первую видимую точку зелёным, предыдущую —
# красным и переходит на строку ниже.
#
#   sh pixel-test/build.sh              # docker: нативный arm64 chroot в дерево
#   sh pixel-test/build.sh --device     # chroot на самом устройстве
#
# Деплой на устройство: sh pixel-test/deploy.sh
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
SYS="$ROOT/rootfs/system"
MODE="${1:-docker}"

build_cmd() {
	chroot "$1" /bin/bash -c "export PATH=/usr/bin:/bin:/usr/sbin:/sbin; cmake -S /src/pixel-test -B /tmp/pixel-test -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build /tmp/pixel-test && cp /tmp/pixel-test/pixel-test /usr/bin/pixel-test && mkdir -p /usr/share/hypr/pixel-test && cp /src/pixel-test/main.qml /usr/share/hypr/pixel-test/"
}

if [ "$MODE" = "--device" ]; then
	ROOTFS=${ROOTFS:-/data/local/tmp/rootfs}
	mount -t proc proc "$ROOTFS/proc" 2>/dev/null || true
	mount -t tmpfs tmpfs "$ROOTFS/build-tmp" 2>/dev/null || { mkdir -p "$ROOTFS/build-tmp"; mount -t tmpfs tmpfs "$ROOTFS/build-tmp"; }
	[ -d "$ROOTFS/work/pixel-test" ] || mkdir -p "$ROOTFS/work/pixel-test"
	cp -a "$HERE/." "$ROOTFS/work/pixel-test/"
	build_cmd "$ROOTFS"
	echo "built on device: $ROOTFS/usr/bin/pixel-test"
else
	docker run --rm --privileged --platform linux/arm64 \
		-v "$SYS":/rootfs \
		-v "$HERE":/rootfs/src/pixel-test \
		alpine:3.22 sh -c '
			mount -t proc proc /rootfs/proc 2>/dev/null
			mount -t devtmpfs devtmpfs /rootfs/dev 2>/dev/null || mount --bind /dev /rootfs/dev
			mkdir -p /rootfs/build-tmp && mount -t tmpfs tmpfs /rootfs/build-tmp
			chroot /rootfs /bin/bash -c "export PATH=/usr/bin:/bin:/usr/sbin:/sbin; cmake -S /src/pixel-test -B /build-tmp/pixel-test -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build /build-tmp/pixel-test"
			cp /rootfs/build-tmp/pixel-test/pixel-test /rootfs/usr/bin/pixel-test
			mkdir -p /rootfs/usr/share/hypr/pixel-test
			cp /rootfs/src/pixel-test/main.qml /rootfs/usr/share/hypr/pixel-test/'
	echo "installed: rootfs/system/usr/bin/pixel-test"
fi
