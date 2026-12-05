# hypr-vsync — полноэкранный клиент для проверки vsync (градиент + FPS).
# Тот же GPU-путь, что у hypr-menu: wayland-egl QPA → ws-egl → dmabuf → Hyprland.
cmake_minimum_required(VERSION 3.22)
project(hypr-vsync LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

add_executable(hypr-vsync
    main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../hypr-menu/jnishim.cpp)
set_target_properties(hypr-vsync PROPERTIES CXX_STANDARD 17)
target_include_directories(hypr-vsync PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../hypr-menu)
target_link_libraries(hypr-vsync PRIVATE Qt6::Quick Qt6::Qml)
