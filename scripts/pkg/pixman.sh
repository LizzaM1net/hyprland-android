# pixman — программная растеризация (нужен cairo, hyprutils, hyprgraphics)
build_pixman() {
  meson_cfg pixman -Dopenmp=disabled -Dlibpng=disabled -Dgtk=disabled -Dtests=disabled -Ddemos=disabled \
    && meson_do pixman
}
