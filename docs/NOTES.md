# hyprland-android — сборка и состояние

Цель: Hyprland (Wayland-композитор) напрямую на стоковом Android (bionic, root KernelSU), без Termux и контейнеров.
Путь A (договорены 03.12): **свой бэкенд aquamarine** — EGL/gralloc/AHardwareBuffer как в `../qmlshell/qpa-hwcdrm`,
вывод в KMS (`vs-drm`), ввод из `/dev/input`. Факты по железу — `../probe/FINDINGS.md`.

Порядок работ: 1) фундамент — стек под bionic, бинарь `Hyprland` стартует и падает лишь на отсутствии бэкенда;
2) бэкенд aquamarine; 3) ввод (тач как указатель, кнопки); 4) Wayland-клиенты (Qt + gralloc-буферы).

## Устройство сборки

| Где | Что |
|---|---|
| `fetch.sh`, `fetch2.sh` | загрузка исходников фиксированных релизов в `src/` (сделано 03.12) |
| `scripts/env.sh` | окружение: NDK r29 (`29.0.14206865`), API 35, префикс на устройстве `/data/local/tmp/hypr`, хелперы `meson_cfg/meson_do`, `cmake_cfg/cmake_do`, `at_cfg/at_do`, `host_meson_*`, `host_cmake_*` |
| `scripts/templates/*` | кросс-файл meson, тулчейн CMake, обёртки pkg-config (рендерятся в `build/`) |
| `scripts/build.sh [пакеты]` | сборка; рецепт пакета — `scripts/pkg/<имя>.sh` с функцией `build_<имя>` (`-` → `_`) |
| `scripts/patches/` | патчи исходников (в `src/` правим прямо в дереве, патч сохраняем сюда через `git diff`) |
| `build/<pkg>/`, `logs/<pkg>.log` | каталоги сборки и логи (полный вывод последнего прогона) |
| `out/root` + `/data/local/tmp/hypr` | staging-корень установки (DESTDIR) → потом на устройство |
| `out/host` | нативные инструменты: `wayland-scanner`, позже `hyprwayland-scanner` |

Запуск: `./scripts/build.sh` (всё по порядку) или `./scripts/build.sh glib cairo …` (отдельные пакеты).
Каталог с пробелами в пути автоматически подменяется симлинком `~/Development/hyprland-android`.

## Решения

- **libc++ общая** (`libc++_shared.so` из NDK r29; кладём в `lib/` рядом с остальными), как у Qt для Android.
- Префикс `/data/local/tmp/hypr` вшит в `.pc`, rpath (`$ORIGIN/../lib`) и пути данных; на устройстве достаточно
  `LD_LIBRARY_PATH=/data/local/tmp/hypr/lib`.
- meson: `system = 'linux'` (ядро Linux, bionic), хостовые инструменты ищутся через PATH.
- pkg-config (Homebrew pkgconf): для цели — только наш префикс через `PKG_CONFIG_SYSROOT_DIR=out/root`;
  **pkgconf добавляет sysroot-префикс ко всем переменным-путям** (`--variable=pkgdatadir` даёт путь на Mac — это нужно
  CMake-проектам), поэтому путь к хостовому `wayland-scanner` в `.pc` записан без каталога (ищется в PATH).
- Зависимости Hyprland 0.57.2, отсечённые по решению от 03.12: строим честно GLib/pango/cairo/…; патчами убираем
  `librsvg`, `libmagic`; заглушки вместо `libcanberra`, `libei/libeis`, `libXcursor`, `libuuid`, `gbm`, `libudev`,
  плюс пустые `librt.a`/`libpthread.a` (bionic держит эти символы в libc). `seatd`/libseat в ORDER нет:
  Android-бэкенд aquamarine их не линкует.

## Грабли (уже наступили)

1. meson 1.12: секция кросс-файла — `[host_machine]` (с подчёркиванием); `[host-machine]` молча игнорируется,
   и хостом становится macOS (библиотеки получаются `.dylib`-имен).
2. meson 1.12: в `[built-in options]` кросс-файла нельзя задать `install_rpath` («Unknown option») — rpath через `cpp_link_args`.
3. В meson 1.12 нет секции `[native binaries]`: нативные зависимости ищутся тем же pkg-config, что и целевые.
4. wayland 1.26 при кросс-сборке требует `wayland-scanner.pc` с версией, совпадающей с проектом → хостовый
   wayland строится первым, его `.pc` кладётся в целевой префикс (`pkg/wayland-host.sh`).
5. Путь с пробелами ломает autotools («unsafe srcdir value»).

## Состояние (05.12, ночь)

- [x] **quickshell (06.12): база оболочки собрана; hypr-menu перебазирован на неё (→ powermenu).**
      quickshell v0.3.2 в стеке (`scripts/pkg/quickshell.sh`, Qt6 Widgets ON в qtbase — требование
      quickshell; CLI11 добавлен). Включены WAYLAND (layer-shell/session-lock/toplevel) + HYPRLAND
      (IPC/shortcuts/focus-grab/surface-ext); X11/I3/dbus-сервисы/pipewire/bt/screencopy/jemalloc/crash-handler — OFF
      (нет в стеке или не нужно). QML-модули → `$R/qml/Quickshell`, бинарь → `$R/bin/quickshell`
      — **собран** (aarch64 PIE под /system/bin/linker64; все DT_NEEDED из префикса/системы).
      `powermenu/shell.qml` — чистый QML (PanelWindow overlay + keyboardFocus Exclusive +
      Quickshell.execDetached для pkill/setprop): **своих плагинов и C++ нет вообще**,
      session.cpp/jnishim-era обвязка удалена. Грабли: INSTALL_QML_PREFIX обязателен (иначе
      QML-модули не ставятся), USE_JEMALLOC=OFF (нет libjemalloc), FindWaylandScanner из ECM-модулей qtbase,
      а также `qs -p … list` печатает «No running instances» в stdout — toggle в powermenu.sh
      смотрит `"id"` в `list -j`.
      На устройстве (06.12): layer 3 Overlay мапится, dmabuf 1344×2992 AB24 крутится, процесс
      стабилен; тап по скриму закрывает меню (ввод работает); toggle проверен в обе стороны.
      **Действия — вся IPC, ни одного process'а:** exit = `Hyprland.dispatch("hl.dsp.exit()")`
      (штатный конец сессии — гипотеза подтверждена: watchdog видит clean exit, trap лаунчера
      возвращает Android); reboot/shutdown = `dispatch hl.dsp.exec_cmd("setprop sys.powerctl …")` —
      reboot реально перезагрузил устройство (uptime 2522→87 c). Дубли в IpcHandler (target
      `powermenu`) — `qs -p <config> ipc call powermenu <fn>` работает.
      Грабли: INSTALL_QML_PREFIX обязателен; `Quickshell.execDetached` на bionic молча не работает
      (QProcess::startDetached=false — потому process'ов в конфиге нет вовсе); IPC-фильтр инстансов
      по WAYLAND_DISPLAY; `HYPRLAND_INSTANCE_SIGNATURE` из su не наследуется (powermenu.sh берёт
      по живому hyprland.lock); toggle — только по `"id"` из `list -j` (stdout-сообщение ловится
      как ложный позитив).
      Осталось: скрин, тапы по кнопкам, рестарт композитора под новый bind-путь.
      Документация Qt-сборки переехала из hypr-menu/README в `docs/qt-linux-bionic.md`.
- [x] Весь стек зависимостей собран (56 .so)
- [x] aquamarine с бэкендом Android
- [x] Hyprland собирается и работает на устройстве: рендер, ввод (тач→указатель), PAGE_FLIP-цикл 120 fps
- [x] **Фикс (05.12): зависание цепочки кадров.** `scheduleFrame` откладывал кадр, пока flip в полёте, но на
      завершение флипа (`onFlip`) кадр никто не перевыдавал → композитор «замирал» до следующего input-а
      (уведомления не анимировались, прогрессбар двигался только под пальцем). Фикс: в `onFlip` после present,
      если `needsFrame` стоит (`scheduleFrame` был отложен), выдаём frame event — как стоковый DRM-бэкенд
      (CommitThread frameReady → events.frame). Проверено: уведомление рендерится ровно 120 fps без касаний,
      по истечении — чистый VFR-простой.
- [x] **Фикс (05.12): логи.** `debug.disable_logs` в этом Hyprland по умолчанию **true** — после загрузки конфига
      все LOG() Hyprland молча выбрасываются, в runtime-логе остаются только строки aquamarine (у них свой
      CLoggerConnection в обход CLogger::log). В `conf/hyprland-phone.lua`: `disable_logs=false`,
      `enable_stdout_logs=true`, `disable_time=false`. Логер (hyprutils) на Android флушит файл построчно.
- [x] scale 3 → 3.2: 2992/3 не делится нацело → notification «Invalid scale» каждые 5 с (то самое «уведомление
      об ошибках» с прогрессбаром).
- [x] **DMABUF (05.12): композитор оживлён.** PowerVR EGL (DXT-48-1536, GLES 3.2) НЕ заявляет
      `EXT_image_dma_buf_import` и не даёт `eglQueryDmaBufFormatsEXT`, но реальный импорт
      `eglCreateImageKHR(EGL_LINUX_DMA_BUF_EXT)` работает (пробник). Патч `OpenGL.cpp::initDRMFormats`:
      тестовый импорт (64×64 AHardwareBuffer → fd → EGLImage) → при успехе форсим ext-флаги и строим таблицу
      форматов {ABGR8888, XBGR8888, RGB565} × {LINEAR, INVALID} (BGRA-варианты из NDK выделить нельзя — не
      рекламируем); `getModsForFormat` без query теперь отдаёт LINEAR вместо nullopt (раньше выкидывал все
      форматы). Отключить: `HYPR_ANDROID_NO_DMABUF=1`. Клинкалось: `nativewindow` в Hyprland/CMakeLists.
      ⇒ linux-dmabuf v5 + MesaDRM биндятся, клиенты могут слать dmabuf.
- [x] **ws-egl (05.12, ночь): Wayland EGL-платформа из libhybris — GPU-клиенты без самописного пути.**
      Вендор `ws-egl/upstream/` (libhybris master 7079712 — тот же коммит тянет UBports packaging;
      их патчи — только hook-слой для glibc-хостов, нам не нужны). Обёртка `libEGLws.so`
      (egl.c/ws.c verbatim) публикует `EGL_PLATFORM_WAYLAND`, вендор грузится через
      `android_dlopen("libEGL.so")`; ws-модуль `eglplatform_wayland.so` — фейковый ANativeWindow
      поверх wl_surface, буферы — `hybris_gralloc_*` → AHardwareBuffer (same vendor gralloc снизу),
      транспорт — linux-dmabuf вместо Mir-ового android_wlegl (единственная смысловая дельта).
      Пробник `wsegl-probe` на живом Hyprland: вендор принял окно, 90 кадров GLES 3.2 (PowerVR DXT),
      композитор импортировал dmabuf (AB24/LINEAR), пиксели на панели — `logs/device/ws-probe/panel-last.png`.
      Грабли: soname обёртки ≠ libEGL.so (DT_NEEDED системного libGLESv3); sync_wait через poll,
      не через dlsym(RTLD_DEFAULT) — рекурсия; eglCreateWindowSurface ждёт wl_egl_window*, не wl_surface.
      Детали — `ws-egl/{README,PROVENANCE}.md`. Следующий шаг: hypr-menu на стоковый wayland-egl QPA.
- [x] **hypr-menu-egl (05.12, ночь): стоковый wayland-egl QPA работает.** qt-plugin-wayland-egl
      (из нашего qtbase-build, 6.10 client-egl живёт в qtbase) перелинкован с libEGLws.so
      (импортированный таргет вместо EGL::EGL — патч-справка scripts/patches/qtbase-wayland-egl-eglws.patch).
      Новый бинарь `hypr-menu-egl` (main_qpa.cpp: QGuiApplication + QQuickView, FullScreen,
      jnishim; QT_QPA_PLATFORM=wayland) — RenderControl/waylandwm/qpa-headless не участвуют.
      На устройстве: QSGRenderThread крутит кадры, композитор принимает fullscreen dmabuf
      1344×2992 AB24/LINEAR, панель показывает полное меню с кириллицей —
      `logs/device/ws-probe/menu-egl-settled.png`.
- [x] **hypr-menu: старые пути удалены (05.12, ночь).** waylandwm.cpp, main (RenderControl),
      main_legacy (software), qpa-headless — в git-истории. Остался один бинарь `hypr-menu`
      на стоковом wayland-egl QPA (бывш. hypr-menu-egl); menu.sh без режимов, деплой без
      лишнего. menu.sh теперь всегда pkill перед стартом (stale-клиент переживает рестарт
      композитора: idle → dispatch не вызывается → смерть wl_display не замечает).
      Грабли шима — `ws-egl/README.md`.
- [x] **QML на абсолютных логических пикселях (05.12, ночь).** Диагноз: скейл один (не два) —
      Qt отдаёт QML логические 420×935 (DPR=3.2 от fractional-scale композитора), буфер создаёт
      1344×2992. Старые `max/min`-константы (`max(40, h/58)` и т.п.) были абсолютами из
      физической системы координат старого пути (DPR=1 форсирован) → при логических координатах
      шрифт ×2.5 крупнее макета, «Перезагрузка» резалась краем кнопки. Шим вне истории.
      Замена: простые числа под 420×935 (btnH 52, btnW 302, fontLbl 16, fontIcon 20, radius 13,
      spacing 17, border 1) — пропорции воспроизводят старый вид. Проверено записью панели:
      `logs/device/ws-probe/menu-abs-px.png` — текст влезает во все кнопки.
- [x] **тач нативный (05.12, ночь): touch-as-pointer хак удалён.** aquamarine Android-бэкенд
      эмулировал указатель первым пальцем (`AQUAMARINE_TOUCH_AS_POINTER=1` по умолчанию) —
      с багом: на TOUCH_UP libinput не даёт координат, warp улетал в (0,0) перед отпусканием
      → release вне кнопки → клик не завершался (подсветка без клика — тот самый симптом).
      Хак удалён целиком (клиент — стоковый Qt, wl_touch обрабатывает сам): палец → libinput
      → ITouch → Hyprland → wl_touch → Qt MouseArea. Проверено: `synaptics_tcm_touch touch=true`,
      тап по «Отмена» — down+up, клик, Qt.quit(), меню закрылось чисто.
      Наблюдение: digitizer даёт ghost-слот (slot0+slot1 на один тап) — пока не мешает.
      «0 реакции» при пост-таповых тыках — это уже закрытое меню/пустой десктоп (обоев нет).
- [x] **формат свопчейна (06.12): тиринг + застывший кадр после выхода из меню.** Аллокатор
      молча подменял XRGB8888 (первый формат Hyprland `trySetFormat`) на RGBX AHB и отдавал
      fourcc XBGR8888. `ensureBufferPresent` видел mismatch на каждом кадре, `next()+rollback()`
      ставил в commit СЛЕДУЮЩИЙ слот свопчейна, а не только что нарисованный: в scanout уходил
      старый буфер, а GL писал в тот, что уже на панели → горизонтальный разрыв (spinner «телепортируется»,
      верх/низ разные кадры). На VFR последний PAGE_FLIP после Qt.quit() нёс соседний слот с меню —
      процесс мёртв, картинка жива. Фикс: аллокатор отказывает в XRGB/ARGB (только ABGR/XBGR/RGB565
      1:1); Hyprland проваливает test на XRGB и берёт XBGR. Workaround `damageEntire+scheduleFrame`
      в ensureBufferPresent откатан (он как раз крутил этот mismatch каждый кадр).
- [x] **vsync/тир панели (06.12): GPU PAGE_FLIP без ожидания fence.** После фикса формата линия
      в hypr-vsync всё ещё ломалась ступенькой — и на Qt, и на tear-egl (wayland-egl без Qt),
      и на tear-shm (wl_shm, без EGL). Значит композитор: `drmModePageFlip` у vs-drm не ждёт
      implicit GEM-fence у AHardwareBuffer, панель читает буфер, пока GPU его ещё пишет.
      Фикс: Hyprland после кадра экспортирует EGL native fence (`EGL_ANDROID_native_fence_sync`);
      aquamarine `poll()` этого fd перед PAGE_FLIP. Кадр стартует с vsync, не через idle
      (idle давал 4–8 мс дыру → лок 60 Гц). Проверено: 120/120 коммитов с fence, miss=0,
      wait ~15 µs–3 мс. `tear-egl` 115–119 FPS / композитор 116–120 flips/s, линия ровная.
      `hypr-vsync` (Qt) держит ~60: лишний dmabuf 1680×3740 (scale 3.2 округляется до 4).
      `debug.damage_tracking` оставлен дефолт 2. Клиенты: `hypr-vsync/`, `ws-egl/test/tear-{egl,shm}`.
      Запись кадров: `scripts/vsync-record.sh` (нужен `AQ_PANEL_RECORD` у Hyprland).
- [x] **qtbase пересобран с vulkan ON — стаб удалён (05.12, ночь).** Gui экспортирует
      397 vulkan-символов (`QRhiVulkanInitParams::preferredInstanceExtensions` на месте),
      ABI совпал с пребилдом Quick — `libqt-vulkan-abi-stub.so` удалён из сборки, деплоя
      и устройства. Гибридный Qt больше не требует ни одного стаба. Попутно: vulkan-server
      плагин qtbase при GLES не знает `GL_RGBA8` — in-tree дефайн 0x80E1. Рендер остаётся
      OpenGL (wayland-egl); регрессия на панели отсутствует (`menu-vulkan-gui.png`).
- [~] **hypr-menu GPU-рендер (05.12, вечер): работает по записи панели; глазами на экране и тапами НЕ проверено.**
      Клиентская стена — сам драйвер: единственный железный путь Qt 6.10 — `wayland-egl`, требует EGL-платформу
      Wayland, которой у PowerVR Android EGL нет (только `EGL_KHR_platform_android`). Решение (архитектуру не менял):
      свой wayland-клиент (`hypr-menu/waylandwm.cpp`: xdg-shell, linux-dmabuf v3, viewporter + fractional-scale,
      wl_seat) + QQuickRenderControl → RHI/OpenGL → текстура = EGLImage буфера AHardwareBuffer → wl_buffer →
      Hyprland импортирует. QPA-плагин `hyprheadless` (собирать против НАШИХ заголовков qtbase), `hypr-menu-sw` —
      software-резерв. Копий пикселей в этом пути нет.
      Что было сломано (жалоба: «тёмное, мерцает, вверх ногами») — причины, найденные записью панели:
        «вверх ногами» — GL рисует снизу вверх, dma-buf ждёт строку 0 = верх → `rt.setMirrorVertically(true)`;
        «тёмное и мерцает» — коммитился буфер, в который ничего не нарисовано (`sync()==false`), кадры чередовались
          меню/пустой скрим; плюс рендер в буфер, который ещё показывает композитор;
        «мыло + обрезанный текст» — буфер 408×923 растягивался ×3.2 → fractional-scale + viewporter: буфер =
          ceil(logical×3.2), QML в физических пикселях (так он и написан).
      Проверено записью кадров панели — того, что уходит в PAGE_FLIP (`AQ_PANEL_RECORD`): итоговый кадр
      `docs/img/panel-final.png`; появление плавное; статичное окно не перерисовывается.
      НЕ проверено: тапы (wl_seat → QMouseEvent, ввод умножается на scale), `hypr-menu-sw` с новым QML.
      Инструменты: `sh scripts/menu-test.sh --no-deploy` (рестарт Hyprland с записью) → `sh scripts/panel-record.sh`
      (запуск меню + отчёт по кадрам + PNG), `--no-start --poke` (снять уже открытое окно), `HYPR_MENU_DEBUG=1` —
      кадры клиента. PNG из прореженных строк вводит в заблуждение («текст вверх ногами») — смотреть `panel-last.png`
      из panel-record.py (строки восстановлены) или полные кадры.
      Открытое:
        • frame callback приходит не по vsync: ГИПОТЕЗА — наш `scheduleFrame` ставит needsFrame=true даже при
          skipped, из-за чего `shouldRenderMonitor()` истинно в onPresented и Hyprland шлёт callbacks только на
          кадре без damage; ждущий клиент виснет до постороннего кадра. Клиент обходит (таймаут callback 24 мс +
          собственный pacing 8 мс), в бэкенде не чинил.
        • `glFinish()` перед commit — вместо явной синхронизации (Hyprland: «DRM no syncobj support»).
        • окно мапится невидимым ~340 мс (settle размера/масштаба + прогрев прозрачного слоя Quick), затем fade ~120 мс.
        • конфиг на устройстве (`$R/home/.config/hypr/hyprland.lua`) deploy НЕ обновляет — правило
          `hypr-menu-noframe` внесён вручную (cp из `share/hypr`).
        • мусор на устройстве: `/data/local/tmp/hypr-menu-buggy`, `/data/local/tmp/dltest`, `rec.*.raw`.
- [ ] Курсор: hyprcursor/XCursor темы нет («Hyprcursor failed loading theme ""») — курсор невидим/пустой;
      прилично для тача, но для отладки полезен видимый курсор.
- [ ] «NO PREFERRED MODE»: у DSI-коннектора ни один режим не помечен PREFERRED — Hyprland берёт первый
      доступный. Можно в бэкенде помечать лучший режим флагом при сканировании.
- [ ] `flip complete seq=0` всегда: vs-drm отдаёт seq=0 → presentation feedback для клиентов врёт (не критично,
      клиентов пока нет). Первый флип после SETCRTC идёт ~850 мс (панель просыпается), дальше 3–6 мс.

- [x] **Лаунчер (05.12): `app-launcher/`** — APK без Gradle (aapt2+javac+d8+apksigner, build.sh --install).
      Кнопка «Запустить» → `su -c 'env … setsid sh hyprland.sh … &'`; галочки HYPR_TIMEOUT / TOUCH_AS_POINTER /
      HYPR_NO_TAKEOVER; статус Hyprland+Android опрашивается раз в 2 с; кнопки SIGTERM / лог / restore.sh.
      root через SukiSU: su скрыт от неодобренных приложений (exec даёт ENOENT) — после выдачи профиля Superuser
      работает; в приложении su ищется по путям `/system/bin/su`, `/system/xbin/su`, `/data/adb/ksu/bin/su`.
      Приложение гибнет вместе с zygote при захвате дисплея — так и задумано (скрипт detached, setsid).
      E2E-проверено: запуск из приложения → захват → 120fps → HYPR_TIMEOUT=60 → возврат Android (rc=0).

- [x] **hypr-menu (05.12):** QML power-меню как Wayland-клиент. Первый прогон не стартовал
      (`CANNOT LINK` на `QRhiVulkanInitParams::preferredInstanceExtensions` — наш Gui без vulkan,
      Quick из qmlshell с vulkan). Плюс JNI без VM, Android QFactoryLoader не видит xdg-shell
      в подкаталоге, `pgrep -f` совпадал сам с собой. Разбор: `docs/hypr-menu.md`.
      Проверено: окно `hypr-menu` мапится и получает focus.

### Хронология прогона 3 (после фикса, 21:50:01–21:51:01, runtime-лог logs/device/run3.log)

- 21:50:01 старт → master: true, режим 1344x2992@120 (кртц был неактивен, панель проснулась)
- SETCRTC → первый PAGE_FLIP → ~850 мс до первого завершения флипа (панель/driver один раз)
- 21:50:03–21:50:17: notification про scale рендерится **ровно 120 fps** (кадры без input), истёк → 2 кадра на
  уборку → полный простой без ошибок
- ввод: тач-event'ы (500=DOWN, 502=MOTION) → warp указателя → damage → кадры; цепочка не рвётся

## Старое состояние (04.12, вечер)

- [x] Весь стек зависимостей собран (56 .so): wayland, glib → pango/cairo, libdrm/libinput/libseat/libxkbcommon/…,
      hypr* библиотеки, glslang, re2+abseil, lua 5.5, заглушки (canberra, eis, xcursor, uuid, gbm, **мини-libudev**, .pc для glesv2/egl)
- [x] **aquamarine с бэкендом Android** (`src/aquamarine/src/backend/android/`, `src/allocator/Android.cpp`, опция `AQUAMARINE_ANDROID`):
      KMS (legacy SETCRTC + PAGE_FLIP, событие vsync в цикле опроса), libinput path-бэкенд, аллокатор AHardwareBuffer → dmabuf
- [ ] Hyprland: патчи (бэкенд ANDROID в списке, EGL_DEFAULT_DISPLAY, без hyprctl/start/xwayland/systemd) — сборка в процессе
- [ ] Деплой (`scripts/deploy.sh`), лаунчер `launcher/hyprland.sh`, аварийный выход `launcher/keywatch.c`, конфиг `conf/hyprland-phone.lua`
- [ ] Первый запуск на устройстве

Решения по бэкенду (шаг 2):
- Буфер = AHardwareBuffer (RGBA_8888, usage `GPU_SAMPLED_IMAGE|GPU_COLOR_OUTPUT|CPU_READ_OFTEN` + `COMPOSER_OVERLAY` для scanout) → LINEAR;
  для рендерера это dmabuf (fd[0] из native handle, stride*4, модификатор LINEAR) — импорт `EGL_LINUX_DMA_BUF_EXT` работает
  (пробник `probe/egl-import-test`), Hyprland на импорте не патчится. KMS: `PRIME_FD_TO_HANDLE` + `ADDFB2`.
- Вывод: один выход на первый подключённый коннектор (DSI). Если CRTC активен (SurfaceFlinger ещё жив) — берём его режим,
  иначе предпочитаемый режим панели. `commit()`: SETCRTC (первый кадр/смена режима) или PAGE_FLIP; пока flip висит — ждём (≤250 мс).
  Программный курсор (плоскости курсора нет). `scheduleFrame` не будит Hyprland, пока кадр в полёте.
- Ввод: libinput через наш `scripts/stubs/libudev` (sysfs, ID_INPUT_* по capabilities). gpio_keys (громкость/питание) libinput
  не считает клавиатурой (нет KEY_Q..KEY_P) — кнопки в Hyprland не попадают; аварийный выход делает `keywatch` (evdev напрямую).
  `AQUAMARINE_TOUCH_AS_POINTER=1` — первый палец двигает виртуальный указатель.

Грабли продолжение:
9. Файл `version` в корне дерева Hyprland перекрывает стандартный `<version>` libc++ (он включается из `<string>`/`<limits>`):
   корень дерева можно добавлять только как quote-include (`-iquote`), не `-I`.
10. CMake `FindOpenGL` на Android требует `OPENGL_INCLUDE_DIR` (GL/gl.h) даже для `COMPONENTS GLES3` — в тулчейне
    `scripts/templates/toolchain.cmake.in` переменные OPENGL_* заполнены из sysroot заранее.
11. meson-проекты с `werror=true` в default_options: `-Dwerror=false` в командной строке.
12. xkeyboard-config ≥2.49 ставится в `share/xkeyboard-config-2` (не `share/X11/xkb`); libxkbcommon собран с этим путём.
13. apt-подобных «обязательных» тестов в aquamarine нет: `tests/` (CommitThread) тянут DRM-бэкенд — отключены с `AQUAMARINE_ANDROID`.
14. macOS `env` не умеет `-u` `env` не умеет `-u` — для хостовых сборок функция `host_env` (env.sh).
7. Каталог исходников пакета можно задать `pkgdir=` (абсолютный или относительно `src/`), например `pkgdir=$SCRIPTS/stubs`.
8. glaze: `-Dglaze_DEVELOPER_MODE=OFF -DBUILD_TESTING=OFF`, иначе собирает fuzzing-тесты с libFuzzer.
15. **glibc-сессия: клиент из adb-шелла без mount-namespace сессии не живёт.** launch.sh монтирует
    /system /vendor /apex /data/media в приватном mount-namespace; голый chroot из adb их не видит →
    libhybris не находит вендорный libEGL.so («library "libEGL.so" not found», Qt — «Failed to create RHI
    (backend 2)»), окно мапится и умирает через ~45 мс. hypr-vsync «не запускался на реальном экране»
    именно поэтому (запуск vsync.sh из adb). Фикс: `nsenter -t <pid Hyprland> -m` перед chroot —
    `hypr-vsync/vsync.sh`, `pixel-test/pixel.sh`. Диагностика: `pixel-test/run-probe.sh` (egl-probe по шагам:
    glvnd → вендор → android_dlopen → WAYLAND-дисплей; внутри ns всё проходит).
16. **Скриншоты quickshell из chroot.** Screenshot.qml пишет в /data/media/0/Pictures/Screenshots;
    без bind /data/media в launch.sh `saveToFile` возвращает false (захват успешен, файла нет).
    Bind добавлен в launch.sh (`mount --bind /data/media` — без рекурсии, rootfs живёт в /data/local/tmp).

### План бэкенда aquamarine (шаг 2), из изучения исходников

- Точка входа: `CBackend::create()` (`aquamarine/src/backend/Backend.cpp`) — добавить `AQ_BACKEND_ANDROID`;
  там же аллокатор жёстко `CGBMAllocator::create(fd)` для любого `drmFD() >= 0` — заменить на `preferredAllocator()`.
  Hyprland (`src/Compositor.cpp:316`) запрашивает HEADLESS (mandatory) + DRM + WAYLAND — на Android добавить ANDROID.
- Шаблон бэкенда — `Headless.cpp` (самый простой полный), интерфейс — `IBackendImplementation` (Backend.hpp).
- Из сборки aquamarine убрать: `src/backend/drm/*`, `Session.cpp` (libseat+udev), `Wayland.cpp`, `allocator/GBM.cpp`.
- Hyprland импортирует буферы через `eglCreateImageKHR(EGL_LINUX_DMA_BUF_EXT)` (OpenGL.cpp `bindAquamarineBuffer`) —
  EGL этой PowerVR не заявляет `EXT_image_dma_buf_import` → нужен импорт через `EGL_NATIVE_BUFFER_ANDROID`
  (`AHardwareBuffer_to_ANativeWindowBuffer` из libnativewindow по dlsym), как в `qmlshell/qpa-hwcdrm`.
- EGL-дисплей Hyprland создаёт через `EGL_PLATFORM_GBM/DEVICE` (`initEGL`) — на Android нужен `EGL_DEFAULT_DISPLAY`.
