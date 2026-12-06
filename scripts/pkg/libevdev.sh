# libevdev — обработка evdev-событий (нужен libinput). Только библиотека: без tools/tests/doxygen.
# -lrt закрывает заглушка librt.a из stubs (в ORDER stubs идёт раньше).
build_libevdev() {
  [ -f "$ROOT$PREFIX/lib/librt.a" ] \
    || { . "$HA/scripts/pkg/stubs.sh"; build_stubs || { err "libevdev: не собрались stubs (librt.a)"; return 1; }; }
  meson_cfg libevdev -Dtests=disabled -Dtools=disabled -Ddocumentation=disabled -Dcoverity=false \
    && meson_do libevdev
}
