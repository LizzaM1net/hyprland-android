#!/bin/sh
# hypr-menu против Qt из префикса стека (scripts/build.sh qtbase qtdeclarative).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HA="$(cd "$HERE/.." && pwd)"
# shellcheck disable=SC1091
. "$HA/scripts/env.sh"
BUILD="$HERE/build"
QT_PREFIX="$ROOT$PREFIX"

[ -f "$QT_PREFIX/lib/cmake/Qt6Quick/Qt6QuickConfig.cmake" ] \
  || { echo "нет Qt Quick в $QT_PREFIX — сначала: ./scripts/build.sh qtbase qtshadertools qtdeclarative"; exit 1; }

if [ -f "$BUILD/CMakeCache.txt" ] && grep -q 'android_arm64\|qt-android-wayland' "$BUILD/CMakeCache.txt"; then
  rm -rf "$BUILD"
fi

if [ ! -f "$BUILD/CMakeCache.txt" ]; then
  cmake -S "$HERE" -B "$BUILD" -G Ninja \
    -DCMAKE_MAKE_PROGRAM="$(command -v ninja)" \
    -DCMAKE_TOOLCHAIN_FILE="$QT_PREFIX/lib/cmake/Qt6/qt.toolchain.cmake" \
    -DQT_HOST_PATH="$QT_HOST" \
    -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    "$@"
fi
cmake --build "$BUILD"
