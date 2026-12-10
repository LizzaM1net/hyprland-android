#!/bin/bash
# Build the pacstrap image from archlinux:latest, then install rootfs/packages
# into rootfs/system. The result stays unpacked.
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
image=hypr-rootfs-builder

docker build --platform linux/amd64 -t "$image" "$here"

mkdir -p "$here/system"
# Previous root was official Arch x86_64. Drop it before installing aarch64 packages.
docker run --rm --platform linux/amd64 \
  -v "$here/system":/rootfs \
  archlinux:latest \
  bash -c 'shopt -s dotglob; rm -rf /rootfs/*'

docker run --rm --privileged --platform linux/amd64 \
  -v "$here/system":/rootfs \
  -v "$here/packages":/packages:ro \
  -v "$here/mkroot.sh":/mkroot.sh:ro \
  -v "$here/pacman.aarch64.conf":/pacman.aarch64.conf:ro \
  "$image" \
  bash /mkroot.sh
