-- Hyprland на телефоне (Pixel 10 Pro XL: панель 1344x2992, тач, без клавиатуры и мыши).
-- Минимум для первого запуска: масштаб, без анимаций/теней/размытия (они дороги для GLES на этом GPU).
-- Управление пока через adb (hyprctl в этой сборке нет): pkill -TERM -x Hyprland — выход в Android.

hl.monitor({
    output   = "",        -- единственный выход (DSI-панель)
    mode     = "preferred",
    position = "auto",
    scale    = 3.2,       -- 1344x2992 -> 420x935 логических пикселей; 3 не делит 2992 нацело -> Hyprland
                          -- показывает notification «Invalid scale … suggestion 3.2»
})

hl.env("XCURSOR_SIZE", "24")
hl.env("HYPRCURSOR_SIZE", "24")

-- Обои: hyprpaper (layer-shell). Конфиг и файл — $XDG_CONFIG_HOME/hypr/{hyprpaper.conf,wallpaper.jpg}.
hl.on("hyprland.start", function()
    hl.exec_cmd("hyprpaper")
end)

-- Оболочка (quickshell, один процесс): статусбар и power-меню — два layer-shell.
hl.on("hyprland.start", function()
    hl.exec_cmd("sh /data/local/tmp/hypr/shell/shell.sh")
end)

-- Удержание питания → показать power-меню (если уже открыто — ничего). Короткое нажатие пока ничего не делает.
hl.bind("XF86PowerOff", hl.dsp.exec_cmd("/data/local/tmp/hypr/shell/shell.sh powermenu"), { long_press = true, locked = true })

-- Скриншот: громкость+ и питание, громкость- и питание, обе громкости.
-- Вторая клавиша может прийти любой, поэтому оба порядка.
local screenshot = hl.dsp.exec_cmd("/data/local/tmp/hypr/shell/shell.sh screenshot")
hl.bind("XF86AudioRaiseVolume + XF86PowerOff", screenshot, { locked = true })
hl.bind("XF86PowerOff + XF86AudioRaiseVolume", screenshot, { locked = true })
hl.bind("XF86AudioLowerVolume + XF86PowerOff", screenshot, { locked = true })
hl.bind("XF86PowerOff + XF86AudioLowerVolume", screenshot, { locked = true })
hl.bind("XF86AudioRaiseVolume + XF86AudioLowerVolume", screenshot, { locked = true })
hl.bind("XF86AudioLowerVolume + XF86AudioRaiseVolume", screenshot, { locked = true })
hl.permission({ binary = "/data/local/tmp/hypr/bin/quickshell", type = "screencopy", mode = "allow" })

hl.config({
    debug = {
        enable_stdout_logs = true, -- весь лог — в hyprland.log лаунчера
        disable_logs       = false, -- иначе после загрузки конфига LOG() Hyprland молча выбрасывается (дефолт true!)
        disable_time       = false, -- таймштампы в логе
    },
    general = {
        gaps_in     = 2,
        gaps_out    = 4,
        border_size = 2,
        layout      = "master",
    },
    decoration = {
        rounding = 12,
        shadow   = { enabled = false },
        blur     = { enabled = false },
    },
    animations = {
        enabled = false,
    },
    master = {
        new_status = "slave",
    },
    misc = {
        disable_hyprland_logo = true,
        background_color      = "rgb(10101a)",
    },
    cursor = {
        hide_on_touch = true,
    },
    input = {
        repeat_delay = 700, -- порог long_press для кнопки питания (как у Android)
    },
})

-- Бар и power-меню — layer-shell: рамки/скругления композитора на них не рисуются,
-- window-правило как у xdg-окон не нужно (см. shell/shell.qml).
hl.window_rule({
    name        = "hypr-vsync-noframe",
    match       = { class = "^hypr-vsync$" },
    border_size = 0,
    rounding    = 0,
})
hl.window_rule({
    name        = "hypr-tear-noframe",
    match       = { class = "^hypr-tear" },
    border_size = 0,
    rounding    = 0,
})
