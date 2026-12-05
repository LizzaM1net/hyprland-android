#!/bin/sh
# Деплой hypr-vsync. Qt/ws-egl те же, что у hypr-menu — кладём рядом, чтобы
# композиторный deploy.sh (он стирает $R) не оставлял нас без плагинов.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HA="$(dirname "$HERE")"
QT_OFFICIAL="${QT:-$HOME/Development/Qt/6.10.3/android_arm64_v8a}"
QT_WAYLAND="$HA/out/qt-android-wayland"
R=/data/local/tmp/hypr

[ -x "$HERE/build/hypr-vsync" ] || { echo "не собран: sh hypr-vsync/build.sh"; exit 1; }

adb shell "su -c 'mkdir -p $R/vsync $R/menu/fonts $R/qt/lib $R/qt/plugins/platforms $R/lib/wsegl'"

adb push "$QT_WAYLAND/lib/"libQt6*_arm64-v8a.so "$R/qt/lib/" >/dev/null
for plug in platforms wayland-shell-integration wayland-graphics-integration-client wayland-decoration-client; do
  [ -d "$QT_WAYLAND/plugins/$plug" ] || continue
  adb shell "su -c 'mkdir -p $R/qt/plugins/$plug'"
  adb push "$QT_WAYLAND/plugins/$plug/." "$R/qt/plugins/$plug/" >/dev/null
done
adb push "$HA/build/ws-egl/libEGLws.so" "$HA/build/ws-egl/eglplatform_wayland.so" "$R/lib/wsegl/" >/dev/null
adb push "$HERE/build/hypr-vsync" "$R/vsync/hypr-vsync" >/dev/null
adb push "$HERE/main.qml" "$HERE/vsync.sh" "$R/vsync/" >/dev/null
adb push "$QT_OFFICIAL/plugins/imageformats/." "$R/qt/plugins/imageformats/" >/dev/null 2>&1 || true
adb shell "su -c 'cp /system/fonts/Roboto-Regular.ttf $R/menu/fonts/ 2>/dev/null; chmod -R a+rX $R/qt $R/vsync $R/lib/wsegl; chmod 755 $R/vsync/hypr-vsync $R/vsync/vsync.sh'"
echo "deployed to $R/vsync"
