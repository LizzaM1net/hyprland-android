# libevdev — обработка evdev-событий (нужен libinput). Только библиотека: без tools/tests/doxygen.
build_libevdev() {
  meson_cfg libevdev -Dtests=disabled -Dtools=disabled -Ddocumentation=disabled -Dcoverity=false \
    && meson_do libevdev
}
