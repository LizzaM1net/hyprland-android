#!/bin/sh
# Загрузка исходников фиксированных релизов в ./src (однократно).
set -e
S="$(cd "$(dirname "$0")" && pwd)/src"
mkdir -p "$S"; cd "$S"
gh() { [ -d "$1" ] || git clone -q --depth 1 --branch "$3" "https://github.com/$2" "$1"; }
gl() { [ -d "$1" ] || git clone -q --depth 1 --branch "$3" "https://gitlab.freedesktop.org/$2" "$1"; }
# hyprwm
gh Hyprland        hyprwm/Hyprland            v0.57.2
gh aquamarine      hyprwm/aquamarine          v0.16.0
gh hyprutils       hyprwm/hyprutils           v0.14.4
gh hyprlang        hyprwm/hyprlang            v0.6.8
gh hyprgraphics    hyprwm/hyprgraphics        v0.7.0
gh hyprcursor      hyprwm/hyprcursor          v0.1.14
gh hyprland-protocols hyprwm/hyprland-protocols v0.8.0
gh hyprwayland-scanner hyprwm/hyprwayland-scanner v0.4.6
gh hyprtoolkit     hyprwm/hyprtoolkit         v0.7.0
gh hyprland-guiutils hyprwm/hyprland-guiutils  v0.2.2
gh hyprwire        hyprwm/hyprwire            v0.3.1
gh hyprpaper       hyprwm/hyprpaper           v0.8.5
# wayland
gh wayland         wayland-mirror/wayland     1.26.0
gh wayland-protocols wayland-mirror/wayland-protocols 1.50
# прочее
gh libxkbcommon    xkbcommon/libxkbcommon     xkbcommon-1.13.2
gl xkeyboard-config xkeyboard-config/xkeyboard-config xkeyboard-config-2.49
gl libdrm          mesa/libdrm                libdrm-2.4.131
gl libinput        libinput/libinput          1.32.0
gl libevdev        libevdev/libevdev          libevdev-1.14.0
# seatd не в ORDER (aquamarine Android без libseat); клон только если собираете вручную.
gh seatd           sr.ht? 2>/dev/null || true
[ -d seatd ] || git clone -q --depth 1 --branch 0.9.3 "https://git.sr.ht/~kennylevinsen/seatd" seatd
gl libdisplay-info emersion/libdisplay-info  0.4.0
gl libliftoff      emersion/libliftoff        0.5.0
# header-only / инструменты
gh tomlplusplus    marzer/tomlplusplus        v3.5.1
gh glm             g-truc/glm                 1.0.1
gh spdlog          gabime/spdlog              1.17.0
gh glaze           stephenberry/glaze         v9.1.0
