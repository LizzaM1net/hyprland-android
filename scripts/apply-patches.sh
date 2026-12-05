#!/bin/bash
# Применить патчи из scripts/patches/<pkg>.patch к src/<pkg> (идемпотентно: уже наложенный пропускается).
# Использование: scripts/apply-patches.sh [pkg ...]   (без аргументов — все)
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/env.sh"
rc=0
for p in "${@:-$HERE"/patches/*.patch"}"; do
  f="$(basename "$p")"; [ -f "$HERE/patches/$f" ] || f="$(basename "$(ls "$HERE/patches/$f"* 2>/dev/null | head -1)")"
  pkg="${f%.patch}"; d="$SRC/$pkg"
  [ -d "$d/.git" ] || { err "нет исходников $d"; rc=1; continue; }
  if git -C "$d" apply --reverse --check "$HERE/patches/$f" >/dev/null 2>&1; then
    say "[$pkg] уже наложен"; continue
  fi
  if git -C "$d" apply --check "$HERE/patches/$f" >/dev/null 2>&1; then
    git -C "$d" apply "$HERE/patches/$f" && say "[$pkg] наложен $f" || rc=1
  else
    err "[$pkg] патч $f не применяется"; git -C "$d" apply --check "$HERE/patches/$f" 2>&1 | head -5; rc=1
  fi
done
exit $rc
