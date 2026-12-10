#!/bin/bash
# Runs inside the aarch64 rootfs. makepkg downloads sources. Built packages
# are installed before the next one, because later PKGBUILDs depend on them.
set -u
sed -i \
    -e 's/^#DisableSandboxFilesystem/DisableSandboxFilesystem/' \
    -e 's/^#DisableSandboxSyscalls/DisableSandboxSyscalls/' \
    -e 's/^CheckSpace/#CheckSpace/' \
    -e 's|^Include = /etc/pacman.d/mirrorlist|Server = https://mirrors.dotsrc.org/archlinuxarm/$arch/$repo|' \
    /etc/pacman.conf

pacman -Sy --noconfirm --needed base-devel cmake ninja meson \
  hyprwayland-scanner wayland-protocols xorgproto glaze hyprland-protocols \
  cli11 spirv-tools vulkan-headers git \
  libcanberra libei libxcursor libx11 libxcb libxcomposite libxfixes libxrender \
  xcb-util xcb-util-errors xcb-util-image xcb-util-keysyms xcb-util-renderutil xcb-util-wm \
  sdbus-cpp xorg-xwayland tomlplusplus libproxy

if ! id builder >/dev/null 2>&1; then
  useradd -m builder
fi
chmod 755 /home/builder
echo 'builder ALL=(ALL) NOPASSWD: ALL' > /etc/sudoers.d/builder
chmod 440 /etc/sudoers.d/builder
# Keep bare git clones. makepkg fetches them, and wiping them means another
# full clone on the next run.
rm -rf /tmp/pkg-src
mkdir -p /tmp/pkg-src
shopt -s nullglob
for repo in /home/builder/packages/*/*; do
  if [[ -d $repo/objects && -f $repo/HEAD ]]; then
    parent=$(basename "$(dirname "$repo")")
    mkdir -p "/tmp/pkg-src/$parent"
    mv "$repo" "/tmp/pkg-src/$parent/"
  fi
done
rm -rf /home/builder/packages
mkdir -p /home/builder/packages
cp -a /work/packages/. /home/builder/packages/
if [[ -d /tmp/pkg-src ]]; then
  cp -a /tmp/pkg-src/. /home/builder/packages/
  rm -rf /tmp/pkg-src
fi
chown -R builder:builder /home/builder/packages

# NDK headers and stub libraries. Only the android/ include tree is exposed,
# so glibc's own headers stay in front.
ln -sfn /ndk-sysroot/usr/include/android /usr/include/android
# Only the two Android stub libraries. The NDK directory also contains a
# bionic libc.so, and putting that on the link path replaces glibc.
mkdir -p /usr/lib/ndk-stubs
ln -sfn /ndk-sysroot/usr/lib/aarch64-linux-android/35/libandroid.so /usr/lib/ndk-stubs/libandroid.so
ln -sfn /ndk-sysroot/usr/lib/aarch64-linux-android/35/libnativewindow.so /usr/lib/ndk-stubs/libnativewindow.so
# /usr/lib/libandroid.so and libnativewindow.so are the libhybris forwarders.
# The NDK files are empty stubs; a symlink here would satisfy DT_NEEDED with
# a function that returns without doing anything. Only a leftover symlink is
# removed — a real forwarder installed by the libhybris package stays.
if [[ -L /usr/lib/libandroid.so ]]; then
  rm -f /usr/lib/libandroid.so
fi
if [[ -L /usr/lib/libnativewindow.so ]]; then
  rm -f /usr/lib/libnativewindow.so
fi
# NDK nullability qualifiers are not macros in glibc's cdefs.h.
if ! grep -q -- '-D_Nonnull=' /etc/makepkg.conf; then
  sed -i 's/^CFLAGS="-march/CFLAGS="-D_Nonnull= -D_Nullable= -D_Null_unspecified= -march/' /etc/makepkg.conf
fi
# -L/usr/lib/ndk-stubs is searched before /usr/lib, so it would link the stubs
# even after the forwarders are installed.
sed -i 's|-L/usr/lib/ndk-stubs ||g' /etc/makepkg.conf
# qtdeclarative's C++ files get the compiler OOM-killed at the default job
# count. Two compiles at a time stays inside the container memory limit.
sed -i 's/^#\?MAKEFLAGS=.*/MAKEFLAGS="-j2"/' /etc/makepkg.conf

run() {
  local p="$1"
  if pacman -Q "$p" >/dev/null 2>&1; then
    echo "===== $p already installed ====="
    return 0
  fi
  echo "===== build $p ====="
  # sudo cannot raise privileges on this mount, so dependencies are installed
  # by root with pacman -U after each package, and makepkg skips its own check.
  if ! su builder -c "cd /home/builder/packages/$p && CMAKE_BUILD_PARALLEL_LEVEL=2 makepkg --nodeps --noconfirm"; then
    echo "===== $p failed ====="
    exit 1
  fi
  echo "===== install $p ====="
  shopt -s nullglob
  local pkgs=(/home/builder/packages/$p/*.pkg.tar.*)
  if ((${#pkgs[@]} == 0)); then
    echo "===== $p produced no package ====="
    exit 1
  fi
  pacman -U --noconfirm "${pkgs[@]}" || exit 1
}

for p in hypr-udev-rules libhybris ws-egl aquamarine hyprtoolkit hyprland-guiutils hyprpaper hyprland \
         qt6-base qt6-shadertools qt6-declarative quickshell; do
  run "$p"
done
echo "===== all packages built ====="
