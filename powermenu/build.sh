#!/bin/sh
# powermenu — QML-конфиг, собирать нечего; нужна сборка quickshell в стеке.
# Пересобрать только quickshell: sh scripts/build.sh quickshell
# (если Qt без Widgets — сначала: sh scripts/build.sh qtbase qtshadertools qtdeclarative)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HA="$(cd "$HERE/.." && pwd)"
# shellcheck disable=SC1091
. "$HA/scripts/env.sh"

[ -x "$QT_HOST/libexec/moc" ] || { echo "нет host Qt — проверь QT_HOST_PATH"; exit 1; }
sh "$HA/scripts/build.sh quickshell"
