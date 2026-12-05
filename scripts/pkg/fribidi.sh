# fribidi — двунаправленный текст (BiDi), нужен pango
build_fribidi() {
  meson_cfg fribidi -Ddeprecated=false -Ddocs=false -Dbin=false -Dtests=false && meson_do fribidi
}
