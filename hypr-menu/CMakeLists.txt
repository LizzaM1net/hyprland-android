cmake_minimum_required(VERSION 3.22)
project(hypr-menu LANGUAGES CXX C)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick CorePrivate GuiPrivate)

# Префикс Hyprland-стека: libwayland-client + include
set(HYPR_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/../out/root/data/local/tmp/hypr")
set(WAYLAND_SCANNER "${CMAKE_CURRENT_SOURCE_DIR}/../out/host/bin/wayland-scanner")
set(WP_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../src/wayland-protocols")
# наша сборка qtbase (wayland ON, vulkan OFF) — для приватных заголовков QPA-плагина
set(QT_WAYLAND "${CMAKE_CURRENT_SOURCE_DIR}/../out/qt-android-wayland")

# --- генерация wayland-протоколов (xdg-shell, linux-dmabuf) -------------------
set(PROTO_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/protocols")
file(MAKE_DIRECTORY "${PROTO_GEN_DIR}")

function(scan_protocol xml name)
    add_custom_command(OUTPUT "${PROTO_GEN_DIR}/${name}-client-protocol.h"
        COMMAND "${WAYLAND_SCANNER}" client-header "${xml}" "${PROTO_GEN_DIR}/${name}-client-protocol.h"
        DEPENDS "${xml}")
    add_custom_command(OUTPUT "${PROTO_GEN_DIR}/${name}-protocol.c"
        COMMAND "${WAYLAND_SCANNER}" private-code "${xml}" "${PROTO_GEN_DIR}/${name}-protocol.c"
        DEPENDS "${xml}")
endfunction()

scan_protocol("${WP_SRC}/stable/xdg-shell/xdg-shell.xml" "xdg-shell")
scan_protocol("${WP_SRC}/unstable/linux-dmabuf/linux-dmabuf-unstable-v1.xml" "linux-dmabuf-unstable-v1")
scan_protocol("${WP_SRC}/stable/viewporter/viewporter.xml" "viewporter")
scan_protocol("${WP_SRC}/staging/fractional-scale/fractional-scale-v1.xml" "fractional-scale-v1")
set(PROTO_SOURCES
    "${PROTO_GEN_DIR}/xdg-shell-protocol.c"
    "${PROTO_GEN_DIR}/linux-dmabuf-unstable-v1-protocol.c")

# --- vulkan-ABI заглушка для пребилда Quick -----------------------------------
# Обычный add_library/add_executable (не qt_add_*): нужны настоящие PIE-файлы под root,
# а не .so под QtActivity. jnishim — заглушки JavaVM/JNI (пребилд Qt for Android зовёт JNI без проверок).
add_library(qt-vulkan-abi-stub SHARED vulkan_abi_stub.cpp)
set_target_properties(qt-vulkan-abi-stub PROPERTIES
    CXX_STANDARD 17
    OUTPUT_NAME qt-vulkan-abi-stub
    PREFIX lib
    SUFFIX .so
)
target_compile_definitions(qt-vulkan-abi-stub PRIVATE QT_NO_VERSION_TAGGING)
target_link_libraries(qt-vulkan-abi-stub PRIVATE Qt6::Core)
target_link_options(qt-vulkan-abi-stub PRIVATE
    "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/vulkan_abi_stub.map"
    "-Wl,-soname,libqt-vulkan-abi-stub.so")

# --- QPA-плагин hyprheadless --------------------------------------------------
# Минимальная платформа: EGL-контексты (QEGLPlatformContext) + шрифты FreeType, без ввода.
# ВАЖНО: заголовки и библиотеки — из НАШЕЙ сборки qtbase (out/qt-android-wayland), а не из
# официального пребилда: у официального Gui FEATURE_vulkan=ON, и в vtable QPlatformIntegration
# попадает символ createPlatformVulkanInstance, которого в нашем Gui нет → dlopen fail.
# Приватные заголовки совпадают с тем Gui, который плагин грузит, 1:1.
# Имя файла — под Android-глоб QFactoryLoader: libplugins_platforms_*.so.
set(QTW_INC "${QT_WAYLAND}/include")
add_library(hyprheadless-qpa MODULE
    qpa-headless/main.cpp
    qpa-headless/qhyprheadlessintegration.cpp)
# moc встраивает hyprheadless.json в метаданные — пересобирать при его изменении (AUTOMOC сам не трекает)
set_source_files_properties(qpa-headless/main.cpp PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/qpa-headless/hyprheadless.json")
target_compile_definitions(hyprheadless-qpa PRIVATE
    QT_NO_VERSION_TAGGING QT_CORE_LIB QT_GUI_LIB)
set_target_properties(hyprheadless-qpa PROPERTIES
    CXX_STANDARD 17
    OUTPUT_NAME "plugins_platforms_hyprheadless_arm64-v8a"
    PREFIX "lib"
    SUFFIX ".so")
target_include_directories(hyprheadless-qpa PRIVATE
    "${QTW_INC}"
    "${QTW_INC}/QtCore"
    "${QTW_INC}/QtCore/6.10.3"
    "${QTW_INC}/QtCore/6.10.3/QtCore"
    "${QTW_INC}/QtGui"
    "${QTW_INC}/QtGui/6.10.3"
    "${QTW_INC}/QtGui/6.10.3/QtGui")
target_link_libraries(hyprheadless-qpa PRIVATE
    "${QT_WAYLAND}/lib/libQt6Core_arm64-v8a.so"
    "${QT_WAYLAND}/lib/libQt6Gui_arm64-v8a.so"
    EGL)

# --- hypr-menu: GPU-путь (RenderControl + linux-dmabuf) ------------------------
add_executable(hypr-menu
    main.cpp
    waylandwm.cpp
    session.cpp
    jnishim.cpp
    "${PROTO_GEN_DIR}/xdg-shell-client-protocol.h"
    "${PROTO_GEN_DIR}/linux-dmabuf-unstable-v1-client-protocol.h"
    "${PROTO_GEN_DIR}/viewporter-client-protocol.h"
    "${PROTO_GEN_DIR}/fractional-scale-v1-client-protocol.h"
    "${PROTO_GEN_DIR}/xdg-shell-protocol.c"
    "${PROTO_GEN_DIR}/linux-dmabuf-unstable-v1-protocol.c"
    "${PROTO_GEN_DIR}/viewporter-protocol.c"
    "${PROTO_GEN_DIR}/fractional-scale-v1-protocol.c")
set_target_properties(hypr-menu PROPERTIES CXX_STANDARD 17)
target_include_directories(hypr-menu PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    "${PROTO_GEN_DIR}"
    "${HYPR_PREFIX}/include")
target_link_options(hypr-menu PRIVATE "-Wl,--no-as-needed")
target_link_libraries(hypr-menu PRIVATE
    qt-vulkan-abi-stub
    Qt6::Quick Qt6::Qml
    "${HYPR_PREFIX}/lib/libwayland-client.so"
    nativewindow
    EGL
    GLESv3)

# --- hypr-menu-egl: стоковый wayland-egl QPA (qt-plugin-wayland-egl + ws-egl) --
# Qt сам создаёт окно/контекст; EGL-вызовы плагина идут через libEGLws.so.
add_executable(hypr-menu-egl
    main_qpa.cpp
    session.cpp
    jnishim.cpp)
set_target_properties(hypr-menu-egl PROPERTIES CXX_STANDARD 17)
target_link_libraries(hypr-menu-egl PRIVATE
    qt-vulkan-abi-stub
    Qt6::Quick Qt6::Qml)

# --- hypr-menu-sw: software-путь (wl_shm, как раньше) ---------------------------
add_executable(hypr-menu-sw main_legacy.cpp session.cpp jnishim.cpp)
set_target_properties(hypr-menu-sw PROPERTIES CXX_STANDARD 17)
target_include_directories(hypr-menu-sw PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_options(hypr-menu-sw PRIVATE "-Wl,--no-as-needed")
target_link_libraries(hypr-menu-sw PRIVATE qt-vulkan-abi-stub Qt6::Quick Qt6::Qml)
