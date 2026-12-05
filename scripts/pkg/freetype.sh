# freetype — растеризация шрифтов (harfbuzz, cairo, pango). Harfbuzz выключен: он строится позже и сам зависит от freetype.
# PNG + системный zlib включены: системный NotoColorEmoji на Android хранит растр в CBDT/PNG — без libpng FreeType
# не отдаёт эти глифы (эмодзи превращаются в «тофу»). libpng (и zlib.pc для -Dzlib=system) ставит рецепт libpng.
build_freetype() {
  [ -f "$ROOT$PREFIX/lib/pkgconfig/libpng.pc" ] \
    || { . "$HA/scripts/pkg/libpng.sh"; build_libpng || { err "freetype: не собралась зависимость libpng — см. logs/libpng.log"; return 1; }; }
  meson_cfg freetype -Dharfbuzz=disabled -Dbrotli=disabled -Dbzip2=disabled -Dpng=enabled -Dzlib=system \
      -Dtests=disabled -Derror_strings=true \
    && meson_do freetype
}
