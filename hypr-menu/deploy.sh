#!/bin/sh
# Деплой hypr-menu на устройство: бинарь + QML + обёртка + шрифты + qt-библиотеки (qtbase-wayland сборки).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HA="$(dirname "$HERE")"
QT_OFFICIAL="${QT:-$HOME/Development/Qt/6.10.3/android_arm64_v8a}"
QT_WAYLAND="$HA/out/qt-android-wayland"
NDK_LIB="$HOME/Development/sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/darwin-x86_64/sysroot/usr/lib/aarch64-linux-android"
R=/data/local/tmp/hypr

[ -x "$HERE/build/hypr-menu" ] || { echo "не собран: sh hypr-menu/build.sh"; exit 1; }

adb shell "su -c 'mkdir -p $R/menu/fonts $R/qt/lib $R/qt/plugins/platforms'"

# WaylandClient + wayland QPA/shell/shm (Gui/Quick берём из qmlshell — там vulkan-ABI совпадает с Quick)
adb push "$QT_WAYLAND/lib/"libQt6*_arm64-v8a.so "$R/qt/lib/" >/dev/null
for plug in platforms wayland-shell-integration wayland-graphics-integration-client wayland-decoration-client; do
  [ -d "$QT_WAYLAND/plugins/$plug" ] || continue
  adb shell "su -c 'mkdir -p $R/qt/plugins/$plug'"
  adb push "$QT_WAYLAND/plugins/$plug/." "$R/qt/plugins/$plug/" >/dev/null
done

# hyprheadless QPA (GPU-путь) — к платформенным плагинам
adb push "$HERE/build/libplugins_platforms_hyprheadless_arm64-v8a.so" "$R/qt/plugins/platforms/" >/dev/null

# пребилд-модули QML (QtQml/QtQuick) уже на устройстве в /data/local/tmp/qmlshell — переиспользуем

# vulkan-ABI заглушка для пребилда Quick (наш Gui собран без vulkan)
STUB="$HERE/build/libqt-vulkan-abi-stub.so"
[ -f "$STUB" ] || STUB="$HERE/build/libqt-vulkan-abi-stub_arm64-v8a.so"
adb push "$STUB" "$R/qt/lib/libqt-vulkan-abi-stub.so" >/dev/null

# приложение + QML + обёртка + шрифты (Roboto для кириллицы + NotoColorEmoji для иконок)
adb push "$HERE/build/hypr-menu" "$R/menu/hypr-menu" >/dev/null
adb push "$HERE/build/hypr-menu-sw" "$R/menu/hypr-menu-sw" >/dev/null
adb push "$HERE/build/hypr-menu-egl" "$R/menu/hypr-menu-egl" >/dev/null
# ws-egl шим (либEGLws + ws-модуль) — из build/ws-egl
adb shell "su -c 'mkdir -p $R/lib/wsegl'"
adb push "$(dirname "$HERE")/build/ws-egl/libEGLws.so" "$(dirname "$HERE")/build/ws-egl/eglplatform_wayland.so" "$R/lib/wsegl/" >/dev/null
adb push "$HERE/main.qml" "$HERE/menu.sh" "$R/menu/" >/dev/null
adb push "$QT_OFFICIAL/plugins/imageformats/." "$R/qt/plugins/imageformats/" >/dev/null 2>&1 || true
adb shell "su -c 'cp /system/fonts/Roboto-Regular.ttf $R/menu/fonts/ 2>/dev/null; cp /system/fonts/NotoColorEmoji.ttf $R/menu/fonts/ 2>/dev/null; chmod -R a+rX $R/qt $R/menu $R/lib/wsegl; chmod 755 $R/menu/hypr-menu $R/menu/hypr-menu-sw $R/menu/hypr-menu-egl $R/menu/menu.sh'"
echo "deployed to $R/menu (+ qt libs to $R/qt)"
