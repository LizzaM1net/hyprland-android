# hypr-menu — QML меню сессии, стоковый wayland-egl QPA.
# GPU-рендер: Qt Quick → RHI/OpenGL → qt-plugin-wayland-egl (слинкован с ws-egl
# обёрткой libEGLws.so, см. ../ws-egl/) → вендор EGL → AHardwareBuffer →
# linux-dmabuf → Hyprland. Zero-copy.
cmake_minimum_required(VERSION 3.22)
project(hypr-menu LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

# --- hypr-menu ----------------------------------------------------------------
# Гибридный Qt: Gui/Core — наша сборка (out/qt-android-wayland, wayland ON,
# vulkan ON после 05.12), Quick/Qml — пребилд qmlshell. ABI совпадает:
# в LD_LIBRARY_PATH наш Gui первый.
add_executable(hypr-menu
    main.cpp
    session.cpp
    jnishim.cpp)
set_target_properties(hypr-menu PROPERTIES CXX_STANDARD 17)
target_include_directories(hypr-menu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(hypr-menu PRIVATE
    Qt6::Quick Qt6::Qml)
