# env.sh — общее окружение кросс-сборки стека Hyprland под Android (bionic, NDK).
# Подключать: . scripts/env.sh   (из bash; macOS bash 3.2 — без declare -A/mapfile)

HA="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# В пути есть пробелы — autotools такое отвергает, pkg-config экранирует «\ », и не все потребители это верно
# читают. Работаем через симлинк без пробелов.
case "$HA" in
  *" "*) HA_LINK="${HA_LINK:-$HOME/Development/hyprland-android}"
         [ -e "$HA_LINK" ] || ln -sfn "$HA" "$HA_LINK" || { echo "не могу создать симлинк $HA_LINK" >&2; return 1 2>/dev/null || exit 1; }
         HA="$HA_LINK" ;;
esac

NDK="${NDK:-$HOME/Development/sdk/ndk/29.0.14206865}"
API="${API:-35}"                          # максимум для этого NDK; на устройстве Android 17 (API 37)
PREFIX="${PREFIX:-/data/local/tmp/hypr}"  # где всё живёт на устройстве; вшивается в пути и rpath
JOBS="${JOBS:-8}"

TC="$NDK/toolchains/llvm/prebuilt/darwin-x86_64"
SYSROOT="$TC/sysroot"
TRIPLE="aarch64-linux-android$API"
CC="$TC/bin/$TRIPLE-clang"
CXX="$TC/bin/$TRIPLE-clang++"
AR="$TC/bin/llvm-ar"
NM="$TC/bin/llvm-nm"
RANLIB="$TC/bin/llvm-ranlib"
STRIP="$TC/bin/llvm-strip"

SRC="$HA/src"
BUILD="$HA/build"     # каталоги сборки (build/<pkg>) + отрендеренные шаблоны
OUT="$HA/out"
ROOT="$OUT/root"      # DESTDIR: staging-корень (out/root + PREFIX)
HOST="$OUT/host"      # нативные инструменты (wayland-scanner, hyprwayland-scanner)
LOGS="$HA/logs"       # logs/<pkg>.log — полный вывод последней сборки пакета
SCRIPTS="$HA/scripts"

# Общие флаги. libc++ — общая (libc++_shared.so), как у Qt для Android.
CFLAGS="-O2 -g -fno-omit-frame-pointer -Wno-unknown-warning-option -Wno-unused-command-line-argument"
CXXFLAGS="$CFLAGS"
LDFLAGS="-L$ROOT$PREFIX/lib -Wl,-z,max-page-size=16384 -Wl,-rpath,$PREFIX/lib"
# meson cc.find_library() drops -L from c_link_args; clang still searches LIBRARY_PATH (librt.a / libpthread.a stubs).
export LIBRARY_PATH="$ROOT$PREFIX/lib${LIBRARY_PATH:+:$LIBRARY_PATH}"

# pkg-config (Homebrew pkgconf): для цели — только наш префикс (через sysroot), для хоста — out/host + brew.
PKGCONF="$(command -v pkg-config)"
export PKG_CONFIG="$BUILD/cross-pkg-config"
export PKG_CONFIG_LIBDIR="$ROOT$PREFIX/lib/pkgconfig:$ROOT$PREFIX/share/pkgconfig"
export PKG_CONFIG_SYSROOT_DIR="$ROOT"
unset PKG_CONFIG_PATH
export CMAKE_POLICY_VERSION_MINIMUM=3.5   # старые проекты (cmake_minimum_required < 3.5) под CMake 4
export PATH="/opt/homebrew/bin:$HOST/bin:$TC/bin:$PATH"   # инструменты из brew первыми (python3 >= 3.11 и т.п.)

# --- вывод -------------------------------------------------------------------
say()  { printf '\n==> %s\n' "$*"; }
err()  { printf '!!! %s\n' "$*" >&2; }
log_run() { # log_run <pkg> <cmd...>: полный вывод — в logs/<pkg>.log
  local pkg="$1"; shift
  mkdir -p "$LOGS"
  "$@" >> "$LOGS/$pkg.log" 2>&1
}
show_errors() { # показать ошибки из лога пакета
  grep -nE "ERROR: |Error [0-9]|error:|FAILED: |undefined reference|does not run|not found:?$|No such file" "$LOGS/$1.log" 2>/dev/null \
    | grep -vE "Werror|-Wno-error|error\.c|error\.h|g_iconv|check for|Checking whether" | head -n "${2:-12}"
}

QT_VER="${QT_VER:-6.10.3}"
QT_HOST="${QT_HOST_PATH:-$HOME/Development/Qt/$QT_VER/macos}"

# --- шаблоны (перегенерируются при каждом запуске, атомарно) -------------------
render_templates() {
  mkdir -p "$BUILD"
  local t
  for t in cross.ini toolchain.cmake qt-linux-toolchain.cmake cross-pkg-config host-pkg-config; do
    sed -e "s|@HA@|$HA|g" -e "s|@NDK@|$NDK|g" -e "s|@API@|$API|g" -e "s|@PREFIX@|$PREFIX|g" \
        -e "s|@ROOT@|$ROOT|g" -e "s|@HOST@|$HOST|g" -e "s|@TC@|$TC|g" -e "s|@TRIPLE@|$TRIPLE|g" -e "s|@SYSROOT@|$SYSROOT|g" \
        -e "s|@PKGCONF@|$PKGCONF|g" -e "s|@CFLAGS@|$CFLAGS|g" -e "s|@LDFLAGS@|$LDFLAGS|g" \
        -e "s|@BUILD_PKGCONFIG@|$BUILD/cross-pkg-config|g" -e "s|@HOST_PKGCONFIG@|$BUILD/host-pkg-config|g" \
        -e "s|@CFLAGS_LIST@|$(printf '%s' "$CFLAGS" | sed "s/ /', '/g; s/^/'/; s/$/'/")|g" \
        -e "s|@LDFLAGS_LIST@|$(printf '%s' "$LDFLAGS" | sed "s/ /', '/g; s/^/'/; s/$/'/")|g" \
        "$HA/scripts/templates/$t.in" > "$BUILD/.tmp.$t.$$" && mv -f "$BUILD/.tmp.$t.$$" "$BUILD/$t" || return 1
  done
  chmod +x "$BUILD/cross-pkg-config" "$BUILD/host-pkg-config"
}

# Qt-модуль: Linux-on-bionic тулчейн (не android.toolchain.cmake).
qt_cmake_cfg() {
  local pkg="$1"; shift
  mkdir -p "$LOGS" "$BUILD/$pkg"
  : > "$LOGS/$pkg.log"
  log_run "$pkg" cmake -S "$(src_of "$pkg")" -B "$BUILD/$pkg" -G Ninja \
      --toolchain "$BUILD/qt-linux-toolchain.cmake" \
      -DCMAKE_INSTALL_PREFIX="$PREFIX" \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_MAKE_PROGRAM="$(command -v ninja)" \
      -DPKG_CONFIG_EXECUTABLE="$PKG_CONFIG" \
      -DQT_HOST_PATH="$QT_HOST" \
      -DQT_QMAKE_TARGET_MKSPEC=linux-clang-libc++ \
      -DQT_NO_HANDLE_APPLE_SINGLE_ARCH_CROSS_COMPILING=ON \
      -DQT_BUILD_EXAMPLES=FALSE \
      -DQT_BUILD_TESTS=FALSE \
      -DQT_BUILD_BENCHMARKS=FALSE \
      "$@"
}

# Последующие Qt-модули: тулчейн из установленного qtbase (chainload linux-on-bionic).
qt_module_cfg() {
  local pkg="$1"; shift
  mkdir -p "$LOGS" "$BUILD/$pkg"
  : > "$LOGS/$pkg.log"
  log_run "$pkg" cmake -S "$(src_of "$pkg")" -B "$BUILD/$pkg" -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE="$ROOT$PREFIX/lib/cmake/Qt6/qt.toolchain.cmake" \
      -DCMAKE_INSTALL_PREFIX="$PREFIX" \
      -DCMAKE_PREFIX_PATH="$ROOT$PREFIX" \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_MAKE_PROGRAM="$(command -v ninja)" \
      -DQT_HOST_PATH="$QT_HOST" \
      -DQT_ADDITIONAL_HOST_PACKAGES_PREFIX_PATH="$HOST" \
      -DQT_ADDITIONAL_PACKAGES_PREFIX_PATH="$HOST" \
      -DQT_NO_HANDLE_APPLE_SINGLE_ARCH_CROSS_COMPILING=ON \
      -DQT_BUILD_EXAMPLES=FALSE \
      -DQT_BUILD_TESTS=FALSE \
      -DQT_BUILD_BENCHMARKS=FALSE \
      "$@"
}

src_of() { # каталог исходников пакета: pkgdir (абсолютный или относительно $SRC) или $SRC/<pkg>
  case "${pkgdir:-$1}" in /*) printf '%s' "${pkgdir}" ;; *) printf '%s' "$SRC/${pkgdir:-$1}" ;; esac
}

# --- meson --------------------------------------------------------------------
meson_cfg() { # meson_cfg <pkg> [-Dopt=val ...]   (каталог исходника: $SRC/${pkgdir:-$pkg})
  local pkg="$1"; shift
  local reconf=""
  mkdir -p "$LOGS" "$BUILD/$pkg"
  : > "$LOGS/$pkg.log"
  [ -d "$BUILD/$pkg/meson-info" ] && reconf="--reconfigure"
  log_run "$pkg" meson setup "$(src_of "$pkg")" "$BUILD/$pkg" --cross-file "$BUILD/cross.ini" \
      --prefix "$PREFIX" --buildtype debugoptimized --wrap-mode nodownload $reconf "$@"
}
meson_do() { # meson_do <pkg>
  local pkg="$1"
  log_run "$pkg" ninja -C "$BUILD/$pkg" -j "$JOBS" && log_run "$pkg" meson install --no-rebuild -C "$BUILD/$pkg" --destdir "$ROOT"
}

# --- cmake --------------------------------------------------------------------
cmake_cfg() { # cmake_cfg <pkg> [-DOPT=val ...]
  local pkg="$1"; shift
  mkdir -p "$LOGS" "$BUILD/$pkg"
  : > "$LOGS/$pkg.log"
  log_run "$pkg" cmake -S "$(src_of "$pkg")" -B "$BUILD/$pkg" -G Ninja --toolchain "$BUILD/toolchain.cmake" \
      -DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_BUILD_TYPE=Release -DPKG_CONFIG_EXECUTABLE="$PKG_CONFIG" "$@"
}
cmake_do() { # cmake_do <pkg>
  local pkg="$1"
  log_run "$pkg" cmake --build "$BUILD/$pkg" -j "$JOBS" -- ${NINJA_ARGS:-} && log_run "$pkg" env DESTDIR="$ROOT" cmake --install "$BUILD/$pkg"
}

# --- autotools (configure запускается в build/<pkg>) --------------------------
at_cfg() { # at_cfg <pkg> [opts]
  local pkg="$1"; shift
  mkdir -p "$LOGS" "$BUILD/$pkg"
  : > "$LOGS/$pkg.log"
  ( cd "$BUILD/$pkg" && log_run "$pkg" env CC="$CC" CXX="$CXX" AR="$AR" NM="$NM" RANLIB="$RANLIB" STRIP="$STRIP" \
      CFLAGS="$CFLAGS" CXXFLAGS="$CXXFLAGS" LDFLAGS="$LDFLAGS" \
      "$(src_of "$pkg")/configure" --host="${athost:-$TRIPLE}" --prefix="$PREFIX" \
      --disable-static --disable-silent-rules "$@" )
}
at_do() { # at_do <pkg>
  local pkg="$1"
  ( cd "$BUILD/$pkg" && log_run "$pkg" make -j "$JOBS" && log_run "$pkg" make install DESTDIR="$ROOT" )
}

# --- нативные (хостовые) сборки: свои pkg-config и тулчейн macOS ---------------
host_env() { # host_env <cmd...>: без целевых pkg-config переменных (в macOS env нет -u)
  ( unset PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR PKG_CONFIG_PATH CMAKE_TOOLCHAIN_FILE LIBRARY_PATH
    export PKG_CONFIG="$BUILD/host-pkg-config"
    exec "$@" )
}
host_meson_cfg() { # host_meson_cfg <pkg> [opts]
  local pkg="$1"; shift
  local reconf=""
  mkdir -p "$LOGS" "$BUILD/$pkg"
  : > "$LOGS/$pkg.log"
  [ -d "$BUILD/$pkg/meson-info" ] && reconf="--reconfigure"
  log_run "$pkg" host_env meson setup "$(src_of "$pkg")" "$BUILD/$pkg" --prefix "$HOST" \
      --buildtype release --wrap-mode nodownload $reconf "$@"
}
host_meson_do() { # host_meson_do <pkg>
  local pkg="$1"
  log_run "$pkg" ninja -C "$BUILD/$pkg" -j "$JOBS" && log_run "$pkg" meson install --no-rebuild -C "$BUILD/$pkg"
}
host_cmake_cfg() { # host_cmake_cfg <pkg> [opts]
  local pkg="$1"; shift
  mkdir -p "$LOGS" "$BUILD/$pkg"
  : > "$LOGS/$pkg.log"
  log_run "$pkg" host_env cmake -S "$(src_of "$pkg")" -B "$BUILD/$pkg" -G Ninja -DCMAKE_INSTALL_PREFIX="$HOST" \
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 "$@"
}
host_cmake_do() { # host_cmake_do <pkg>
  local pkg="$1"
  log_run "$pkg" cmake --build "$BUILD/$pkg" -j "$JOBS" && log_run "$pkg" cmake --install "$BUILD/$pkg"
}

render_templates
