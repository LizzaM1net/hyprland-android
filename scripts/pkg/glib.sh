# glib — GLib/GObject/GModule/GIO/girepository под bionic.
#  • zlib: в NDK нет .pc — его (и libpng, нужный дальше freetype/cairo) ставит рецепт libpng; при отсутствии собираем тут.
#  • субпроекты качаем сами по ревизиям из *.wrap (meson'у скачивать нельзя — wrap-mode=nodownload):
#      gvdb — сабмодуль glib (в shallow-клоне пуст); proxy-libintl — на bionic нет libintl, а glib требует его всегда
#      (ENABLE_NLS зашит, ggettext.c включает <libintl.h>); это заглушка (-DSTUB_ONLY), собираем её статически внутрь libglib.
#  • cross-дополнение build/glib.cross.ini: свойства, которые meson при кросс-сборке не проверяет запуском
#    (иначе glib взял бы собственный gnulib-printf вместо нормального bionic'овского).

build_glib() {
  [ -f "$ROOT$PREFIX/lib/pkgconfig/libpng.pc" ] \
    || { . "$HA/scripts/pkg/libpng.sh"; build_libpng || { err "glib: не собралась зависимость libpng (zlib.pc) — см. logs/libpng.log"; return 1; }; }

  # --- субпроекты -------------------------------------------------------------
  local sp="$SRC/glib/subprojects" d rev url hash tmp
  d="$sp/gvdb"
  if [ ! -f "$d/meson.build" ]; then
    rev="$(sed -n 's/^revision *= *//p' "$sp/gvdb.wrap")"
    say "glib: загружаю субпроект gvdb ($rev)"
    rm -rf "$d"
    git init -q "$d" && git -C "$d" remote add origin https://gitlab.gnome.org/GNOME/gvdb.git \
      && git -C "$d" fetch -q --depth 1 origin "$rev" && git -C "$d" checkout -q FETCH_HEAD \
      || { err "glib: не удалось загрузить gvdb"; return 1; }
  fi
  d="$sp/proxy-libintl-0.5"
  if [ ! -f "$d/meson.build" ]; then
    url="$(sed -n 's/^source_url *= *//p' "$sp/proxy-libintl.wrap")"
    hash="$(sed -n 's/^source_hash *= *//p' "$sp/proxy-libintl.wrap")"
    say "glib: загружаю субпроект proxy-libintl ($url)"
    tmp="$(mktemp -d "$BUILD/glib-dl.XXXXXX")"
    curl -fsSL --max-time 180 -o "$tmp/pli.tar.gz" "$url" && echo "$hash  $tmp/pli.tar.gz" | shasum -a 256 -c -q - \
      && tar xzf "$tmp/pli.tar.gz" -C "$sp/"; rc=$?
    rm -rf "$tmp"
    [ $rc -eq 0 ] && [ -f "$d/meson.build" ] || { err "glib: не удалось загрузить proxy-libintl"; return 1; }
  fi

  # --- кросс-дополнение -------------------------------------------------------
  cat > "$BUILD/glib.cross.ini" <<'EOF'
# Дополнение к cross.ini для glib: свойства, которые meson при кросс-сборке не может проверить запуском.
# bionic: printf/snprintf/vsnprintf соответствуют C99 + Unix98 (позиционные аргументы), strlcpy — BSD, /proc/self/cmdline есть.
[properties]
have_c99_vsnprintf = true
have_c99_snprintf = true
have_unix98_printf = true
have_strlcpy = true
have_proc_self_cmdline = true
EOF

  meson_cfg glib --cross-file "$BUILD/glib.cross.ini" \
      -Dtests=false -Dinstalled_tests=false -Dintrospection=disabled -Ddocumentation=false -Dgtk_doc=false \
      -Dman=false -Dman-pages=disabled -Dselinux=disabled -Dlibmount=disabled -Dxattr=false -Dsysprof=disabled \
      -Ddtrace=disabled -Dsystemtap=disabled -Dnls=disabled -Doss_fuzz=disabled -Dlibelf=disabled -Dmultiarch=false \
      -Dproxy-libintl:default_library=static \
    && meson_do glib
}
