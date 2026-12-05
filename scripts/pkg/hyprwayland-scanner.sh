# hyprwayland-scanner — ХОСТОВЫЙ генератор C++-кода Wayland-протоколов (нужен aquamarine и Hyprland).
# В кросс-сборках подключать через -Dhyprwayland-scanner_DIR=$HOST/lib/cmake/hyprwayland-scanner
build_hyprwayland_scanner() {
  host_cmake_cfg hyprwayland-scanner && host_cmake_do hyprwayland-scanner
}
