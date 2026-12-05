# cairo — 2D-рендеринг (заголовки групп, уведомления, курсоры, скриншоты в Hyprland).
# Шрифты: freetype + fontconfig + glib (pango). Без X11/quartz/тестов/утилит.
build_cairo() {
  [ -f "$ROOT$PREFIX/lib/pkgconfig/libpng.pc" ] \
    || { . "$HA/scripts/pkg/libpng.sh"; build_libpng || return 1; }
  meson_cfg cairo -Dfontconfig=enabled -Dfreetype=enabled -Dglib=enabled -Dpng=enabled -Dzlib=enabled -Dtee=enabled \
      -Ddwrite=disabled -Dquartz=disabled -Dxcb=disabled -Dxlib=disabled -Dxlib-xcb=disabled -Dlzo=disabled \
      -Dgtk2-utils=disabled -Dspectre=disabled -Dsymbol-lookup=disabled -Dtests=disabled -Dgtk_doc=false \
    && meson_do cairo
}
