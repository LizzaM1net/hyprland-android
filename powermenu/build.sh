#!/bin/sh
# powermenu — QML-конфиг, собирать нечего; нужна сборка quickshell в стеке:
#   sh scripts/build.sh quickshell   (если Qt без Widgets — сначала qtbase qtshadertools qtdeclarative)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HA="$(cd "$HERE/.." && pwd)"
sh "$HA/scripts/build.sh quickshell"
