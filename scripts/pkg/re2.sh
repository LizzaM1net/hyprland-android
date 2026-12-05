# re2 — регулярные выражения для правил окон (Hyprland). Нужен abseil.
build_re2() {
  cmake_cfg re2 -DBUILD_SHARED_LIBS=ON -DRE2_BUILD_TESTING=OFF -DRE2_TEST=OFF -DRE2_BENCHMARK=OFF -DRE2_USE_ICU=OFF \
    && cmake_do re2
}
