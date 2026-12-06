# hyprpaper — обои (layer-shell клиент hyprtoolkit). Патч: без libmagic/pthread/rt, тип файла по сигнатуре.
build_hyprpaper() {
  cmake_cfg hyprpaper -Dhyprwayland-scanner_DIR="$HOST/lib/cmake/hyprwayland-scanner" \
    && cmake_do hyprpaper
}
