# hyprcursor — темы курсоров (.hyprcursor / Xcursor). Патч: без librsvg (Rust) — SVG-курсоры не поддерживаются.
build_hyprcursor() {
  cmake_cfg hyprcursor && cmake_do hyprcursor
}
