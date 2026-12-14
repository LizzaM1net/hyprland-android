#!/bin/bash
# Runs inside the builder image. pacstrap has no script of its own: this is the caller.
# Writes an unpacked root to /rootfs (a host directory, mounted in).
set -euo pipefail

root=/rootfs
list=/packages

if [[ ! -d "$root" ]]; then
  echo "mkroot: $root is not a directory" >&2
  exit 1
fi

mapfile -t wanted < <(grep -vE '^[[:space:]]*(#|$)' "$list")
conf=/pacman.aarch64.conf

pacman --config "$conf" -Sy --noconfirm

pkgs=()
skipped=()
for name in "${wanted[@]}"; do
  if pacman --config "$conf" -Si "$name" &>/dev/null; then
    pkgs+=("$name")
  else
    skipped+=("$name")
  fi
done

if ((${#skipped[@]})); then
  echo "mkroot: not in the repos, skipped: ${skipped[*]}"
fi
if ((${#pkgs[@]} == 0)); then
  echo "mkroot: no packages to install" >&2
  exit 1
fi

# -C: aarch64 config (Arch Linux ARM mirror). -M: do not copy the host's
# x86_64 mirrorlist. -c: image package cache.
# No -K: copy this image's keyring. GnuPG drops the ALARM master-key
# certifications (they are SHA1), so the image locally signs the builder key.
pacstrap -C "$conf" -M -c "$root" "${pkgs[@]}"

echo "mkroot: installed ${#pkgs[@]} packages into $root"
