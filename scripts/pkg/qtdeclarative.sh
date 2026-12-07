# qtdeclarative — Qml/Quick/Layouts/Controls. Ставится в тот же префикс, что qtbase.
build_qtdeclarative() {
  [ -f "$SRC/qtdeclarative/CMakeLists.txt" ] || { err "нет src/qtdeclarative — sh fetch2.sh"; return 1; }
  [ -f "$ROOT$PREFIX/lib/cmake/Qt6ShaderTools/Qt6ShaderToolsConfig.cmake" ] \
    || { . "$HA/scripts/pkg/qtshadertools.sh"; build_qtshadertools || return 1; }
  if [ ! -f "$BUILD/qtdeclarative/build.ninja" ]; then
    rm -rf "$BUILD/qtdeclarative"
    qt_module_cfg qtdeclarative \
        -DFEATURE_qml_debug=ON \
        -DQT_ADDITIONAL_HOST_PACKAGES_PREFIX_PATH="$HOST" \
        -DQT_ADDITIONAL_PACKAGES_PREFIX_PATH="$HOST" \
      || return 1
  fi
  cmake_do qtdeclarative
}
