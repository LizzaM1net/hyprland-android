#!/bin/sh
# Сборка ws-egl (EGL-обёртка + wayland ws-модуль) тем же тулчейном, что и весь стек.
# Использование: sh ws-egl/build.sh [--clean]
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(dirname "$HERE")"

# env.sh рендерит build/toolchain.cmake и выставляет NDK/API/PREFIX
# (осторожно: env.sh объявляет свой ROOT = out/root — поэтому тут REPO)
. "$REPO/scripts/env.sh"

if [ "$1" = "--clean" ]; then
    rm -rf "$REPO/build/ws-egl"
fi

cmake -S "$HERE" -B "$REPO/build/ws-egl" -G Ninja \
    --toolchain "$REPO/build/toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release
cmake --build "$REPO/build/ws-egl" -j "${JOBS:-6}"

echo
echo "OK: $REPO/build/ws-egl/libEGLws.so, $REPO/build/ws-egl/eglplatform_wayland.so, ahb-formats"
echo "Deploy: adb push в $PREFIX/lib (+ env LIBEGL=/system/lib64/libEGL.so, HYBRIS_EGLPLATFORM_DIR=$PREFIX/lib)"
echo "Formats: sh ws-egl/run-formats.sh"
