# libxkbcommon — раскладки клавиатуры (xkb). Данные xkeyboard-config ищутся в префиксе на устройстве.
# Нужны bison >= 3 и flex новее системных: brew install bison flex (keg-only, добавляем в PATH).
build_libxkbcommon() {
  local oldpath="$PATH" rc=0
  PATH="/opt/homebrew/opt/bison/bin:/opt/homebrew/opt/flex/bin:$PATH"
  meson_cfg libxkbcommon -Dxkb-config-root="$PREFIX/share/xkeyboard-config-2" -Denable-tools=false -Denable-x11=false \
      -Denable-docs=false -Denable-cool-uris=false -Denable-wayland=false -Denable-xkbregistry=false -Denable-bash-completion=false \
    && meson_do libxkbcommon || rc=$?
  PATH="$oldpath"
  return $rc
}
