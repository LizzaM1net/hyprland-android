#!/bin/bash
# Сборка стека Hyprland под Android (bionic, NDK). Использование:
#   scripts/build.sh              # всё по порядку
#   scripts/build.sh p1 p2 ...    # отдельные пакеты; рецепт — scripts/pkg/<имя>.sh, функция build_<имя>
#   scripts/build.sh -l           # список пакетов
# Переменные: JOBS=8, API=35, FORCE… — см. scripts/env.sh. Логи: logs/<pkg>.log
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/env.sh"

# Порядок сборки «всего» (зависимости → Hyprland).
ORDER="${ORDER:-expat pcre2 libffi wayland-host wayland wayland-protocols pixman
        libdrm stubs libevdev libinput libdisplay-info libliftoff libxkbcommon xkeyboard-config
        glib freetype harfbuzz fontconfig fribidi cairo pango
        libpng libjpeg-turbo libwebp libzip lcms2
        hyprutils hyprlang hyprwayland-scanner hyprwire-scanner hyprland-protocols
        glslang abseil re2 muparser lua tomlplusplus glaze
        hyprcursor hyprgraphics aquamarine Hyprland
        iniparser hyprtoolkit hyprland-guiutils hyprwire hyprpaper
        ws-egl qtbase qtshadertools qtdeclarative cli11 quickshell}"
targets=("$@")
[ ${#targets[@]} -eq 0 ] && targets=($ORDER)

if [ "${targets[0]}" = "-l" ]; then
  echo "рецепты: $(ls "$HERE/pkg" | sed 's/\.sh$//' | tr '\n' ' ')"
  echo "порядок: $ORDER"
  exit 0
fi

rc=0
for t in "${targets[@]}"; do
  fn="build_$(printf '%s' "$t" | tr '-' '_')"
  if [ ! -f "$HERE/pkg/$t.sh" ]; then err "нет рецепта: scripts/pkg/$t.sh"; rc=1; break; fi
  # shellcheck disable=SC1090
  . "$HERE/pkg/$t.sh"
  if ! type "$fn" >/dev/null 2>&1; then err "в pkg/$t.sh нет функции $fn"; rc=1; break; fi
  say "[$t] $(date +%H:%M:%S)"
  t0=$(date +%s)
  if "$fn"; then
    printf '    ok   %s  (%ss)\n' "$t" "$(( $(date +%s) - t0 ))"
  else
    err "[$t] сборка не удалась, последние ошибки:"
    show_errors "$t" 15 | sed 's/^/    /'
    rc=1
    break
  fi
done
exit $rc
