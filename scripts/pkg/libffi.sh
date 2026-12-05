# libffi — нужен GObject (GLib) и wayland-server (маршалинг wl_closure). Только autotools.
build_libffi() {
  if [ ! -x "$SRC/libffi/configure" ]; then
    ( cd "$SRC/libffi" && PATH="/opt/homebrew/opt/libtool/bin:$PATH" ./autogen.sh ) > "$LOGS/libffi-autogen.log" 2>&1 \
      || { log_run libffi-autogen cat "$LOGS/libffi-autogen.log"; return 1; }
  fi
  at_cfg libffi --disable-docs --disable-multi-os-directory --enable-shared \
    && at_do libffi
}
