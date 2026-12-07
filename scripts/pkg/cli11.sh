# cli11 — header-only парсер аргументов командной строки (нужен quickshell CLI).
build_cli11() {
  [ -f "$SRC/cli11/CMakeLists.txt" ] || { err "нет src/cli11 — sh fetch2.sh"; return 1; }
  cmake_cfg cli11 \
      -DCLI11_BUILD_EXAMPLES=OFF \
      -DCLI11_BUILD_TESTS=OFF \
      -DCLI11_BUILD_DOCS=OFF \
      -DCLI11_PRECOMPILED=OFF \
      -DCLI11_INSTALL=ON \
    || return 1
  cmake_do cli11
}
