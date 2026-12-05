# libpng — PNG (cairo: Hyprland вызывает cairo_image_surface_create_from_png; freetype: цветные CBDT-глифы
# эмодзи — Android'овский NotoColorEmoji; harfbuzz — утилиты, выключены).
# zlib берём из sysroot NDK (libz.so + zlib.h, .pc у него нет): рецепт пишет в префикс zlib.pc-заглушку
# (только -lz — заголовок и библиотеку clang берёт из sysroot сам); её находят meson-пакеты через
# dependency('zlib') (glib, freetype, cairo, harfbuzz), а libpng.pc имеет Requires.private: zlib.
build_libpng() {
  local pc_dir="$ROOT$PREFIX/lib/pkgconfig" zver
  mkdir -p "$pc_dir"
  zver="$(sed -n 's/^#define ZLIB_VERSION *"\(.*\)"/\1/p' "$SYSROOT/usr/include/zlib.h")"
  [ -n "$zver" ] || { err "libpng: не нашёл ZLIB_VERSION в $SYSROOT/usr/include/zlib.h"; return 1; }
  if [ ! -f "$pc_dir/zlib.pc" ]; then
    say "zlib.pc (sysroot NDK, libz.so $zver) → $pc_dir"
    printf '# zlib from the NDK sysroot: no upstream .pc; zlib.h and libz.so are on the default clang search path.\nprefix=%s\n\nName: zlib\nDescription: zlib compression library (NDK sysroot libz.so)\nVersion: %s\nLibs: -lz\nCflags:\n' \
      "$PREFIX" "$zver" > "$pc_dir/zlib.pc"
  fi
  cmake_cfg libpng -DPNG_SHARED=ON -DPNG_STATIC=OFF -DPNG_TESTS=OFF -DPNG_TOOLS=OFF -DPNG_EXECUTABLES=OFF \
      -DPNG_EXAMPLES=OFF -DPNG_ARM_NEON=on -DPNG_DEBUG=OFF \
    && cmake_do libpng
}
