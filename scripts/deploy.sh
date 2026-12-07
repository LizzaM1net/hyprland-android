#!/bin/bash
# Собранное (out/root + /data/local/tmp/hypr) → strip → на устройство, с подменой каталога.
#   scripts/deploy.sh            # положить на устройство
#   scripts/deploy.sh --run      # положить и запустить (HYPR_TIMEOUT=45 — аварийный выход)
# Сохраняет home/ (конфиг пользователя) и лог между обновлениями.
set -u
HERE="$(cd "$(dirname "$0")/.." && pwd)"
. "$HERE/scripts/env.sh"
R=/data/local/tmp/hypr
STAGE="$OUT/stage"

[ -x "$BUILD/Hyprland/Hyprland" ] || { err "Hyprland не собран: сначала ./scripts/build.sh"; exit 1; }
[ "$(adb get-state 2>/dev/null)" = "device" ] || { err "устройство не подключено (adb devices)"; exit 1; }

say "deploy: подготовка $STAGE"
rm -rf "$STAGE"; mkdir -p "$STAGE"
rsync -a "$ROOT$PREFIX/" "$STAGE/"
# висячие симлинки (например bin/qs → /data/local/tmp/hypr/bin/quickshell из DESTDIR install):
# adb push их не переносит — выкидываем; относительные lib/*.so.6 остаются
find "$STAGE" -xtype l -delete
install -m 644 "$SYSROOT/usr/lib/aarch64-linux-android/libc++_shared.so" "$STAGE/lib/"
# имена, совпадающие с системными библиотеками Android: наши бинари ссылаются на версионированные имена
# (libinput.so.10, libjpeg.so.62, libpng16.so), а libandroid.so нужна системная libinput.so
rm -f "$STAGE/lib/libinput.so" "$STAGE/lib/libjpeg.so" "$STAGE/lib/libpng.so"
# на устройстве не нужны: заголовки, cmake/pkg-config, man, статические библиотеки
# Бинарь Hyprland берём из каталога сборки: install() кладёт bin/Hyprland и симлинк bin/hyprland, а на
# нечувствительной к регистру ФС это один и тот же файл (симлинк затирает бинарь).
rm -f "$STAGE/bin/Hyprland" "$STAGE/bin/hyprland" # висячий симлинок из install() затирает бинарь
install -m 755 "$BUILD/Hyprland/Hyprland" "$STAGE/bin/Hyprland"
# start-hyprland — отдельный cmake-таргет (подкаталог start/)
if [ -x "$BUILD/Hyprland/start/start-hyprland" ]; then
    install -m 755 "$BUILD/Hyprland/start/start-hyprland" "$STAGE/bin/start-hyprland"
elif [ -x "$BUILD/Hyprland/start-hyprland" ]; then
    install -m 755 "$BUILD/Hyprland/start-hyprland" "$STAGE/bin/start-hyprland"
elif [ -x "$ROOT$PREFIX/bin/start-hyprland" ]; then
    install -m 755 "$ROOT$PREFIX/bin/start-hyprland" "$STAGE/bin/start-hyprland"
else
    err "start-hyprland не собран"
    exit 1
fi
rm -rf "$STAGE/include" "$STAGE/lib/cmake" "$STAGE/lib/pkgconfig" "$STAGE/share/pkgconfig" "$STAGE/share/man" \
       "$STAGE/mkspecs" "$STAGE/doc" "$STAGE/libexec" "$STAGE/modules" "$STAGE/metatypes" "$STAGE/sbom" \
       "$STAGE"/lib/*.a "$STAGE"/lib/*.la "$STAGE"/lib/*.dylib
# Qt host-ish leftovers from a DESTDIR install
rm -f "$STAGE/bin/qmake" "$STAGE/bin/qmake6" "$STAGE/bin/qt-cmake" "$STAGE/bin/qtpaths" "$STAGE/bin/qtpaths6" \
      "$STAGE/bin/qt-cmake-create" "$STAGE/bin/qt-configure-module" 2>/dev/null || true
find "$STAGE" -type f \( -name "*.so" -o -name "*.so.*" -o -path "$STAGE/bin/*" \) ! -name "keywatch" -exec sh -c '"$1" --strip-unneeded "$2" 2>/dev/null || true' _ "$STRIP" {} \;
# лаунчер, аварийный выход, конфиг для телефона
install -m 755 "$HERE/launcher/hyprland.sh" "$HERE/launcher/restore.sh" "$STAGE/"
mkdir -p "$STAGE/bin" "$STAGE/share/hypr"
$CC -O2 -o "$STAGE/bin/keywatch" "$HERE/launcher/keywatch.c"
install -m 644 "$HERE/conf/hyprland-phone.lua" "$STAGE/share/hypr/"
install -m 644 "$HERE/conf/hyprpaper.conf" "$STAGE/share/hypr/"
install -m 644 "$HERE/conf/wallpaper.jpg" "$STAGE/share/hypr/"
du -sh "$STAGE" | cut -f1 | sed 's/^/deploy: размер /'

say "deploy: передача на устройство"
adb shell "su -c 'rm -rf $R.new $R.old'" >/dev/null
adb push "$STAGE" "$R.new" >/dev/null || { err "adb push не удался"; exit 1; }
# adb push каталога: содержимое могло попасть в $R.new/stage — исправляем
adb shell "su -c '[ -d $R.new/stage ] && mv $R.new/stage/* $R.new/ && rmdir $R.new/stage; chmod -R a+rX $R.new; chmod 755 $R.new/bin/* $R.new/*.sh'"
# home/лог + клиенты, которые кладут */deploy.sh (сам compositor stage их не содержит)
adb shell "su -c 'if [ -d $R ]; then
  [ -d $R/home ] && mv $R/home $R.new/home
  [ -f $R/hyprland.log ] && mv $R/hyprland.log $R.new/hyprland.log
  [ -d $R/powermenu ] && mv $R/powermenu $R.new/powermenu
  [ -d $R/statusbar ] && mv $R/statusbar $R.new/statusbar
  [ -d $R/vsync ] && mv $R/vsync $R.new/vsync
  if [ -d $R/lib/wsegl ] && [ ! -d $R.new/lib/wsegl ]; then mkdir -p $R.new/lib; mv $R/lib/wsegl $R.new/lib/wsegl; fi
  mv $R $R.old
fi; mv $R.new $R; rm -rf $R.old $R/qt; ls $R'"
say "deploy: готово. Запуск:"
echo "  adb shell \"su -c 'setsid sh $R/hyprland.sh </dev/null >/dev/null 2>&1 &'\""
echo "  adb shell \"su -c 'env HYPR_TIMEOUT=45 setsid sh $R/hyprland.sh </dev/null >/dev/null 2>&1 &'\"   # аварийный выход через 45 с"
if [ "${1:-}" = "--run" ]; then
  adb shell "su -c 'env HYPR_TIMEOUT=${HYPR_TIMEOUT:-45} setsid sh $R/hyprland.sh </dev/null >/dev/null 2>&1 &'"
  say "запущено (HYPR_TIMEOUT=${HYPR_TIMEOUT:-45}); лог: adb shell \"su -c 'tail -n 60 $R/hyprland.log'\""
fi
