#!/system/bin/sh
# Запуск hypr-menu (меню сессии) под живым Hyprland'ом. Вызывается powerwatch'ем при долгом
# удержании кнопки питания или вручную: adb shell "su -c 'sh /data/local/tmp/hypr/menu/menu.sh'"
# По умолчанию — GPU-путь (QQuickRenderControl + linux-dmabuf, QPA hyprheadless);
# HYPR_MENU_SOFTWARE=1 — резервный software-путь (QPA wayland, wl_shm).
R=/data/local/tmp/hypr
Q=/data/local/tmp/qmlshell

export XDG_RUNTIME_DIR="$R/run"
export WAYLAND_DISPLAY=wayland-1
# Свой Gui (wayland ON, vulkan OFF) первым: WaylandClient требует
# QNativeInterface::QWaylandApplication. Quick из qmlshell требует vulkan-символы
# Gui — их даёт libqt-vulkan-abi-stub.so (см. vulkan_abi_stub.cpp).
export LD_LIBRARY_PATH="$R/qt/lib:$Q/lib:$R/lib"
export LD_PRELOAD="$R/qt/lib/libqt-vulkan-abi-stub.so"
# Android QFactoryLoader ищет libplugins_<suffix>_*.so в КОРНЕ каждого QT_PLUGIN_PATH,
# не в подкаталогах (на desktop suffix — подкаталог).
export QT_PLUGIN_PATH="$R/qt/plugins:$R/qt/plugins/wayland-shell-integration:$R/qt/plugins/wayland-graphics-integration-client:$R/qt/plugins/wayland-decoration-client"
export QT_QPA_PLATFORM_PLUGIN_PATH="$R/qt/plugins/platforms"
export QT_QPA_FONTDIR="$R/menu/fonts"
export QML_IMPORT_PATH="$Q/qml"
export QML2_IMPORT_PATH="$Q/qml"
# логи Qt — в файл (по умолчанию на Android уходят в logcat)
export QT_FORCE_STDERR_LOGGING=1

if [ "${HYPR_MENU_SOFTWARE:-0}" = "1" ]; then
  # software-путь: QPA wayland рендерит в wl_shm
  export QT_QPA_PLATFORM=wayland
  export QT_QUICK_BACKEND=software
  BIN="${HYPR_MENU_BIN:-$R/menu/hypr-menu-sw}"
elif [ "${HYPR_MENU_EGL:-0}" = "1" ]; then
  # стоковый wayland-egl QPA: EGL-вызовы qt-plugin-wayland-egl идут через ws-egl шим
  # (libEGLws.so — прямая зависимость плагина); модуль ws — из HYBRIS_EGLPLATFORM_DIR
  export LD_LIBRARY_PATH="$R/lib/wsegl:$R/qt/lib:$Q/lib:$R/lib"
  export HYBRIS_EGLPLATFORM_DIR="$R/lib/wsegl"
  export HYPR_WS_LOG="${HYPR_WS_LOG:-0}"
  BIN="${HYPR_MENU_BIN:-$R/menu/hypr-menu-egl}"
else
  # GPU-путь: наш headless QPA (EGL поверх EGL_DEFAULT_DISPLAY) + собственный wayland-клиент
  export QT_QPA_PLATFORM=hyprheadless
  BIN="${HYPR_MENU_BIN:-$R/menu/hypr-menu}"
fi

# один экземпляр: pgrep -f совпадает с самим pgrep (cmdline содержит путь)
pgrep -x hypr-menu >/dev/null 2>&1 && exit 0
pgrep -x hypr-menu-sw >/dev/null 2>&1 && exit 0
pgrep -x hypr-menu-egl >/dev/null 2>&1 && exit 0

setsid "$BIN" "$R/menu/main.qml" </dev/null >>"$R/menu/hypr-menu.log" 2>&1 &
