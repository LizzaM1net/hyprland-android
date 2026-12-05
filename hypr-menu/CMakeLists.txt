# hypr-menu — QML меню сессии, стоковый wayland-egl QPA.
# GPU-рендер: Qt Quick → RHI/OpenGL → qt-plugin-wayland-egl (слинкован с ws-egl
# обёрткой libEGLws.so, см. ../ws-egl/) → вендор EGL → AHardwareBuffer →
# linux-dmabuf → Hyprland. Zero-copy.
cmake_minimum_required(VERSION 3.22)
project(hypr-menu LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

# --- vulkan-ABI заглушка для пребилда Quick -----------------------------------
# Обычный add_library (не qt_add_*): нужны настоящие PIE-файлы под root.
# Пребилд Quick (qmlshell) собран с vulkan, наш Gui — без: недостающие символы
# Quick закрывает libqt-vulkan-abi-stub.so.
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

# --- hypr-menu ----------------------------------------------------------------
add_executable(hypr-menu
    main.cpp
    session.cpp
    jnishim.cpp)
set_target_properties(hypr-menu PROPERTIES CXX_STANDARD 17)
target_include_directories(hypr-menu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(hypr-menu PRIVATE
    qt-vulkan-abi-stub
    Qt6::Quick Qt6::Qml)
