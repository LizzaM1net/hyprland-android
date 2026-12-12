# pixel-test — сканер физических пикселей панели (скругление/cutout).
# QImage в ФИЗИЧЕСКИХ пикселях панели поверх wayland-egl QPA (как hypr-vsync).
cmake_minimum_required(VERSION 3.22)
project(pixel-test LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

add_executable(pixel-test
    main.cpp)
set_target_properties(pixel-test PROPERTIES CXX_STANDARD 17)
target_include_directories(pixel-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(pixel-test PRIVATE Qt6::Quick Qt6::Qml)
