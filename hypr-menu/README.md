# hypr-menu — меню сессии на QML под Hyprland (Pixel 10 Pro XL)

Power-меню в стиле long-press кнопки питания Android: тёмный скрим на весь экран,
вертикальный стек скруглённых кнопок (Выйти в Android / Перезагрузка / Выключение / Отмена).
Wayland-клиент композитора. GPU-рендер через **стоковый wayland-egl QPA**:

```
Qt Quick → RHI/OpenGL → qt-plugin-wayland-egl → ws-egl шим (libEGLws.so, ../ws-egl/)
→ eglGetPlatformDisplay(WAYLAND) → fake ANativeWindow → вендор EGL (PowerVR)
→ AHardwareBuffer → linux-dmabuf → Hyprland. Zero-copy.
```

Один бинарь `hypr-menu` (`main.cpp`: QGuiApplication + QQuickView, QML — `main.qml`).
Открывается удержанием кнопки питания (шоткат Hyprland `XF86PowerOff` / `long_press`) или с adb:

```sh
adb shell "su -c 'sh /data/local/tmp/hypr/menu/menu.sh'"
```

## История: до ws-egl шима

Драйвер PowerVR не заявляет `EXT_image_dma_buf_import` и не знает Wayland-платформы EGL
(только `EGL_KHR_platform_android`) — стандартный wayland-egl QPA не инициализировался,
и первое решение было самописным: свой wayland-клиент (`waylandwm.cpp`) + QQuickRenderControl
+ свой QPA `hyprheadless` (детали — `docs/hypr-menu.md`, история и грабли того пути там же).
ws-egl шим (собранный из libhybris, `../ws-egl/`) закрыл дыру на уровне EGL — самописный
путь удалён. QtQml/QtQuick всё ещё из пребилда (`/data/local/tmp/qmlshell`, vulkan ON) при
нашем Gui (vulkan OFF) — из-за этого остался `libqt-vulkan-abi-stub.so` (см. ниже).

## Грабли при сборке qtbase (воспроизведению подлежит)

1. Qt **принудительно выключает pkg-config для Android** (`QtBuildRepoHelpers`: APPLE/ANDROID/WASM →
   pkg_config_enabled=OFF). Лечится `-feature-pkg-config`; env `PKG_CONFIG` = обёртка
   `build/cross-pkg-config` (наш префикс + sysroot).
2. ECM `FindWayland.cmake` в тарболе qtbase **отсутствует** (FindWaylandScanner лежит, Wayland — нет):
   симлинк в `src/qtbase/cmake/3rdparty/extra-cmake-modules/find-modules/` на файл из host-Qt.
3. В коде фичи: `qt_feature("qtwaylandscanner" ... CONDITION ... NOT ANDROID)` — убрали `NOT ANDROID`
   (`src/tools/configure.cmake`); сканер собирается как хостовый инструмент.
4. Хостовый `qtwaylandscanner` собран вручную против macos-Qt (single .cpp, `-include arm_acle.h`)
   и оформлен как пакет `Qt6WaylandScannerTools` в `~/Development/Qt/6.10.3/macos/lib/{libexec,lib/cmake}`
   — иначе кросс-сборка ищет хостовый тул и падает.
5. `-lb2`/`-lbrotlidec`: системные libb2/brotli находятся «по остаточному принципу» и не линкуются
   под bionic → `-DINPUT_libb2=no -DINPUT_brotli=no` (берутся бандлы).
6. libwayland 1.26 (наш, из стека) виден кросс-сборке через **симлинки в sysroot NDK**
   (`sysroot/usr/include/wayland-*.h`, `sysroot/usr/lib/aarch64-linux-android/28/libwayland-*.so`) —
   ECM-модуль ищет find_library с FIND_ROOT_PATH=ONLY, pkg-config-хинты перерутятся и не работают.
7. Arch-тест configure линкуется хостовым ld с андроидными флагами → падает. Пропатчено
   `QtBaseConfigureTests.cmake` (вырезаем CMAKE_EXE_LINKER_FLAGS/STANDARD_LIBRARIES на время
   try_compile — бинарь нужен только для file(STRINGS)).
8. `qt_auto_detect_macos_single_arch_cross_compilation` ставит `CMAKE_SYSTEM_NAME=Darwin`
   поверх андроидного тулчейна — обходится `-DQT_NO_HANDLE_APPLE_SINGLE_ARCH_CROSS_COMPILING=ON`.
9. `WaylandGlobalPrivate` (модуль без заголовков) не создаёт `_sync_headers` цель, а wayland-плагин
   на неё ссылается — патч `QtSyncQtHelpers.cmake`: пустая цель создаётся всегда.
10. Итоговая конфигурация — **прямым cmake** (см. `hypr-menu/build-qtbase.sh`), configure-скрипт
    теряет тулчейн на повторных прогонах.

## Состав

| Файл | Что |
|---|---|
| `main.cpp` | GPU-путь: QQuickRenderControl + wayland-клиент (`waylandwm`); `installFakeJavaVM` |
| `main_legacy.cpp` | software-путь (`hypr-menu-sw`) |
| `waylandwm.{h,cpp}` | wayland-клиент: xdg-shell, linux-dmabuf, wl_seat; пул AHardwareBuffer → EGLImage → FBO |
| `qpa-headless/` | QPA-плагин `hyprheadless` (EGL_DEFAULT_DISPLAY, FreeType, без ввода) |
| `session.{h,cpp}` | `Session` — QML-контекст (exitToAndroid/reboot/powerOff через QProcess) |
| `main.qml` | UI меню (корень `Item`; скрим, кнопки, тап мимо = закрыть) |
| `jnishim.{h,cpp}` | фейковый JavaVM для Qt без Activity |
| `vulkan_abi_stub.cpp` / `.map` | недостающие vulkan-символы Gui для пребилда Quick |
| `menu.sh` | env для запуска под Hyprland + выбор бинаря |
| `build.sh` | cmake против пребилда Qt + наш префикс; wayland-scanner кодоген протоколов |
| `deploy.sh` | push на устройство: `$R/menu/` + qt-библиотеки и плагины в `$R/qt/` |
| `../conf/hyprland-phone.lua` | `hl.bind("XF86PowerOff", …, { long_press = true })` → `menu.sh` |

## Статус

- [x] qtbase-android-wayland собран (Wayland: Client yes, qtwaylandscanner yes)
- [x] hypr-menu (software) загружается под живым Hyprland (окно `hypr-menu`, focus, scale 3.2 → 420×935 логических)
- [x] linux-dmabuf у композитора оживлён (патч `initDRMFormats`) — см. docs/NOTES.md
- [x] hypr-menu GPU-путь работает на устройстве: буферы AB24/LINEAR принимает композитор, дамп кадра — полностью отрисованный UI (скрин `docs/img/menu-gpu-f22-flip.png`); рендер VFR
- [x] e2e-прогон: `sh scripts/menu-test.sh` (деплой композитора+меню, перезапуск, запуск, разбор логов)
- [x] **hypr-menu-egl: стоковый wayland-egl QPA на устройстве (05.12, ночь)** — Quick рендерит через
      qt-plugin-wayland-egl, слинкованный с ws-egl обёрткой (`libEGLws.so`, см. `ws-egl/`).
      Полноценное меню (4 кнопки, кириллица, скрим) на панели — `logs/device/ws-probe/menu-egl-settled.png`.
      Запуск: `sh $R/menu/menu.sh`. Старые пути (RenderControl/waylandwm/hyprheadless,
      software-резерв) удалены — вся история в git.
- [x] **QML переведён на абсолютные логические пиксели (05.12, ночь)** — стоковый QPA отдаёт логические
      координаты (DPR=3.2 от fractional-scale), старые `max/min`-формулы с физическими константами
      давали текст ×2.5 крупнее макета («Перезагрузка» не влезала в кнопку). Теперь простые числа
      под fullscreen 420×935 (btnH 52, btnW 302, fontLbl 16, fontIcon 20, radius 13) — проверено
      на панели (`logs/device/ws-probe/menu-abs-px.png`), пропорции совпадают со старым дизайном.
- [ ] тап-проверка кнопок на устройстве (ввод: wl_seat → QMouseEvent)
- [ ] скрин через `AQUAMARINE_FRAME_DUMP`
- [x] **qtbase пересобран с `-DFEATURE_vulkan=ON` (05.12, ночь) — `libqt-vulkan-abi-stub.so` удалён.**
      ABI Gui теперь совпадает с пребилдом Quick (397 vulkan-символов, включая
      `QRhiVulkanInitParams::preferredInstanceExtensions`). Попутный баг qtbase:
      vulkan-server plugin при GLES не знает `GL_RGBA8` — in-tree дефайн
      (фикс в дереве, в git только справка). Рендер по-прежнему OpenGL (wayland-egl),
      vulkan-флаг нужен только для ABI.

Разбор падения и ABI/плагинов: [`docs/hypr-menu.md`](../docs/hypr-menu.md), [`docs/qt-android-standalone.md`](../docs/qt-android-standalone.md).
