# libdisplay-info — разбор EDID (нужен aquamarine). Для сборки нужен pnp.ids (имена производителей PNP):
# на Mac его нет, качаем фиксированную версию hwdata и отдаём через .pc в нашем префиксе.
HWDATA_VER="v0.390"
build_libdisplay_info() {
  local f="$SRC/hwdata/pnp.ids" R="$ROOT$PREFIX"
  if [ ! -s "$f" ]; then
    mkdir -p "$SRC/hwdata"
    curl -fsSL "https://raw.githubusercontent.com/vcrhonek/hwdata/$HWDATA_VER/pnp.ids" -o "$f" || { err "не скачался pnp.ids"; return 1; }
  fi
  mkdir -p "$R/share/hwdata" "$R/lib/pkgconfig"
  cp "$f" "$R/share/hwdata/pnp.ids"
  printf 'prefix=%s\n\nName: hwdata\nDescription: Hardware identification and configuration data (pnp.ids only)\nVersion: %s\npkgdatadir=${prefix}/share/hwdata\n' \
    "$PREFIX" "${HWDATA_VER#v}" > "$R/lib/pkgconfig/hwdata.pc"
  meson_cfg libdisplay-info -Dwerror=false && meson_do libdisplay-info
}
