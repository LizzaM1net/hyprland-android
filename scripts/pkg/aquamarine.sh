# aquamarine — бэкенд-слой композитора. На Android свой бэкенд (src/backend/android, AQUAMARINE_ANDROID):
# KMS vs-drm + libinput path-бэкенд + аллокатор AHardwareBuffer; DRM/udev/libseat/GBM-бэкенды не собираются.
build_aquamarine() {
  cmake_cfg aquamarine -DAQUAMARINE_ANDROID=ON -Dhyprwayland-scanner_DIR="$HOST/lib/cmake/hyprwayland-scanner" \
    && cmake_do aquamarine
}
