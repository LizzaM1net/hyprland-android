# ws-egl — Wayland EGL platform shim for stock Android (borrowed libhybris code)
#
# Собирает два объекта:
#   libEGLws.so            — EGL-обёртка (egl.c/ws.c/helper.cpp + bionic_compat);
#                            dlopen'ит вендорский libEGL (системный), публикует
#                            платформу Wayland (eglGetPlatformDisplay WAYLAND).
#   eglplatform_wayland.so — ws-модуль (fake ANativeWindow поверх wl_surface,
#                            буферы AHardwareBuffer → linux-dmabuf), грузится
#                            обёрткой через dlopen(PKGLIBDIR/eglplatform_wayland.so).
#
# Протокол генерируется wayland-scanner'ом из src/wayland-protocols, как в hypr-menu.
cmake_minimum_required(VERSION 3.22)
project(ws-egl LANGUAGES C CXX)

set(HYPR_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/../out/root/data/local/tmp/hypr" CACHE PATH
    "Prefix that holds wayland and the rest of the stack")
set(WAYLAND_SCANNER "${CMAKE_CURRENT_SOURCE_DIR}/../out/host/bin/wayland-scanner" CACHE FILEPATH
    "wayland-scanner executable")
set(WP_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../src/wayland-protocols" CACHE PATH
    "wayland-protocols XML tree")
set(WS_EGL_PKGLIBDIR "/data/local/tmp/hypr/lib" CACHE STRING
    "Default directory of eglplatform_wayland.so")
option(WS_EGL_PROBES "Build the on-device probe tools" ON)
# glibc userspace: vendor libEGL.so is a bionic library. libhybris provides
# android_dlopen. The bionic build leaves this off and keeps plain dlopen.
option(WS_EGL_HYBRIS "Load vendor EGL through libhybris" OFF)
# glibc hosts: make libEGLws.so a glvnd EGL vendor ICD (__egl_Main + dispatch
# stubs, upstream hybris/egl/glvnd). Apps link glvnd libEGL.so.1, which routes
# into the wrapper. The bionic build stays a plain -lEGLws library.
option(WS_EGL_GLVND "Build as a glvnd EGL vendor" OFF)
set(UP            "${CMAKE_CURRENT_SOURCE_DIR}/upstream")
set(HYPR          "${CMAKE_CURRENT_SOURCE_DIR}/hypr")

# --- генерация linux-dmabuf (client-header + private-code) --------------------
set(PROTO_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/protocols")
file(MAKE_DIRECTORY "${PROTO_GEN_DIR}")
set(DMABUF_XML "${WP_SRC}/unstable/linux-dmabuf/linux-dmabuf-unstable-v1.xml")
add_custom_command(OUTPUT "${PROTO_GEN_DIR}/linux-dmabuf-unstable-v1-client-protocol.h"
    COMMAND "${WAYLAND_SCANNER}" client-header "${DMABUF_XML}"
            "${PROTO_GEN_DIR}/linux-dmabuf-unstable-v1-client-protocol.h"
    DEPENDS "${DMABUF_XML}")
add_custom_command(OUTPUT "${PROTO_GEN_DIR}/linux-dmabuf-unstable-v1-protocol.c"
    COMMAND "${WAYLAND_SCANNER}" private-code "${DMABUF_XML}"
            "${PROTO_GEN_DIR}/linux-dmabuf-unstable-v1-protocol.c"
    DEPENDS "${DMABUF_XML}")
set(PROTO_SRC "${PROTO_GEN_DIR}/linux-dmabuf-unstable-v1-protocol.c")
set(PROTO_HDR  "${PROTO_GEN_DIR}/linux-dmabuf-unstable-v1-client-protocol.h")

# xdg-shell — для пробника wsegl-probe
set(XDG_XML "${WP_SRC}/stable/xdg-shell/xdg-shell.xml")
add_custom_command(OUTPUT "${PROTO_GEN_DIR}/xdg-shell-client-protocol.h"
    COMMAND "${WAYLAND_SCANNER}" client-header "${XDG_XML}"
            "${PROTO_GEN_DIR}/xdg-shell-client-protocol.h"
    DEPENDS "${XDG_XML}")
add_custom_command(OUTPUT "${PROTO_GEN_DIR}/xdg-shell-protocol.c"
    COMMAND "${WAYLAND_SCANNER}" private-code "${XDG_XML}"
            "${PROTO_GEN_DIR}/xdg-shell-protocol.c"
    DEPENDS "${XDG_XML}")

# --- общие include-пути (зеркало upstream Makefile.am + наши заголовки) -------
set(INC_DIRS
    "${UP}/platforms/wayland"
    "${UP}/platforms/common"
    "${UP}/common"
    "${UP}/egl"
    "${UP}/egl/platforms/common"
    "${UP}/egl/platforms/wayland"
    "${UP}/include"
    "${HYPR}"
    "${HYPR}/android_headers"
    "${HYPR_PREFIX}/include"      # wayland-client.h и остальной стек
    "${PROTO_GEN_DIR}")

set(COMPILE_DEFS
    HYBRIS_NO_SERVER_SIDE_BUFFERS # только client-буферы (без android_wlegl-сервера)
    DEBUG                         # активирует HYBRIS_LOG_/TRACE (вывод гейтится env HYPR_WS_LOG)
    HYBRIS_LOG_LEVEL_DEFAULT=1)
if(WS_EGL_HYBRIS)
    list(APPEND COMPILE_DEFS WS_EGL_HYBRIS)
endif()

# --- библиотека логирования+loader (без состояния — компилируется в обе цели) --
set(COMMON_SOURCES
    "${HYPR}/bionic_compat.cpp"   # android_dlopen/dlsym, sync_wait
    "${HYPR}/logging_impl.cpp")   # бэкенд common/logging.h

# --- eglplatform_wayland.so (ws-модуль) ---------------------------------------
add_library(eglplatform_wayland SHARED
    "${UP}/egl/platforms/wayland/eglplatform_wayland.cpp"
    "${UP}/egl/platforms/wayland/wayland_window.cpp"
    "${UP}/platforms/wayland/wayland_window_common.cpp"
    "${UP}/platforms/common/windowbuffer.cpp"
    "${UP}/platforms/common/nativewindowbase.cpp"
    "${UP}/platforms/common/platformcommon.cpp"
    "${UP}/egl/platforms/common/eglplatformcommon.cpp"
    "${UP}/common/native_handle.c"
    "${HYPR}/gralloc_ahb.cpp"
    ${COMMON_SOURCES}
    ${PROTO_SRC}
    "${PROTO_HDR}")
set_target_properties(eglplatform_wayland PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17
    PREFIX "" OUTPUT_NAME "eglplatform_wayland" SUFFIX ".so")
target_include_directories(eglplatform_wayland PRIVATE ${INC_DIRS})
target_compile_definitions(eglplatform_wayland PRIVATE ${COMPILE_DEFS})
target_link_libraries(eglplatform_wayland PRIVATE
    "${HYPR_PREFIX}/lib/libwayland-client.so"
    nativewindow)
target_link_options(eglplatform_wayland PRIVATE "-Wl,--no-as-needed")

# --- glvnd vendor glue (WS_EGL_GLVND) ------------------------------------------
# __egl_Main (eglglvnd.cpp) + dispatch-стабы (egldispatchstubs.c + generated):
# glvnd грузит libEGLws.so как вендорный ICD (см. 10_hypr.json). Стабы и glue
# прячем (-fvisibility=hidden) — наружу торчит только __egl_Main, экспорты
# обёртки (egl*, hybris_egl_*, DT_NEEDED ws-модуля) остаются видимыми.
set(GLVND_SOURCES "")
if(WS_EGL_GLVND)
    find_program(PYTHON3 python3 REQUIRED)
    set(GLVND_DIR "${UP}/egl/glvnd")
    set(GLVND_STUB_H "${CMAKE_CURRENT_BINARY_DIR}/g_egldispatchstubs.h")
    set(GLVND_STUB_C "${CMAKE_CURRENT_BINARY_DIR}/g_egldispatchstubs.c")
    add_custom_command(OUTPUT "${GLVND_STUB_H}"
        COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/glvnd-gen.sh" header "${GLVND_STUB_H}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/glvnd-gen.sh"
                "${GLVND_DIR}/generate/gen_egl_dispatch.py"
                "${GLVND_DIR}/generate/genCommon.py"
                "${GLVND_DIR}/generate/eglFunctionList.py"
                "${GLVND_DIR}/generate/static_data.py"
                "${GLVND_DIR}/generate/egl.xml"
                "${GLVND_DIR}/generate/egl_other.xml"
                "${GLVND_DIR}/generate/egl_hybris.xml"
        VERBATIM)
    add_custom_command(OUTPUT "${GLVND_STUB_C}"
        COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/glvnd-gen.sh" source "${GLVND_STUB_C}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/glvnd-gen.sh"
                "${GLVND_DIR}/generate/gen_egl_dispatch.py"
                "${GLVND_DIR}/generate/genCommon.py"
                "${GLVND_DIR}/generate/eglFunctionList.py"
                "${GLVND_DIR}/generate/static_data.py"
                "${GLVND_DIR}/generate/egl.xml"
                "${GLVND_DIR}/generate/egl_other.xml"
                "${GLVND_DIR}/generate/egl_hybris.xml"
        VERBATIM)
    list(APPEND GLVND_SOURCES
        "${GLVND_DIR}/eglglvnd.cpp"
        "${GLVND_DIR}/egldispatchstubs.c"
        "${GLVND_STUB_H}"   # в sources — только ради dependency-edge: стабы включают его
        "${GLVND_STUB_C}")
    set_property(SOURCE ${GLVND_SOURCES} PROPERTY COMPILE_OPTIONS "-fvisibility=hidden")

    # null ws-модуль: passthrough EGL_DEFAULT_DISPLAY (eglGetDisplay без платформы
    # → DEFAULT_EGL_PLATFORM). Композитор через него получает вендорный дисплей
    # напрямую (HYBRIS_EGLPLATFORM=null), клиенты продолжают идти через wayland:
    # Qt/wayland-egl запрашивает EGL_PLATFORM_WAYLAND явно, env-дефолт не участвует.
    add_library(eglplatform_null SHARED
        "${UP}/egl/platforms/null/eglplatform_null.c"
        "${UP}/egl/platforms/common/eglplatformcommon.cpp"
        "${UP}/platforms/common/windowbuffer.cpp"
        "${UP}/platforms/common/nativewindowbase.cpp"
        "${UP}/platforms/common/platformcommon.cpp"
        "${UP}/common/native_handle.c"
        "${HYPR}/gralloc_ahb.cpp"
        ${COMMON_SOURCES})
    set_target_properties(eglplatform_null PROPERTIES
        C_STANDARD 11 CXX_STANDARD 17
        PREFIX "" OUTPUT_NAME "eglplatform_null" SUFFIX ".so")
    target_include_directories(eglplatform_null PRIVATE ${INC_DIRS})
    target_compile_definitions(eglplatform_null PRIVATE ${COMPILE_DEFS})
    target_link_libraries(eglplatform_null PRIVATE nativewindow)
    target_link_options(eglplatform_null PRIVATE "-Wl,--no-as-needed")
    if(WS_EGL_HYBRIS)
        target_link_libraries(eglplatform_null PRIVATE hybris-common)
    endif()
endif()

if(WS_EGL_PROBES)
# --- wsegl-probe: минимальный wayland-egl клиент для проверки шима на устройстве
add_executable(wsegl-probe
    test/wsegl-probe.cpp
    "${PROTO_GEN_DIR}/xdg-shell-client-protocol.h"
    "${PROTO_GEN_DIR}/xdg-shell-protocol.c")
set_target_properties(wsegl-probe PROPERTIES CXX_STANDARD 17)
target_include_directories(wsegl-probe PRIVATE "${PROTO_GEN_DIR}" "${HYPR_PREFIX}/include")
target_link_options(wsegl-probe PRIVATE "-Wl,--no-as-needed")
target_link_libraries(wsegl-probe PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/libEGLws.so"  # наша обёртка (DT_NEEDED libEGLws.so)
    "${HYPR_PREFIX}/lib/libwayland-client.so"
    "${HYPR_PREFIX}/lib/libwayland-egl.so"
    GLESv3)

# --- tear-egl: тот же GPU-путь, диагональная полоса, без Qt
add_executable(tear-egl
    test/tear-egl.cpp
    "${PROTO_GEN_DIR}/xdg-shell-client-protocol.h"
    "${PROTO_GEN_DIR}/xdg-shell-protocol.c")
set_target_properties(tear-egl PROPERTIES CXX_STANDARD 17)
target_include_directories(tear-egl PRIVATE "${PROTO_GEN_DIR}" "${HYPR_PREFIX}/include")
target_link_options(tear-egl PRIVATE "-Wl,--no-as-needed")
target_link_libraries(tear-egl PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/libEGLws.so"
    "${HYPR_PREFIX}/lib/libwayland-client.so"
    "${HYPR_PREFIX}/lib/libwayland-egl.so"
    GLESv3
    m)
add_dependencies(tear-egl EGLws)

# --- tear-shm: wl_shm, без Qt и без EGL (исключает ws-egl)
add_executable(tear-shm
    test/tear-shm.c
    "${PROTO_GEN_DIR}/xdg-shell-client-protocol.h"
    "${PROTO_GEN_DIR}/xdg-shell-protocol.c")
set_target_properties(tear-shm PROPERTIES C_STANDARD 11)
target_include_directories(tear-shm PRIVATE "${PROTO_GEN_DIR}" "${HYPR_PREFIX}/include")
target_compile_definitions(tear-shm PRIVATE _GNU_SOURCE)
target_link_options(tear-shm PRIVATE "-Wl,--no-as-needed")
target_link_libraries(tear-shm PRIVATE
    "${HYPR_PREFIX}/lib/libwayland-client.so"
    m)

# --- ahb-formats: probe AHardwareBuffer + EGL import + GLES FBO + KMS AddFB2
# Vendor EGL (system libEGL), not the ws-egl wrapper. Does not need Hyprland.
add_executable(ahb-formats test/ahb-formats.cpp)
set_target_properties(ahb-formats PROPERTIES CXX_STANDARD 17)
target_include_directories(ahb-formats PRIVATE
    "${HYPR_PREFIX}/include"
    "${HYPR_PREFIX}/include/libdrm")
target_link_options(ahb-formats PRIVATE "-Wl,--no-as-needed")
target_link_libraries(ahb-formats PRIVATE
    EGL
    GLESv3
    nativewindow
    android
    "${HYPR_PREFIX}/lib/libdrm.so"
    dl)
endif()

# --- libEGLws.so (EGL-обёртка) -------------------------------------------------
# Имя НЕ libEGL.so: системный libGLESv3.so имеет DT_NEEDED libEGL.so (фреймворк),
# и при LD_LIBRARY_PATH-тени обёртка перехватила бы его разрешение — CANNOT LINK.
# Клиенты (и Qt через egl.pc) линкуются с -lEGLws явно.
add_library(EGLws SHARED
    "${UP}/egl/egl.c"
    "${UP}/egl/helper.cpp"
    "${UP}/egl/ws.c"
    ${COMMON_SOURCES}
    ${GLVND_SOURCES})
set_target_properties(EGLws PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17
    PREFIX "lib" OUTPUT_NAME "EGLws" SUFFIX ".so")
target_include_directories(EGLws PRIVATE ${INC_DIRS})
target_compile_definitions(EGLws PRIVATE
    ${COMPILE_DEFS} WANT_WAYLAND
    PKGLIBDIR="${WS_EGL_PKGLIBDIR}")  # ws.c: дефолт-путь модуля (env HYBRIS_EGLPLATFORM_DIR перекрывает)
if(WS_EGL_GLVND)
    # WANT_GLVND: egl.c отдаёт __eglHybrisGetPlatformDisplayCommon (его зовёт eglglvnd.cpp)
    target_compile_definitions(EGLws PRIVATE WANT_GLVND)
    target_include_directories(EGLws PRIVATE "${UP}/egl/glvnd" "${CMAKE_CURRENT_BINARY_DIR}")
    # -Bsymbolic: экспорты обёртки должны резолвиться в себя, а не перехватываться
    # glvnd libEGL.so.1 (она раньше в глобальном скоупе). Иначе bare-вызовы
    # eglGetProcAddress/eglQueryString из eglglvnd.cpp уходят в glvnd, который
    # реентерит свой pthread_once загрузки вендоров → самодедлок главного потока.
    target_link_options(EGLws PRIVATE "-Wl,-Bsymbolic")
endif()
target_link_options(EGLws PRIVATE "-Wl,--no-as-needed")
# Вендорский EGL НЕ линкуем — android_dlopen("libEGL.so") внутри шима
# находит системный (фреймворк-лоадер → /vendor egl) сам.
if(WS_EGL_HYBRIS)
    target_link_libraries(eglplatform_wayland PRIVATE hybris-common)
    target_link_libraries(EGLws PRIVATE hybris-common)
endif()
