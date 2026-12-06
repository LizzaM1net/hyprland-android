# hyprpaper — обои (layer-shell клиент hyprtoolkit). Патч: без libmagic/OpenGL; тип файла по сигнатуре.
# -lrt/-lpthread закрывают заглушки из stubs.
build_hyprpaper() {
  cmake_cfg hyprpaper -Dhyprwayland-scanner_DIR="$HOST/lib/cmake/hyprwayland-scanner" \
    && cmake_do hyprpaper
}
