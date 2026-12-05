# harfbuzz — шейпинг (pango). Включены glib (hb_glib_*: pango берёт там unicode-функции и таблицу скриптов) и
# freetype (hb-ft). Остальное выключено: subset/raster/vector/gpu (отдельные .so, pango их не использует),
# icu/graphite2/fontations/harfrust/kbts/wasm, утилиты (тянут cairo/chafa/fontconfig), gobject, introspection,
# тесты, доки. C++ → NEEDED libc++_shared.so.
build_harfbuzz() {
  meson_cfg harfbuzz \
      -Dglib=enabled -Dfreetype=enabled -Dgobject=disabled -Dcairo=disabled -Dchafa=disabled -Dpng=disabled \
      -Dzlib=disabled -Dicu=disabled -Dgraphite=disabled -Dgraphite2=disabled -Dfontations=disabled \
      -Dharfrust=disabled -Dkbts=disabled -Dwasm=disabled -Draster=disabled -Dvector=disabled -Dgpu=disabled \
      -Dgpu_demo=disabled -Dsubset=disabled -Dutilities=disabled -Dtests=disabled -Dbenchmark=disabled \
      -Ddocs=disabled -Dintrospection=disabled \
    && meson_do harfbuzz
}
