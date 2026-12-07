# ws-egl — EGL_PLATFORM_WAYLAND поверх вендорного EGL (AHardwareBuffer → dmabuf).
# Собирается android-тулчейном (nativewindow); ставится в префикс рядом с Qt.
build_ws_egl() {
  [ -f "$HA/ws-egl/CMakeLists.txt" ] || { err "нет ws-egl/"; return 1; }
  [ -x "$HOST/bin/wayland-scanner" ] || { err "ws-egl: нет host wayland-scanner"; return 1; }
  mkdir -p "$LOGS" "$BUILD/ws-egl"
  : > "$LOGS/ws-egl.log"
  log_run ws-egl cmake -S "$HA/ws-egl" -B "$BUILD/ws-egl" -G Ninja \
      --toolchain "$BUILD/toolchain.cmake" \
      -DCMAKE_BUILD_TYPE=Release \
    && log_run ws-egl cmake --build "$BUILD/ws-egl" -j "$JOBS" || return 1
  mkdir -p "$ROOT$PREFIX/lib/wsegl"
  install -m 755 "$BUILD/ws-egl/libEGLws.so" "$ROOT$PREFIX/lib/libEGLws.so"
  install -m 755 "$BUILD/ws-egl/eglplatform_wayland.so" "$ROOT$PREFIX/lib/wsegl/eglplatform_wayland.so"
  # копия рядом с модулем: HYBRIS_EGLPLATFORM_DIR=$PREFIX/lib/wsegl, DT_NEEDED ищет libEGLws.so
  ln -sfn ../libEGLws.so "$ROOT$PREFIX/lib/wsegl/libEGLws.so"
  return 0
}
