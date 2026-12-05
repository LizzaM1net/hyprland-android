# wayland (host) — нативный wayland-scanner для кросс-сборки wayland-protocols/aquamarine/Hyprland.
# meson ищет его для нативной зависимости через общий pkg-config, поэтому .pc сразу кладём и в целевой префикс.
build_wayland_host() {
  pkgdir=wayland host_meson_cfg wayland-host -Dlibraries=false -Dtests=false -Ddocumentation=false -Ddtd_validation=false \
    && pkgdir=wayland host_meson_do wayland-host || return 1
  # Целевой wayland-scanner.pc: переменная без пути (pkgconf добавляет sysroot к любым путям, а сканнер —
  # хостовый), ищется по PATH. pkgdatadir — под нашим префиксом (wayland.xml кладётся рецептом wayland).
  local ver; ver="$(sed -n 's/^Version: *//p' "$HOST/lib/pkgconfig/wayland-scanner.pc")"
  mkdir -p "$ROOT$PREFIX/lib/pkgconfig"
  printf 'prefix=%s\nwayland_scanner=wayland-scanner\npkgdatadir=${prefix}/share/wayland\n\nName: wayland-scanner\nDescription: Wayland scanner (host tool, looked up via PATH)\nVersion: %s\n' \
    "$PREFIX" "$ver" > "$ROOT$PREFIX/lib/pkgconfig/wayland-scanner.pc"
}
