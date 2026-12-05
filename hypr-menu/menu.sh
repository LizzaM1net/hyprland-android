#!/system/bin/sh
# Запуск hypr-menu (меню сессии) под живым Hyprland'ом. Вызывается powerwatch'ем при долгом
# удержании кнопки питания или вручную: adb shell "su -c 'sh /data/local/tmp/hypr/menu/menu.sh'"
# GPU-путь: стоковый wayland-egl QPA → ws-egl шим (libEGLws.so, см. ../ws-egl/README.md)
# → вендор EGL → dmabuf → композитор.
R=/data/local/tmp/hypr
Q=/data/local/tmp/qmlshell

export XDG_RUNTIME_DIR="$R/run"
export WAYLAND_DISPLAY=wayland-1
# Свой Gui (wayland ON, vulkan OFF) первым: WaylandClient требует
# QNativeInterface::QWaylandApplication. Quick из qmlshell требует vulkan-символы
# Gui — их даёт libqt-vulkan-abi-stub.so (см. vulkan_abi_stub.cpp).
export LD_LIBRARY_PATH="$R/lib/wsegl:$R/qt/lib:$Q/lib:$R/lib"
export LD_PRELOAD="$R/qt/lib/libqt-vulkan-abi-stub.so"
# ws-egl: каталог ws-модуля шима (вендор грузится через системный libEGL сам)
export HYBRIS_EGLPLATFORM_DIR="$R/lib/wsegl"
export HYPR_WS_LOG="${HYPR_WS_LOG:-0}"
# Android QFactoryLoader ищет libplugins_<suffix>_*.so в КОРНЕ каждого QT_PLUGIN_PATH,
# не в подкаталогах (на desktop suffix — подкаталог).
export QT_PLUGIN_PATH="$R/qt/plugins:$R/qt/plugins/wayland-shell-integration:$R/qt/plugins/wayland-graphics-integration-client:$R/qt/plugins/wayland-decoration-client"
export QT_QPA_PLATFORM_PLUGIN_PATH="$R/qt/plugins/platforms"
export QT_QPA_FONTDIR="$R/menu/fonts"
export QML_IMPORT_PATH="$Q/qml"
export QML2_IMPORT_PATH="$Q/qml"
# логи Qt — в файл (по умолчанию на Android уходят в logcat)
export QT_FORCE_STDERR_LOGGING=1

# прошлый инстанс переживает рестарт композитора (idle-клиент не диспетчит —
# смерть wl_display не замечает), поэтому всегда убиваем и стартуем заново
pkill -x hypr-menu >/dev/null 2>&1
sleep 0.3

setsid "$R/menu/hypr-menu" </dev/null >>"$R/menu/hypr-menu.log" 2>&1 &
