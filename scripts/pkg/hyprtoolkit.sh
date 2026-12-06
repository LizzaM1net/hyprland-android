# hyprtoolkit — Wayland-native GUI toolkit (GLES3). Патч: EGL_DEFAULT_DISPLAY + AHardwareBuffer-аллокатор.
build_hyprtoolkit() {
  cmake_cfg hyprtoolkit -DBUILD_TESTING=OFF \
      -Dhyprwayland-scanner_DIR="$HOST/lib/cmake/hyprwayland-scanner" \
    && cmake_do hyprtoolkit
}
