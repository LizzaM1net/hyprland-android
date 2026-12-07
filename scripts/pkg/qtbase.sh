# qtbase 6.10.3 — Linux cmake-личность, линковка bionic (NDK aarch64).
# Префикс тот же, что у стека: out/root$PREFIX. Хост-инструменты — QT_HOST_PATH (macos Qt).
qt_apply_tree_patch() { # qt_apply_tree_patch <src-dir> <patch-file>
  local dir="$1" patch="$2"
  [ -f "$patch" ] || return 0
  if patch -d "$dir" -p1 --dry-run -R < "$patch" >/dev/null 2>&1; then
    return 0
  fi
  patch -d "$dir" -p1 --forward --reject-file=- < "$patch" >/dev/null
}

build_qtbase() {
  [ -f "$SRC/qtbase/CMakeLists.txt" ] || { err "нет src/qtbase — sh fetch2.sh"; return 1; }
  [ -f "$ROOT$PREFIX/lib/libEGLws.so" ] \
    || { . "$HA/scripts/pkg/ws-egl.sh"; build_ws_egl || { err "qtbase: нет ws-egl"; return 1; }; }
  [ -x "$QT_HOST/libexec/moc" ] || [ -x "$QT_HOST/libexec/qtpaths" ] \
    || { err "qtbase: QT_HOST_PATH=$QT_HOST не похож на Qt $QT_VER macos"; return 1; }

  qt_apply_tree_patch "$SRC/qtbase" "$HA/scripts/patches/qtbase-unix-on-android.patch" || return 1
  # eglws: дерево уже с патчем; scripts/patches/qtbase-wayland-egl-eglws.patch — справка (BSD patch капризен)

  # Переконфигурация идемпотентна: без неё FEATURE_libudev остаётся ON из старого кэша
  # (INPUT_libudev=no не мапится — qt_feature libudev смотрит только CONDITION).
  qt_cmake_cfg qtbase \
      -DFEATURE_pkg_config=ON \
      -DINPUT_opengl=es2 \
      -DFEATURE_vulkan=ON \
      -DFEATURE_widgets=ON \
      -DFEATURE_forkfd_pidfd=OFF \   # bionic: vfork-child QProcess падает (FailedToStart), обычный fork — ок
      -DFEATURE_dbus=OFF \
      -DFEATURE_testlib=OFF \
      -DFEATURE_sql=OFF \
      -DFEATURE_printsupport=OFF \
      -DFEATURE_eglfs=OFF \
      -DFEATURE_linuxfb=OFF \
      -DFEATURE_vnc=OFF \
      -DFEATURE_vkkhrdisplay=OFF \
      -DFEATURE_xcb=OFF \
      -DFEATURE_wayland_server=OFF \
      -DFEATURE_gbm=OFF \
      -DFEATURE_kms=OFF \
      -DFEATURE_libinput=OFF \
      -DFEATURE_libudev=OFF \
      -DFEATURE_evdev=OFF \
      -DFEATURE_glib=OFF \
      -DFEATURE_linkat=OFF \
      -DINPUT_libudev=no \
      -DINPUT_libb2=no \
      -DINPUT_brotli=no \
      -DFEATURE_fontconfig=ON \
      -DINPUT_freetype=system \
      -DINPUT_harfbuzz=system \
      -DINPUT_libpng=system \
      -DINPUT_libjpeg=system \
      -DINPUT_pcre=system \
      -DFEATURE_xkbcommon=ON \
      -DEGLWS_LIBRARY="$BUILD/ws-egl/libEGLws.so" \
      -DWaylandScanner_EXECUTABLE="$HOST/bin/wayland-scanner" \
      -DQT_FIND_ALL_PACKAGES_ALWAYS=ON \
    || return 1
  cmake_do qtbase
}
