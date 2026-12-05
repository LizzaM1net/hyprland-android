# xkeyboard-config — данные раскладок клавиатуры (XML), кладутся в share/X11/xkb
build_xkeyboard_config() {
  meson_cfg xkeyboard-config -Dnls=false -Dcompat-rules=false -Dxorg-rules-symlinks=false -Dnon-latin-layouts-list=false \
    && meson_do xkeyboard-config
}
