# statusbar — статусбар в android-стиле на quickshell

Постоянный layer-shell инстанс (layer Top, сверху экрана): слева часы, справа мобильная сеть /
wifi / аккумулятор. Иконки рисуются Canvas'ом (треугольник сигнала, дуги wifi, outline батареи),
никаких theme-иконок. Запускается из `hyprland.start` (`conf/hyprland-phone.lua` → `statusbar.sh`),
повторный запуск — no-op (не toggle). exclusive-zone отдаётся композитору — tiled-окна
не заходят под бар.

## Геометрия — из Android, не руками

`query-display.sh` (вызывается из deploy.sh, нужен живой system_server — обычный Android)
парсит `dumpsys display` — источник, которым пользуется сам Android:

| Что | Откуда | Было снято |
|---|---|---|
| высота бара | `DisplayCutout insets top` (= `statusBars` insets) | 161 px @1080 → **63** логических |
| вырез-«пилюля» | `boundingRect` cutout | центр x=540 (центр), 87 px → **x=210, ширина 34** |
| радиус углов | `RoundedCorners{[TopLeft radius=…` | 123 px @1080 → **48** логических |

Пересчёт: координаты Android ÷ `physicalPixelDisplaySizeRatio` (0.8035, Android живёт в
1080×2404, панель 1344×2992) ÷ scale 3.2 композитора → логические пиксели сессии.
Результат кладётся в `display.json` на устройстве; `shell.qml` читает через FileView,
без файла — дефолты те же числа.

## Данные

| Иконка | Источник | Живёт в Hyprland-сессии? |
|---|---|---|
| часы | `SystemClock` (quickshell) | ✅ |
| аккумулятор | `/sys/class/power_supply/battery/{capacity,status}` (FileView, опрос 5 с) | ✅ |
| wifi | `/proc/net/wireless` → уровень wlan0 dBm → 4 деления (FileView, 5 с) | ✅ |
| мобильная сеть | `dumpsys telephony.registry` → `mVoiceRegState`/`mOperatorAlphaLong`/`level` — те же поля, что у SystemUI (Process, 10 с) | ❌ нужен system_server; в сессии zygote остановлен → иконка тусклая без уровня |

## Нюансы

- `Quickshell.execDetached`/`QProcess::startDetached` на bionic не работает; **трекаемый**
  `Process` работает после `-DFEATURE_forkfd_pidfd=OFF` в qtbase: с pidfd-forkfd QProcess
  запускает ребёнка через vfork, а тяжёлый child-код Qt (execvp) в bionic-vfork падает
  (FailedToStart). Обычный fork — ок.
- Команды для `Process` — только абсолютные пути (`/system/bin/sh`).
- `display.json` обновляется при живом Android: `sh statusbar/query-display.sh` (SCALE=3.2
  по умолчанию, можно переопределить).

## Запуск

```sh
sh statusbar/deploy.sh          # при живом Android снимет display.json
# бар стартует с Hyprland (hyprland.start); руками:
adb shell "su -c 'sh /data/local/tmp/hypr/statusbar/statusbar.sh'"
```
