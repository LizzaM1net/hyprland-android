#!/bin/sh
# hypr-vsync — демо Qt Quick клиент (vsync-градиент + FPS): первый demo-app
# для glibc-сессии. Сборка внутри chroot против qt6 из pacman; артефакты
# ставятся в дерево rootfs (/usr/bin/hypr-vsync, /usr/share/hypr/vsync/main.qml).
#
#   sh hypr-vsync/build.sh              # docker: нативный arm64 chroot в дерево
#   sh hypr-vsync/build.sh --device     # chroot на самом устройстве
#
# Деплой на устройство: sh hypr-vsync/deploy.sh
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
SYS="$ROOT/rootfs/system"
MODE="${1:-docker}"

build_cmd() {
	chroot "$1" /bin/bash -c "export PATH=/usr/bin:/bin:/usr/sbin:/sbin; cmake -S /src/hypr-vsync -B /tmp/hypr-vsync -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build /tmp/hypr-vsync && cp /tmp/hypr-vsync/hypr-vsync /usr/bin/hypr-vsync && mkdir -p /usr/share/hypr/vsync && cp /src/hypr-vsync/main.qml /usr/share/hypr/vsync/"
}

if [ "$MODE" = "--device" ]; then
	ROOTFS=${ROOTFS:-/data/local/tmp/rootfs}
	mount -t proc proc "$ROOTFS/proc" 2>/dev/null || true
	mount -t tmpfs tmpfs "$ROOTFS/build-tmp" 2>/dev/null || { mkdir -p "$ROOTFS/build-tmp"; mount -t tmpfs tmpfs "$ROOTFS/build-tmp"; }
	[ -d "$ROOTFS/work/hypr-vsync" ] || mkdir -p "$ROOTFS/work/hypr-vsync"
	cp -a "$HERE/." "$ROOTFS/work/hypr-vsync/"
	build_cmd "$ROOTFS"
	echo "built on device: $ROOTFS/usr/bin/hypr-vsync"
else
	docker run --rm --privileged --platform linux/arm64 \
		-v "$SYS":/rootfs \
		-v "$HERE":/rootfs/src/hypr-vsync \
		alpine:3.22 sh -c '
			mount -t proc proc /rootfs/proc 2>/dev/null
			mount -t devtmpfs devtmpfs /rootfs/dev 2>/dev/null || mount --bind /dev /rootfs/dev
			mkdir -p /rootfs/build-tmp && mount -t tmpfs tmpfs /rootfs/build-tmp
			chroot /rootfs /bin/bash -c "export PATH=/usr/bin:/bin:/usr/sbin:/sbin; cmake -S /src/hypr-vsync -B /build-tmp/hypr-vsync -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build /build-tmp/hypr-vsync"
			cp /rootfs/build-tmp/hypr-vsync/hypr-vsync /rootfs/usr/bin/hypr-vsync
			mkdir -p /rootfs/usr/share/hypr/vsync
			cp /rootfs/src/hypr-vsync/main.qml /rootfs/usr/share/hypr/vsync/'
	echo "installed: rootfs/system/usr/bin/hypr-vsync"
fi
