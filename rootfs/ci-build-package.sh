#!/bin/bash
# Build one packages/<name> tree inside the alarm-rootfs CI image.
# Local package dependencies are built first; repo dependencies come from pacman.
set -euo pipefail

pkg="${1:?package directory name}"
root="$(cd "$(dirname "$0")/.." && pwd)"
pkgdir="$root/packages/$pkg"
ndk_ver=r29
ndk_api=35

if [[ ! -f "$pkgdir/PKGBUILD" ]]; then
  echo "no PKGBUILD in packages/$pkg" >&2
  exit 1
fi

if [[ ${EUID} -ne 0 ]]; then
  echo "ci-build-package.sh must run as root" >&2
  exit 1
fi

setup_pacman() {
  sed -i \
    -e 's/^#DisableSandboxFilesystem/DisableSandboxFilesystem/' \
    -e 's/^#DisableSandboxSyscalls/DisableSandboxSyscalls/' \
    -e 's/^CheckSpace/#CheckSpace/' \
    /etc/pacman.conf
  if ! grep -q '^DisableSandboxFilesystem' /etc/pacman.conf; then
    sed -i '/^\[options\]/a DisableSandboxFilesystem' /etc/pacman.conf
  fi
  if ! grep -q '^DisableSandboxSyscalls' /etc/pacman.conf; then
    sed -i '/^\[options\]/a DisableSandboxSyscalls' /etc/pacman.conf
  fi
  pacman-key --init
  pacman-key --populate archlinuxarm
  pacman -Syu --noconfirm
}

setup_builder() {
  pacman -S --noconfirm --needed \
    base-devel git curl unzip sudo \
    cmake ninja meson python \
    hyprwayland-scanner wayland-protocols xorgproto glaze hyprland-protocols \
    cli11 spirv-tools vulkan-headers \
    libcanberra libei libxcursor libx11 libxcb libxcomposite libxfixes libxrender \
    xcb-util xcb-util-errors xcb-util-image xcb-util-keysyms xcb-util-renderutil xcb-util-wm \
    sdbus-cpp xorg-xwayland tomlplusplus libproxy

  if ! id builder >/dev/null 2>&1; then
    useradd -m builder
  fi
  chmod 755 /home/builder
  echo 'builder ALL=(ALL) NOPASSWD: ALL' > /etc/sudoers.d/builder
  chmod 440 /etc/sudoers.d/builder

  if ! grep -q -- '-D_Nonnull=' /etc/makepkg.conf; then
    sed -i 's/^CFLAGS="-march/CFLAGS="-D_Nonnull= -D_Nullable= -D_Null_unspecified= -march/' /etc/makepkg.conf
  fi
  sed -i 's/^#\?MAKEFLAGS=.*/MAKEFLAGS="-j2"/' /etc/makepkg.conf
}

setup_ndk() {
  local zip="/tmp/android-ndk-${ndk_ver}-linux.zip"
  local dest="/opt/android-ndk-${ndk_ver}"
  if [[ ! -d "$dest/toolchains/llvm/prebuilt" ]]; then
    curl -fsSL -o "$zip" "https://dl.google.com/android/repository/android-ndk-${ndk_ver}-linux.zip"
    mkdir -p /opt
    unzip -q "$zip" -d /opt
    rm -f "$zip"
  fi
  local sysroot
  sysroot="$(echo "$dest"/toolchains/llvm/prebuilt/*/sysroot)"
  ln -sfn "$sysroot/usr/include/android" /usr/include/android
  mkdir -p /usr/lib/ndk-stubs
  ln -sfn "$sysroot/usr/lib/aarch64-linux-android/${ndk_api}/libandroid.so" /usr/lib/ndk-stubs/libandroid.so
  ln -sfn "$sysroot/usr/lib/aarch64-linux-android/${ndk_api}/libnativewindow.so" /usr/lib/ndk-stubs/libnativewindow.so
  if [[ -L /usr/lib/libandroid.so ]]; then
    rm -f /usr/lib/libandroid.so
  fi
  if [[ -L /usr/lib/libnativewindow.so ]]; then
    rm -f /usr/lib/libnativewindow.so
  fi
}

# Directory name for a dependency token, if this repo builds it.
local_dir_for() {
  local spec="$1"
  local name="${spec%%[<>=]*}"
  name="${name%% *}"
  if [[ -f "$root/packages/$name/PKGBUILD" ]]; then
    printf '%s\n' "$name"
    return 0
  fi
  local dir pkgbuild
  for dir in "$root"/packages/*/; do
    pkgbuild="$dir/PKGBUILD"
    [[ -f "$pkgbuild" ]] || continue
    if grep -Eq "^pkgname=\\(?[^#]*\\b${name}\\b" "$pkgbuild"; then
      basename "$dir"
      return 0
    fi
  done
  return 1
}

srcinfo_deps() {
  local dir="$1"
  su builder -c "cd '$dir' && makepkg --printsrcinfo" \
    | awk '/^\t(depends|makedepends) = / { print $3 }'
}

install_repo_dep() {
  local spec="$1"
  local name="${spec%%[<>=]*}"
  name="${name%% *}"
  [[ -n "$name" ]] || return 0
  if pacman -Q "$name" >/dev/null 2>&1; then
    return 0
  fi
  # Virtual packages such as libgl resolve here; sonames such as libEGL.so do not.
  pacman -S --noconfirm --needed "$name" >/dev/null 2>&1 || true
}

built=()

already_built() {
  local name="$1"
  local item
  for item in "${built[@]+"${built[@]}"}"; do
    [[ "$item" == "$name" ]] && return 0
  done
  return 1
}

build_one() {
  local name="$1"
  local dir="$root/packages/$name"
  local dep local_dep

  if already_built "$name"; then
    return 0
  fi
  if pacman -Q "$name" >/dev/null 2>&1; then
    built+=("$name")
    return 0
  fi

  echo "===== deps $name ====="
  while IFS= read -r dep; do
    [[ -n "$dep" ]] || continue
    if local_dep="$(local_dir_for "$dep")"; then
      if [[ "$local_dep" != "$name" ]]; then
        build_one "$local_dep"
      fi
    else
      install_repo_dep "$dep"
    fi
  done < <(srcinfo_deps "$dir")

  echo "===== build $name ====="
  rm -rf "/home/builder/packages/$name"
  mkdir -p /home/builder/packages
  cp -a "$dir" "/home/builder/packages/$name"
  chown -R builder:builder /home/builder/packages
  # ws-egl looks at $startdir/../../ws-egl
  ln -sfn "$root/ws-egl" /home/builder/ws-egl
  su builder -c "cd /home/builder/packages/$name && CMAKE_BUILD_PARALLEL_LEVEL=2 makepkg --nodeps --noconfirm"

  echo "===== install $name ====="
  shopt -s nullglob
  local pkgs=(/home/builder/packages/"$name"/*.pkg.tar.*)
  if ((${#pkgs[@]} == 0)); then
    echo "$name produced no package" >&2
    exit 1
  fi
  pacman -U --noconfirm "${pkgs[@]}"
  mkdir -p "$root/out/pkgs/$name"
  cp -a "${pkgs[@]}" "$root/out/pkgs/$name/"
  built+=("$name")
}

setup_pacman
setup_builder
setup_ndk
mkdir -p "$root/packages"
chown -R builder:builder "$root/packages"
build_one "$pkg"
echo "===== $pkg built ====="
