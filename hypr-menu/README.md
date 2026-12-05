# hypr-menu — меню сессии на QML под Hyprland (Pixel 10 Pro XL)

Power-меню в стиле long-press кнопки питания Android: тёмный скрим на весь экран,
вертикальный стек скруглённых кнопок (Выйти в Android / Перезагрузка / Выключение / Отмена).
Wayland-клиент композитора. Два бинаря с общим `main.qml` (корень `Item`):

| Бинарь | Рендер | Транспорт |
|---|---|---|
| `hypr-menu` | GPU: QQuickRenderControl → RHI/OpenGL → FBO на EGLImage(AHardwareBuffer) | свой wayland-клиент, `zwp_linux_dmabuf_v1` |
| `hypr-menu-sw` | `QT_QUICK_BACKEND=software` | QPA wayland, `wl_shm` |

Открывается удержанием кнопки питания (powerwatch) или с adb:

```sh
adb shell "su -c 'sh /data/local/tmp/hypr/menu/menu.sh'"                          # GPU-путь
adb shell "su -c 'HYPR_MENU_SOFTWARE=1 sh /data/local/tmp/hypr/menu/menu.sh'"     # software-резерв
```

## Почему так (GPU-путь)

Драйвер PowerVR импортирует dmabuf, но не заявляет `EXT_image_dma_buf_import` и вообще не
знает Wayland-платформы EGL — стандартный `wayland-egl` QPA не инициализируется в принципе
(детали и пайплайн: `docs/hypr-menu.md`). Композиторная сторона (linux-dmabuf) оживлена патчем
`initDRMFormats` (docs/NOTES.md). Клиентская: свой wayland-клиент (`waylandwm.cpp` — xdg-shell +
linux-dmabuf v3 + wl_seat→Qt-мышь) + `QQuickRenderControl` (FBO на EGLImage dmabuf-буфера,
`QQuickRenderTarget::fromOpenGLTexture` + dpr) + свой QPA-плагин `hyprheadless`
(`qpa-headless/`: EGL-контексты через `QEGLPlatformContext` поверх `EGL_DEFAULT_DISPLAY`,
FreeType-шрифты из `QT_QPA_FONTDIR`, ввода нет).

- QtQml/QtQuick — из пребилда (`/data/local/tmp/qmlshell`, `FEATURE_vulkan=ON`). Наш qtbase —
  `FEATURE_wayland=ON` и `-DFEATURE_vulkan=OFF`: свой Gui экспортирует
  `QNativeInterface::QWaylandApplication` (нужен WaylandClient) и не экспортирует
  `QRhiVulkanInitParams::preferredInstanceExtensions` (нужен Quick). Смешивать пребилд-Gui
  с нашим WaylandClient нельзя. Поэтому первым в `LD_LIBRARY_PATH` стоит свой Gui, а vulkan-
  символы Quick закрывает `libqt-vulkan-abi-stub.so`.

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
| `../launcher/powerwatch.c` | удержание кнопки питания ≥700 мс → `menu.sh` |

## Статус

- [x] qtbase-android-wayland собран (Wayland: Client yes, qtwaylandscanner yes)
- [x] hypr-menu (software) загружается под живым Hyprland (окно `hypr-menu`, focus, scale 3.2 → 420×935 логических)
- [x] linux-dmabuf у композитора оживлён (патч `initDRMFormats`) — см. docs/NOTES.md
- [x] hypr-menu GPU-путь работает на устройстве: буферы AB24/LINEAR принимает композитор, дамп кадра — полностью отрисованный UI (скрин `docs/img/menu-gpu-f22-flip.png`); рендер VFR
- [x] e2e-прогон: `sh scripts/menu-test.sh` (деплой композитора+меню, перезапуск, запуск, разбор логов)
- [x] **hypr-menu-egl: стоковый wayland-egl QPA на устройстве (05.12, ночь)** — Quick рендерит через
      qt-plugin-wayland-egl, слинкованный с ws-egl обёрткой (`libEGLws.so`, см. `ws-egl/`).
      Полноценное меню (4 кнопки, кириллица, скрим) на панели — `logs/device/ws-probe/menu-egl-settled.png`.
      Запуск: `HYPR_MENU_EGL=1 sh $R/menu/menu.sh`. RenderControl/waylandwm/hyprheadless для этого
      пути больше не нужны (оставлены как резервный `hypr-menu`).
- [ ] тап-проверка кнопок на устройстве (ввод: wl_seat → QMouseEvent)
- [ ] QML под DPR (стоковый QPA даёт логические пиксели, QML писан под физические — текст шире кнопок)
- [ ] скрин через `AQUAMARINE_FRAME_DUMP`
- [ ] qtbase-android-wayland пересобрать с `-DFEATURE_vulkan=ON` (NDK headers/libvulkan есть) и убрать `libqt-vulkan-abi-stub.so`

Разбор падения и ABI/плагинов: [`docs/hypr-menu.md`](../docs/hypr-menu.md), [`docs/qt-android-standalone.md`](../docs/qt-android-standalone.md).
