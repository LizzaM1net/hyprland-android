# wayland-protocols — XML-протоколы (+ сгенерированные wayland-scanner'ом заголовки)
build_wayland_protocols() {
  meson_cfg wayland-protocols -Dtests=false && meson_do wayland-protocols
}
