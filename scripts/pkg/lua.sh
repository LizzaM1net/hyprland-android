# lua — Lua 5.5 (конфиг Hyprland, плагины). Makefile не годится для кросс-сборки: собираем вручную
# liblua.so.5.5 (+ интерпретатор lua из onelua.c). LUA_ROOT не трогаем: конфиг грузится по абсолютному пути.
build_lua() {
  local B="$BUILD/lua" R="$ROOT$PREFIX" f
  rm -rf "$B"; mkdir -p "$B" "$R/lib/pkgconfig" "$R/include" "$R/bin"; : > "$LOGS/lua.log"
  local srcs=()
  for f in "$SRC/lua/"*.c; do case "$f" in */lua.c|*/onelua.c) ;; *) srcs+=("$f") ;; esac; done
  log_run lua $CC "${srcs[@]}" -shared -fPIC -O2 -g -DLUA_USE_LINUX -Wl,-soname,liblua.so.5.5 -o "$B/liblua.so.5.5" -lm -ldl \
    && log_run lua $CC "$SRC/lua/onelua.c" -O2 -g -DLUA_USE_LINUX -o "$B/lua" -lm -ldl || return 1
  install -m 755 "$B/liblua.so.5.5" "$R/lib/" && ln -sf liblua.so.5.5 "$R/lib/liblua.so" || return 1
  install -m 755 "$B/lua" "$R/bin/" || return 1
  install -m 644 "$SRC/lua/lua.h" "$SRC/lua/luaconf.h" "$SRC/lua/lualib.h" "$SRC/lua/lauxlib.h" "$SCRIPTS/stubs/lua/lua.hpp" "$R/include/" || return 1
  local n; for n in lua55 lua5.5 lua-55 lua-5.5; do
    printf 'prefix=%s\nexec_prefix=${prefix}\nlibdir=${exec_prefix}/lib\nincludedir=${prefix}/include\n\nName: %s\nDescription: Lua 5.5 for Android\nVersion: 5.5\nLibs: -L${libdir} -llua\nLibs.private: -lm -ldl\nCflags: -I${includedir}\n' \
      "$PREFIX" "$n" > "$R/lib/pkgconfig/$n.pc" || return 1
  done
}
