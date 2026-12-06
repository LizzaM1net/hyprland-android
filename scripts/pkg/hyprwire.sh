# hyprwire — IPC-библиотека для цели. Сканер на цель не собираем (хостовый hyprwire-scanner).
build_hyprwire() {
  cmake_cfg hyprwire -DBUILD_TESTING=OFF && cmake_do hyprwire
}
