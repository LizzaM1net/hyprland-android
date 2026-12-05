#!/bin/bash
# Сборка qtbase 6.10.3 для Android (arm64-v8a) с wayland-клиентом (QPA + QtWaylandClient).
# Пребилд Qt for Android содержит только `android` QPA, поэтому wayland-QPA собираем сами.
# Результат: out/qt-android-wayland (libQt6{Core,Gui,Network,WaylandClient}, plugins/platforms/libqwayland*).
# Подробности и грабли — hypr-menu/README.md.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$HERE/src/qtbase"
BUILD="$HERE/src/qtbase-build"
OUT="$HERE/out/qt-android-wayland"
NDK="${NDK:-$HOME/Development/sdk/ndk/28.2.13676358}"
SDK="${ANDROID_SDK:-$HOME/Development/sdk}"
QT_HOST="${QT_HOST_PATH:-$HOME/Development/Qt/6.10.3/macos}"

# pkg-config только на наш целевой префикс (важно: иначе в кэш оседает хостовый и тянет -lb2/-lbrotlidec)
export PKG_CONFIG="$HERE/build/cross-pkg-config"

# Всегда чистый build-dir: кэш с хостовыми флагами (macOS sysroot/-arch) портит повторные конфигурации
rm -rf "$BUILD"
mkdir -p "$BUILD"
cd "$BUILD"
/opt/homebrew/bin/cmake \
  -DCMAKE_SYSTEM_NAME=Android \
  -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
  -DANDROID_PLATFORM=android-28 \
  -DANDROID_ABI=arm64-v8a \
  -DQT_HOST_PATH="$QT_HOST" \
  -DQT_QMAKE_TARGET_MKSPEC=android-clang \
  -DANDROID_NDK_ROOT="$NDK" \
  -DANDROID_SDK_ROOT="$SDK" \
  -DCMAKE_C_COMPILER="$NDK/toolchains/llvm/prebuilt/darwin-x86_64/bin/aarch64-linux-android28-clang" \
  -DCMAKE_CXX_COMPILER="$NDK/toolchains/llvm/prebuilt/darwin-x86_64/bin/aarch64-linux-android28-clang++" \
  -DCMAKE_INSTALL_PREFIX="$OUT" \
  -DFEATURE_pkg_config=ON \
  -DFEATURE_wayland=ON \
  -DFEATURE_testlib=OFF \
  -DFEATURE_widgets=OFF \
  -DFEATURE_dbus=OFF \
  -DINPUT_libb2=no \
  -DINPUT_brotli=no \
  -DINPUT_libudev=no \
  -DFEATURE_vulkan=OFF \
  -DPKG_CONFIG_EXECUTABLE="$PKG_CONFIG" \
  -DWaylandScanner_EXECUTABLE="$HERE/out/host/bin/wayland-scanner" \
  -DQT_FIND_ALL_PACKAGES_ALWAYS=ON \
  -DQT_NO_HANDLE_APPLE_SINGLE_ARCH_CROSS_COMPILING=ON \
  -DQT_BUILD_EXAMPLES=FALSE \
  -DQT_BUILD_TESTS=FALSE \
  -DQT_BUILD_BENCHMARKS=FALSE \
  -G Ninja "$SRC" "$@"

cmake --build . --parallel "$(sysctl -n hw.ncpu)"
cmake --install .
echo "OK: qtbase-android-wayland → $OUT"
