# wayland (target) — libwayland-server/client/cursor/egl под bionic. Сканнер не строим: берём хостовый.
build_wayland() {
  meson_cfg wayland -Dscanner=false -Dtests=false -Ddocumentation=false -Ddtd_validation=false \
    && meson_do wayland || return 1
  # Данные сканнера (wayland.dtd, wayland-scanner.mk) — как в нативной сборке с scanner=true.
  mkdir -p "$ROOT$PREFIX/share/wayland"
  cp "$SRC/wayland/protocol/wayland.dtd" "$SRC/wayland/wayland-scanner.mk" "$SRC/wayland/protocol/wayland.xml" \
     "$ROOT$PREFIX/share/wayland/" 2>/dev/null
  return 0
}
