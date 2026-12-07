#!/bin/sh
# Остальные исходники: последняя стабильная версия по тегам (однократно в ./src).
S="$(cd "$(dirname "$0")" && pwd)/src"; mkdir -p "$S"; cd "$S"
get() { # get <dir> <url> <tag-regex>
  [ -d "$1" ] && return 0
  tag=$(git ls-remote --tags --refs "$2" 2>/dev/null | sed 's#.*refs/tags/##' | grep -E "$3" | grep -vEi "rc|alpha|beta|pre|dev" | sort -V | tail -1)
  [ -z "$tag" ] && { echo "NO TAG for $1 ($3)"; return 1; }
  git clone -q --depth 1 --branch "$tag" "$2" "$1" 2>&1 | grep -v "redirecting\|not a commit" | tail -1
  printf "%-18s %s\n" "$1" "$tag"
}
get glib        https://gitlab.gnome.org/GNOME/glib                    '^2\.[0-9]+\.[0-9]+$'
get libffi      https://github.com/libffi/libffi                      '^v3\.[0-9]+\.[0-9]+$'
get pcre2       https://github.com/PCRE2Project/pcre2                 '^pcre2-10\.[0-9]+$'
get pixman      https://gitlab.freedesktop.org/pixman/pixman          '^0\.[0-9]+\.[0-9]+$'
get freetype    https://gitlab.freedesktop.org/freetype/freetype      '^VER-2-[0-9]+-[0-9]+$'
get fontconfig  https://gitlab.freedesktop.org/fontconfig/fontconfig  '^2\.[0-9]+\.[0-9]+$'
get harfbuzz    https://github.com/harfbuzz/harfbuzz                  '^[0-9]+\.[0-9]+\.[0-9]+$'
get fribidi     https://github.com/fribidi/fribidi                    '^v1\.[0-9]+\.[0-9]+$'
get cairo       https://gitlab.freedesktop.org/cairo/cairo            '^1\.[0-9]+\.[0-9]+$'
get pango       https://gitlab.gnome.org/GNOME/pango                  '^1\.[0-9]+\.[0-9]+$'
get libpng      https://github.com/pnggroup/libpng                   '^v1\.6\.[0-9]+$'
get libjpeg-turbo https://github.com/libjpeg-turbo/libjpeg-turbo      '^3\.[0-9]+\.[0-9]+$'
get libwebp     https://github.com/webmproject/libwebp                '^v1\.[0-9]+\.[0-9]+$'
get libzip      https://github.com/nih-at/libzip                      '^v1\.[0-9]+\.[0-9]+$'
get lcms2       https://github.com/mm2/Little-CMS                     '^2\.[0-9]+$'
get re2         https://github.com/google/re2                         '^20[0-9]{2}-[0-9]{2}-[0-9]{2}$'
get muparser    https://github.com/beltoforion/muparser               '^v2\.[0-9]+\.[0-9]+$'
get lua         https://github.com/lua/lua                            '^v5\.5\.[0-9]+$'
get glslang     https://github.com/KhronosGroup/glslang               '^1[5-9]\.[0-9]+\.[0-9]+$'
get expat       https://github.com/libexpat/libexpat                 '^R_2_[0-9]+_[0-9]+$'
get libei       https://gitlab.freedesktop.org/libinput/libei         '^1\.[0-9]+\.[0-9]+$'
get libcanberra https://gitlab.freedesktop.org/pulseaudio/libcanberra '^0\.[0-9]+$'
get libXcursor  https://gitlab.freedesktop.org/xorg/lib/libxcursor    '^libXcursor-1\.[0-9]+\.[0-9]+$'
get util-linux  https://github.com/util-linux/util-linux              '^v2\.[0-9]+\.[0-9]+$'
get abseil-cpp   https://github.com/abseil/abseil-cpp            '^20250814\.[0-9]+$'   # зависимость re2
get iniparser    https://gitlab.com/iniparser/iniparser          '^v4\.[0-9]+\.[0-9]+$' # hyprtoolkit (иконки .theme)
get quickshell   https://github.com/outfoxxed/quickshell         '^v0\.[0-9]+\.[0-9]+$' # база оболочки (панели/меню — QML)
get cli11        https://github.com/CLIUtils/CLI11               '^v2\.[0-9]+\.[0-9]+$' # header-only, нужен quickshell
# сабмодули Hyprland (в shallow-клоне пустые): udis86 — disassembler для отладочных отчётов
[ -d "$S/Hyprland/subprojects/udis86/.git" ] || git clone -q --depth 1 https://github.com/canihavesomecoffee/udis86 "$S/Hyprland/subprojects/udis86"

# Qt 6.10.3 (тарболы). qtbase уже может быть распакован с патчами — не трогаем.
QT_VER="${QT_VER:-6.10.3}"
qt_mod() {
  [ -d "$S/$1" ] && return 0
  local tar="$S/${1}-everywhere-src-${QT_VER}.tar.xz"
  local url="https://download.qt.io/official_releases/qt/6.10/${QT_VER}/submodules/${1}-everywhere-src-${QT_VER}.tar.xz"
  if [ ! -f "$tar" ]; then
    echo "fetch $1 $QT_VER ..."
    curl -L --fail -o "$tar" "$url"
  fi
  tar -C "$S" -xf "$tar"
  mv "$S/${1}-everywhere-src-${QT_VER}" "$S/$1"
  echo "$1 $QT_VER"
}
qt_mod qtshadertools
qt_mod qtdeclarative
[ -d "$S/qtbase" ] || qt_mod qtbase
