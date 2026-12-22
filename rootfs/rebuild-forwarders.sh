#!/bin/bash
# Rebuild libhybris (bionic linker + the glibc AHardwareBuffer forwarders)
# and ws-egl (android_dlopen goes through libhybris). Run inside the aarch64
# chroot, with /work bound to this repository. android-headers must already
# be installed: ws-egl includes <android/hardware_buffer.h>.
set -euo pipefail

if [[ ! -f /usr/include/android/hardware_buffer.h ]]; then
	echo "android-headers is not installed: /usr/include/android/hardware_buffer.h is missing" >&2
	exit 1
fi
# The NDK stubs currently occupy these names. pacman will not replace a file
# it does not own, so the symlink has to be gone before the new package.
if [[ -L /usr/lib/libandroid.so || -L /usr/lib/libnativewindow.so ]]; then
	rm -f /usr/lib/libandroid.so /usr/lib/libnativewindow.so
fi
sed -i 's|-L/usr/lib/ndk-stubs ||g' /etc/makepkg.conf

install_one() {
	local p="$1"
	shift
	local dir="/home/builder/packages/$p"
	cp -a "/work/packages/$p/PKGBUILD" "$dir/PKGBUILD"
	if [[ "$p" == libhybris ]]; then
		cp -a /work/packages/libhybris/android_forward.c \
			/work/packages/libhybris/nativewindow.map \
			/work/packages/libhybris/hybris-probe.c \
			"$dir/"
		chown builder:builder "$dir/android_forward.c" "$dir/nativewindow.map" "$dir/hybris-probe.c"
	fi
	chown -R builder:builder "$dir"
	rm -f "$dir"/*.pkg.tar.*
	echo "===== build $p ====="
	su builder -c "cd '$dir' && CMAKE_BUILD_PARALLEL_LEVEL=2 makepkg --nodeps --noconfirm $*"
	shopt -s nullglob
	local pkgs=("$dir"/*.pkg.tar.*)
	if ((${#pkgs[@]} == 0)); then
		echo "===== $p produced no package ====="
		exit 1
	fi
	echo "===== install $p ====="
	pacman -U --noconfirm "${pkgs[@]}"
}

install_one libhybris --noextract --noprepare -f
install_one ws-egl -f
echo "===== forwarders installed ====="
