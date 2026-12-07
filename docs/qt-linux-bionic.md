# Qt 6.10 в стеке: Linux-cmake + NDK/bionic (Linux-on-bionic)

Qt (qtbase + qtdeclarative) собирается не как «Qt для Android» (JVM/android QPA), а как
**Linux-сборка, линкующаяся против bionic**: `CMAKE_SYSTEM_NAME=Linux`, компилятор
`aarch64-linux-android`, `-DQT_UNIX_ON_ANDROID` (без `Q_OS_ANDROID`/JNI). Ставится в тот же
префикс, что и весь стек: `out/root$PREFIX`. На устройстве — обычный wayland-клиент:
`QT_QPA_PLATFORM=wayland`, QPA `qwayland` + wayland-egl через ws-egl шим (`../ws-egl/`).

История: до этого был android-qtbase (`out/qt-android-wayland`) + пребилд Quick из qmlshell +
`jnishim` + стабы vulkan — все удалены, детали в [hypr-menu.md](hypr-menu.md) и
[qt-android-standalone.md](qt-android-standalone.md).

## Рецепты

| Пакет | Что |
|---|---|
| `scripts/pkg/ws-egl.sh` | шим `libEGLws.so` —-wayland EGL-платформа поверх вендорного EGL |
| `scripts/pkg/qtbase.sh` | qtbase (Core/Gui/Network/Widgets/**WaylandClient в дереве**) в префикс стека |
| `scripts/pkg/qtshadertools.sh` | таргет-либа + **host** `qsb` (в `$HOST`; macos-Qt его не содержит) |
| `scripts/pkg/qtdeclarative.sh` | Qml/Quick/QuickControls2/Labs в тот же префикс |
| `scripts/pkg/cli11.sh` | header-only CLI11 (нужен quickshell) |
| `scripts/pkg/quickshell.sh` | quickshell — база оболочки (`powermenu/` на нём) |

Сборка: `./scripts/build.sh qtbase qtshadertools qtdeclarative` (быстрая пересборка после правок —
те же команды; cmake-конфигурация идемпотентна).

## Тулчейн

`build/qt-linux-toolchain.cmake` (из `scripts/templates/`): `CMAKE_SYSTEM_NAME=Linux`,
`-DQT_UNIX_ON_ANDROID`, NDK clang. Хост-инструменты — macos Qt (`QT_HOST_PATH`,
`~/Development/Qt/6.10.3/macos`); host-тулы собственных сборок (`qsb`) кладутся в `out/host`
(`-DQT_ADDITIONAL_HOST_PACKAGES_PREFIX_PATH`).

## Конфигурация qtbase (важное)

- `-DINPUT_opengl=es2 -DFEATURE_vulkan=ON` (vulkan — только ради ABI Gui; рендер OpenGL),
- `-DFEATURE_widgets=ON` (нужно quickshell), dbus/sql/testlib/printsupport/eglfs/… — OFF,
- `-DFEATURE_pkg_config=ON`: Qt принудительно выключает pkg-config для Android — лечится флагом;
  `PKG_CONFIG` = `build/cross-pkg-config` (наш префикс + sysroot).
- `-DFEATURE_wayland=ON` + QtWaylandClient **прошит в дерево qtbase** (`src/qtbase/src/plugins/platforms/wayland`)
  — qtwayland собран внутри qtbase-build (`build/qtbase/lib/libQt6WaylandClient.so`), QPA `qwayland`
  перелинкован с `libEGLws.so` (патч-справка `scripts/patches/qtbase-wayland-egl-eglws.patch`).

## Грабли (уже наступили)

1. Qt **принудительно выключает pkg-config для Android** (`QtBuildRepoHelpers`: APPLE/ANDROID/WASM →
   `pkg_config_enabled=OFF`). Лечится `-DFEATURE_pkg_config=ON`; env `PKG_CONFIG` = обёртка
   `build/cross-pkg-config` (наш префикс + sysroot).
2. ECM `FindWayland.cmake` в тарболе qtbase **отсутствует** (FindWaylandScanner лежит, Wayland — нет):
   симлинк в `src/qtbase/cmake/3rdparty/extra-cmake-modules/find-modules/` на файл из host-Qt.
   Те же find-модули использует quickshell (`-DCMAKE_MODULE_PATH=...` в рецепте).
3. В коде фичи: `qt_feature("qtwaylandscanner" ... CONDITION ... NOT ANDROID)` — убрали `NOT ANDROID`
   (`src/tools/configure.cmake`); сканер собирается как хостовый инструмент.
4. Хостовый `qtwaylandscanner` собран вручную против macos-Qt (single .cpp, `-include arm_acle.h`)
   и оформлен как пакет `Qt6WaylandScannerTools` в `~/Development/Qt/6.10.3/macos/lib/{libexec,lib/cmake}`
   — иначе кросс-сборка ищет хостовый тул и падает. Потребители: qtbase-wayland, quickshell.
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
9. WaylandGlobalPrivate (модуль без заголовков) не создаёт `_sync_headers` цель, а wayland-плагин
   на неё ссылается — патч `QtSyncQtHelpers.cmake`: пустая цель создаётся всегда.
10. Итоговая конфигурация — **прямым cmake** (`qt_cmake_cfg` в env.sh), configure-скрипт
    теряет тулчейн на повторных прогонах.
11. Пересборка с переключением фичи (widgets OFF→ON) перетирает `qconfig.h`/qtcore-config →
    ninja пересобирает почти всё дерево qtbase (и потребителей после инсталла). Это штатно,
    но занимает время; qtdeclarative/qtshadertools пересобирать тоже (см. `scripts/build.sh`).

## На устройстве

Бинари — обычные PIE (`/system/bin/linker64`), JNI не нужен. Плагины Qt ставятся в `$R/plugins`
(platforms/wayland-shell-integration/wayland-graphics-integration-client/…), QML-модули — в `$R/qml`
(включая `$R/qml/Quickshell`). Дебаг: `QT_FORCE_STDERR_LOGGING=1`, `QT_DEBUG_PLUGINS=1`,
`QT_LOGGING_RULES=qt.qpa.*=true`, логи клиентов в `*.log` рядом с бинарями (`menu.sh`-паттерн).

## Быстрый чек-лист полного пересбора Qt

```sh
sh fetch2.sh                                   # src/qtbase, qtshadertools, qtdeclarative
./scripts/build.sh ws-egl qtbase qtshadertools qtdeclarative cli11 quickshell
sh scripts/deploy.sh                           # префикс целиком на устройство
sh powermenu/build.sh && sh powermenu/deploy.sh
```
