# quickshell — база оболочки: QML-конфиги (PanelWindow/Process/IPC) вместо самописных клиентов.
# Линукс-cmake-личность поверх Qt из префикса стека (как qtdeclarative).
# Зависимости: Qt (Gui/Qml/Quick/QuickControls2/Widgets/ShaderTools/Network/WaylandClient —
# см. qtbase.sh: FEATURE_widgets=ON), CLI11, wayland-client, wayland-protocols>=1.41, libdrm;
# хост-тулы: wayland-scanner ($HOST/bin), qtwaylandscanner (host Qt, Qt6WaylandScannerTools).
#
# Включено: WAYLAND (layer-shell, session-lock, toplevel-management) + HYPRLAND
# (IPC, global shortcuts, focus grab, surface extensions) — это и есть API оболочки.
# Выключено: всё, чего нет в стеке или не нужно на Android (X11, I3, dbus-сервисы,
# pipewire, bluetooth, jemalloc, crash-handler).
# Screencopy: только wlr-screencopy — оболочка сама запрашивает кадр экрана.
build_quickshell() {
  [ -f "$SRC/quickshell/CMakeLists.txt" ] || { err "нет src/quickshell — sh fetch2.sh"; return 1; }
  [ -f "$ROOT$PREFIX/lib/cmake/Qt6Widgets/Qt6WidgetsConfig.cmake" ] \
    || { err "нет QtWidgets в префиксе — пересобери: ./scripts/build.sh qtbase qtshadertools qtdeclarative"; return 1; }
  [ -f "$ROOT$PREFIX/lib/cmake/Qt6WaylandClient/Qt6WaylandClientConfig.cmake" ] \
    || { err "нет Qt6WaylandClient — qtbase собран без wayland"; return 1; }
  [ -x "$HOST/bin/wayland-scanner" ] \
    || { err "нет host wayland-scanner — ./scripts/build.sh wayland-host"; return 1; }
  [ -f "$ROOT$PREFIX/share/cmake/CLI11/CLI11Config.cmake" ] \
    || { . "$HA/scripts/pkg/cli11.sh"; build_cli11 || { err "quickshell: нет cli11"; return 1; }; }

  if [ ! -f "$BUILD/quickshell/build.ninja" ]; then
    rm -rf "$BUILD/quickshell"
    # dmabuf-буферы screencopy включают vulkan.h; пакетного cmake-конфига нет — заголовки NDK
    mkdir -p "$BUILD/cmake"
    cat > "$BUILD/cmake/VulkanHeadersConfig.cmake" << EOF
if(NOT TARGET Vulkan::Headers)
  add_library(Vulkan::Headers INTERFACE IMPORTED)
  set_target_properties(Vulkan::Headers PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "$SYSROOT/usr/include")
endif()
EOF
    qt_module_cfg quickshell \
        -DVulkanHeaders_DIR="$BUILD/cmake" \
        -DDISTRIBUTOR="hyprland-android" \
        -DUSE_JEMALLOC=OFF \
        -DCRASH_HANDLER=OFF \
        -DX11=OFF \
        -DI3=OFF -DI3_IPC=OFF \
        -DSERVICE_STATUS_NOTIFIER=OFF -DSERVICE_MPRIS=OFF -DSERVICE_UPOWER=OFF \
        -DSERVICE_NOTIFICATIONS=OFF -DSERVICE_PAM=OFF -DSERVICE_POLKIT=OFF \
        -DSERVICE_GREETD=OFF -DSERVICE_PIPEWIRE=OFF \
        -DBLUETOOTH=OFF -DNETWORK=OFF \
        -DSCREENCOPY=ON -DSCREENCOPY_WLR=ON \
        -DSCREENCOPY_ICC=OFF -DSCREENCOPY_HYPRLAND_TOPLEVEL=OFF \
        -DINSTALL_QML_PREFIX="qml" \
        -DWaylandScanner_EXECUTABLE="$HOST/bin/wayland-scanner" \
        -DCMAKE_MODULE_PATH="$SRC/qtbase/cmake/3rdparty/extra-cmake-modules/find-modules" \
        -DQT_ADDITIONAL_HOST_PACKAGES_PREFIX_PATH="$HOST" \
        -DQT_ADDITIONAL_PACKAGES_PREFIX_PATH="$HOST" \
      || return 1
  fi
  cmake_do quickshell
}
