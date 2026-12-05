# Hyprland — сам композитор. Патчи: бэкенд ANDROID в списке реализаций, EGL через EGL_DEFAULT_DISPLAY.
# Без XWayland/systemd/uwsm. hyprwayland-scanner (хостовый) — из out/host.
build_Hyprland() {
  cmake_cfg Hyprland -DNO_XWAYLAND=ON -DNO_SYSTEMD=ON -DNO_UWSM=ON -DNO_HYPRPM=ON \
      -Dhyprwayland-scanner_DIR="$HOST/lib/cmake/hyprwayland-scanner" -DCMAKE_INSTALL_DATAROOTDIR=share \
    && cmake_do Hyprland
}
