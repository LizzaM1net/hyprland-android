#!/bin/sh
# Сборка hypr-menu под Android (arm64-v8a) против Qt 6.10.3 (пребилд android_arm64_v8a).
# QPA hyprheadless и wayland-клиент ссылаются на приватные заголовки нашей сборки qtbase-android-wayland.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
QT_OFFICIAL="${QT:-$HOME/Development/Qt/6.10.3/android_arm64_v8a}"   # Quick/Qml/прочие модули
QT_WAYLAND="$HOME/Projects/hyprland-android/out/qt-android-wayland"  # наш qtbase c wayland QPA
NDK="${NDK:-$HOME/Development/sdk/ndk/28.2.13676358}"
BUILD="$HERE/build"

if [ ! -f "$BUILD/CMakeCache.txt" ]; then
  cmake -S "$HERE" -B "$BUILD" -G Ninja \
    -DCMAKE_MAKE_PROGRAM="$(command -v ninja)" \
    -DCMAKE_TOOLCHAIN_FILE="$QT_OFFICIAL/lib/cmake/Qt6/qt.toolchain.cmake" \
    -DQT_HOST_PATH="${QT_HOST_PATH:-$HOME/Development/Qt/6.10.3/macos}" \
    -DANDROID_NDK_ROOT="$NDK" \
    -DANDROID_PLATFORM=android-28 \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_PREFIX_PATH="$QT_OFFICIAL;$QT_WAYLAND" \
    "$@"
fi
cmake --build "$BUILD"
