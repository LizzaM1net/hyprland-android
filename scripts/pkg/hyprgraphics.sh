# hyprgraphics — загрузка изображений (обои, скриншоты) и утилиты cairo/pango.
# Патч: без librsvg (SVG) и libmagic (тип файла — по сигнатуре).
build_hyprgraphics() {
  cmake_cfg hyprgraphics && cmake_do hyprgraphics
}
