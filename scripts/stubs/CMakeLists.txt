# Заглушки библиотек, которых на Android нет (и не нужно): собираются как обычные .so + .pc,
# чтобы Hyprland и его зависимости собирались без изменений в этих местах.
cmake_minimum_required(VERSION 3.16)
project(hypr_android_stubs C)
include(GNUInstallDirs)
set(PREFIX ${CMAKE_INSTALL_PREFIX})
set(HA "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(LIBXCURSOR_SRC "${HA}/src/libXcursor")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-unused-parameter")

# --- libcanberra: системные звуки. Аудио-стека нет — контекст создаётся, звук не играется.
add_library(canberra SHARED canberra/canberra_stub.c)
configure_file("${HA}/src/libcanberra/src/canberra.h" "${CMAKE_CURRENT_BINARY_DIR}/canberra/canberra.h" COPYONLY)
target_include_directories(canberra PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/canberra")
install(TARGETS canberra LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/canberra/canberra.h" DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# --- libeis: сервер эмулированного ввода (портал RemoteDesktop). Не используется — всё падает «как в libeis».
add_library(eis-1 SHARED eis/eis_stub.c)
configure_file("${HA}/src/libei/src/libeis.h" "${CMAKE_CURRENT_BINARY_DIR}/eis/libeis.h" COPYONLY)
target_include_directories(eis-1 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/eis")
install(TARGETS eis-1 LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/eis/libeis.h" DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/libeis-1.0)

# --- libXcursor: только загрузка .cursor-файлов и поиск тем (парсер libXcursor + поиск без Xlib).
set(XC "${CMAKE_CURRENT_BINARY_DIR}/xcursor")
add_custom_command(
  OUTPUT "${XC}/Xcursor.h" "${XC}/library.c" "${XC}/file.c"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${XC}"
  COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/xcursor/gen.py ${LIBXCURSOR_SRC} ${XC}
  DEPENDS xcursor/gen.py
  COMMENT "Generating libXcursor shim from libXcursor sources")
add_library(Xcursor SHARED "${XC}/library.c" "${XC}/file.c")
target_include_directories(Xcursor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/xcursor "${XC}")
target_compile_options(Xcursor PRIVATE -Wno-deprecated-declarations -Wno-incompatible-pointer-types)
target_compile_definitions(Xcursor PRIVATE
  XCURSORPATH="/data/local/tmp/hypr/share/icons:/usr/share/icons:/usr/share/pixmaps"
  ICONDIR="/data/local/tmp/hypr/share/icons")
install(TARGETS Xcursor LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES "${XC}/Xcursor.h" DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/X11/Xcursor)

# --- libuuid: только генерация/разбор UUID (arc4random).
add_library(uuid SHARED uuid/uuid_stub.c)
target_include_directories(uuid PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
install(TARGETS uuid LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES uuid/uuid.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/uuid)

# --- libudev: на устройстве нет udevd; libinput (path-бэкенд, quirks) нужен API udev_device — читаем sysfs.
add_library(udev SHARED libudev/libudev.c)
target_compile_options(udev PRIVATE -Wall -Wextra -Wno-unused-parameter)
install(TARGETS udev LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES libudev/libudev.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# --- librt / libpthread: в bionic символы в libc, а meson/cmake всё равно пишут -lrt/-lpthread.
#     Статические архивы, чтобы линкер резолвил имя; deploy.sh снимает *.a, на устройство не едут.
add_library(rt_stub STATIC posix_libc_stub.c)
add_library(pthread_stub STATIC posix_libc_stub.c)
set_target_properties(rt_stub PROPERTIES OUTPUT_NAME rt)
set_target_properties(pthread_stub PROPERTIES OUTPUT_NAME pthread)
install(TARGETS rt_stub pthread_stub ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})

# --- gbm: реального GBM для PowerVR на стоковом Android нет. Заголовок с форматами и пустая библиотека;
#     буферы выделяет наш аллокатор в aquamarine.
add_library(gbm SHARED gbm/gbm_stub.c)
install(TARGETS gbm LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES gbm/gbm.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

foreach(pc libcanberra libeis-1.0 xcursor uuid gbm libudev glesv2 egl)
  configure_file("${pc}.pc.in" "${pc}.pc" @ONLY)
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${pc}.pc" DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
endforeach()
