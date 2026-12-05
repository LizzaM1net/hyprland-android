# lcms2 — управление цветом (Hyprland: цветовые профили). Только autotools.
build_lcms2() {
  athost=aarch64-linux-android at_cfg lcms2 && at_do lcms2
}
