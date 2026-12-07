# qtshadertools — target lib + host qsb (macos Qt $QT_HOST его не содержит).
# Host cmake без QT_HOST_PATH: иначе QT_WILL_BUILD_TOOLS=OFF и не ставится Qt6ShaderToolsTools.
build_qtshadertools() {
  [ -f "$SRC/qtshadertools/CMakeLists.txt" ] || { err "нет src/qtshadertools — sh fetch2.sh"; return 1; }
  [ -f "$ROOT$PREFIX/lib/cmake/Qt6/Qt6Config.cmake" ] \
    || { . "$HA/scripts/pkg/qtbase.sh"; build_qtbase || return 1; }

  if [ ! -x "$HOST/bin/qsb" ] \
     || [ ! -f "$HOST/lib/cmake/Qt6ShaderToolsTools/Qt6ShaderToolsToolsConfig.cmake" ]; then
    rm -rf "$BUILD/qtshadertools-host"
    mkdir -p "$LOGS" "$BUILD/qtshadertools-host"
    : > "$LOGS/qtshadertools-host.log"
    log_run qtshadertools-host host_env cmake -S "$SRC/qtshadertools" -B "$BUILD/qtshadertools-host" -G Ninja \
        -DCMAKE_INSTALL_PREFIX="$HOST" \
        -DCMAKE_PREFIX_PATH="$QT_HOST" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_OSX_ARCHITECTURES=arm64 \
        -DCMAKE_INSTALL_RPATH="$QT_HOST/lib" \
        -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON \
        -DQT_NO_APPLE_SDK_MAX_VERSION_CHECK=ON \
        -DQT_BUILD_EXAMPLES=FALSE -DQT_BUILD_TESTS=FALSE \
      && log_run qtshadertools-host cmake --build "$BUILD/qtshadertools-host" -j "$JOBS" \
      && log_run qtshadertools-host cmake --install "$BUILD/qtshadertools-host" \
      || return 1
  fi
  # qsb/@rpath: QtGui/QtCore живут в macos Qt, QtShaderTools — в $HOST/lib.
  if command -v install_name_tool >/dev/null; then
    install_name_tool -add_rpath "$QT_HOST/lib" "$HOST/bin/qsb" 2>/dev/null || true
    install_name_tool -add_rpath "$QT_HOST/lib" \
      "$HOST/lib/QtShaderTools.framework/QtShaderTools" 2>/dev/null || true
  fi

  if [ ! -f "$BUILD/qtshadertools/build.ninja" ]; then
    rm -rf "$BUILD/qtshadertools"
    qt_module_cfg qtshadertools \
        -DQT_ADDITIONAL_HOST_PACKAGES_PREFIX_PATH="$HOST" \
        -DQT_ADDITIONAL_PACKAGES_PREFIX_PATH="$HOST" \
      || return 1
  fi
  cmake_do qtshadertools
}
