# powermenu — power-меню сессии на quickshell

Power-меню в стиле long-press кнопки питания Android: тёмный скрим на весь экран,
вертикальный стек скруглённых кнопок (Выйти в Android / Перезагрузка / Выключение / Отмена).
**Перебазирован с самописного QQuickView-клиента (hypr-menu, удалён) на quickshell** —
единую базу оболочки: вся обвязка (окно, ввод, процессы) — из `Quickshell`/`Quickshell.Io`,
своих плагинов нет вообще (`shell.qml` — чистый QML).

```
Qt Quick → RHI/OpenGL → стоковый wayland-egl QPA → ws-egl шим (libEGLws.so, ../ws-egl/)
→ eglGetPlatformDisplay(WAYLAND) → fake ANativeWindow → вендор EGL (PowerVR)
→ AHardwareBuffer → linux-dmabuf → Hyprland. Zero-copy.
```

Окно — `PanelWindow` (wlr-layer-shell): слой `Overlay` на весь экран,
`keyboardFocus: Exclusive` (граб клавиатуры), namespace `quickshell:powermenu`.
Layer-shell не рисует рамок/скруглений — старое window-правило `hypr-menu-noframe` не нужно.
Действия — `Quickshell.execDetached()`: `pkill start-hyprland` (выход), `setprop sys.powerctl …`.

Открывается удержанием кнопки питания (`conf/hyprland-phone.lua`: `XF86PowerOff`, long_press)
или с adb. Логика `powermenu.sh` — **toggle**: живой экземпляр закрывается, иначе открывается
(через IPC quickshell, `qs -p <config> list/kill`):

```sh
adb shell "su -c 'sh /data/local/tmp/hypr/powermenu/powermenu.sh'"
```

## Состав

| Файл | Что |
|---|---|
| `shell.qml` | вся оболочка меню: `ShellRoot` → `PanelWindow` → скрим + 4 кнопки; размеры старого main.qml (btnH 52, btnW 302, fontLbl 16, fontIcon 20, radius 13) сохранены |
| `powermenu.sh` | env устройства (тот же набор, что у menu.sh: `QT_PLUGIN_PATH`, `QML_IMPORT_PATH`, ws-egl, шрифты) + XDG-каталоги quickshell + toggle через `qs` IPC |
| `build.sh` | пересборка quickshell в стеке (`scripts/build.sh quickshell`) |
| `deploy.sh` | push `shell.qml` + `powermenu.sh` + шрифтов в `$R/powermenu/` (сам quickshell едет `scripts/deploy.sh`) |

## Quickshell в стеке

Рецепт: `scripts/pkg/quickshell.sh` (v0.3.2), исходники `src/quickshell` (`sh fetch2.sh`).
Хост-зависимости: CLI11 (`scripts/pkg/cli11.sh`), wayland-scanner (`out/host/bin`),
qtwaylandscanner (host Qt, `Qt6WaylandScannerTools`).

Qt собран с `-DFEATURE_widgets=ON` (требование quickshell;Widgets пригодится и другим
элементам оболочки). Включённые модули: **WAYLAND** (layer-shell, session-lock,
toplevel-management) + **HYPRLAND** (IPC, global shortcuts, focus grab, surface extensions)
— это API оболочки; всё десктопное выключено (X11, I3, dbus-сервисы, pipewire, bluetooth,
screencopy, jemalloc, crash-handler).

QML-модули quickshell ставятся в `$R/qml/Quickshell` (виден через `QML_IMPORT_PATH`),
бинарь — `$R/bin/quickshell` (симлинк `qs`, который ставит quickshell, deploy выкидывает —
висячий абсолютный).

## Действия сессии (встроенная IPC, без process'ов)

Все три действия идут через `Quickshell.Hyprland.dispatch` (сокет Hyprland → lua-диспетчер):

| Кнопка | Dispatch | Проверено |
|---|---|---|
| Выйти в Android | `hl.dsp.exit()` — штатный конец сессии; watchdog видит clean exit, trap `hyprland.sh` возвращает Android-стек | ✅ 06.12: SF/zygote снова running |
| Перезагрузка | `hl.dsp.exec_cmd("setprop sys.powerctl reboot")` | ✅ 06.12: uptime 2522 c → 87 c |
| Выключение | `hl.dsp.exec_cmd("setprop sys.powerctl shutdown")` | тот же путь, что reboot |
| Отмена / тап мимо | `Qt.quit()` | ✅ |

`hl.dsp.…` обязателен: IPC `dispatch <X>` в lua-Hyprland оборачивается в `hl.dispatch(<X>)`,
стоковый `dispatch exit` даёт Lua-ошибку (см. hyprland.log).

Дубль для CLI/биндов (встроенный `IpcHandler`, target `powermenu`):

```sh
qs -p /data/local/tmp/hypr/powermenu ipc call powermenu exit
```

## Грабли

- `INSTALL_QML_PREFIX` обязателен — без него quickshell **не устанавливает** QML-модули (только warning).
- `USE_JEMALLOC=OFF`: на Linux-личности он ON по умолчанию и требует `libjemalloc.pc`.
- `CRASH_HANDLER=OFF`: тянет cpptrace (FetchContent) — в стеке его нет.
- FindWaylandScanner — из ECM; в тарболе qtbase find-модули лежат в
  `src/qtbase/cmake/3rdparty/extra-cmake-modules/find-modules` (тот путь и подставлен в рецепт).
- `quickshell -p <dir>` ждёт `shell.qml` внутри каталога; kill/list по тому же `-p` работают через IPC.
- **`Quickshell.execDetached` не работает на bionic**: `QProcess::startDetached` молча возвращает
  false (проверено ipc-ping'ом с записью файла — файл не создаётся; PATH при этом в норме).
  Поэтому в конфиге нет ни одного process'а — только dispatch. Для трекаемых `Process` не проверено.
- IPC-фильтр инстансов идёт по **display** (`WAYLAND_DISPLAY`): `qs ipc`/`list` без него не видят
  живой инстанс (instance.lock хранит `wayland/wayland-1`). В powermenu.sh env полный — там ок.
- `HYPRLAND_INSTANCE_SIGNATURE` из adb/su не наследуется — powermenu.sh берёт каталог
  `$R/run/hypr/` с живым `hyprland.lock` (там лежат и мёртвые подписи старых запусков).
- Меню — toggle: повторный вызов `powermenu.sh` при живом инстансе его закрывает
  (признак живого — `"id"` в `list -j`; без `-j` `list` печатает «No running instances» в stdout).

## Проверка

- [x] quickshell собран в стеке (`scripts/build.sh quickshell`): `bin/quickshell` — aarch64 PIE под
      `/system/bin/linker64`, все DT_NEEDED закрываются префиксом (+ системные libEGL/libGLESv2);
      QML-модули `$R/qml/Quickshell/{core,Hyprland,Io,Wayland,Widgets,WindowManager,_Window}`
- [x] `shell.qml` проходит qmllint с кросс-модулями (`qmllint -I out/root/data/local/tmp/hypr/qml`) —
      только «Unqualified access» как в старом main.qml (внутренние id в inline component)
- [x] e2e на устройстве (06.12): layer-поверхность `quickshell:powermenu` (layer 3 Overlay) мапится,
      dmabuf 1344×2992 AB24 (плюс FBO 1680×3740 — fractional 3.2 Qt округляет до 4, как у hypr-vsync),
      процесс стабилен без ввода; тап по скриму → `cancel()` → чистый выход (ввод работает);
      toggle (kill/start) через IPC проверен в обе стороны
- [x] **Действия через встроенную IPC (06.12):** выход — `Hyprland.dispatch("hl.dsp.exit()")`:
      сессия завершается штатно, watchdog не рестартует, trap лаунчера возвращает Android
      (SF/zygote running). Перезагрузка — `dispatch hl.dsp.exec_cmd("setprop sys.powerctl reboot")`:
      устройство реально перезагрузилось (uptime 2522 c → 87 c). Выключение — тот же путь.
      Все три продублированы в `IpcHandler` (target `powermenu`) — вызываются через
      `qs -p <config> ipc call` без UI.
- [ ] скрин через `scripts/panel-record.sh`; тапы по кнопкам
- [ ] long-press bind: после рестарта композитора под новым конфигом (путь `powermenu/powermenu.sh`)
