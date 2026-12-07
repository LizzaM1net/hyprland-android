# hypr-menu — QML меню сессии, стоковый wayland-egl QPA.
# GPU-рендер: Qt Quick → RHI/OpenGL → qt-plugin-wayland-egl (слинкован с ws-egl
# обёрткой libEGLws.so, см. ../ws-egl/) → вендор EGL → AHardwareBuffer →
# linux-dmabuf → Hyprland. Zero-copy.
cmake_minimum_required(VERSION 3.22)
project(hypr-menu LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

add_executable(hypr-menu
    main.cpp
    session.cpp)
set_target_properties(hypr-menu PROPERTIES CXX_STANDARD 17)
target_include_directories(hypr-menu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(hypr-menu PRIVATE
    Qt6::Quick Qt6::Qml)
