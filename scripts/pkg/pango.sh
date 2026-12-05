# pango — текстовый рендеринг (Hyprland: pangocairo). Без Xft/Thai/sysprof/тестов/примеров.
build_pango() {
  meson_cfg pango -Dcairo=enabled -Dfontconfig=enabled -Dfreetype=enabled \
      -Dxft=disabled -Dlibthai=disabled -Dsysprof=disabled -Dintrospection=disabled -Ddocumentation=false \
      -Dman-pages=false -Dbuild-testsuite=false -Dbuild-examples=false \
    && meson_do pango
}
