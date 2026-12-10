-- Hyprland на телефоне (Pixel 10 Pro XL), glibc-rootfs-сессия (Arch ARM + libhybris + glvnd).
-- Отличия от bionic-конфига (conf/hyprland-phone.lua): пути внутри chroot —
-- шелл и quickshell из rootfs (/usr/share/hypr/shell, /usr/bin/qs), bionic-домик
-- /data/local/tmp/hypr внутрь chroot не монтируется.

hl.monitor({
    output   = "",        -- единственный выход (DSI-панель)
    mode     = "preferred",
    position = "auto",
    scale    = 3.2,       -- 1344x2992 -> 420x935 логических пикселей
})

hl.env("XCURSOR_SIZE", "24")
hl.env("HYPRCURSOR_SIZE", "24")

-- Обои: hyprpaper (layer-shell). Конфиг и файл кладёт rootfs-launch.sh в /root/.config/hypr/.
hl.on("hyprland.start", function()
    hl.exec_cmd("hyprpaper")
end)

-- Оболочка (quickshell, один процесс): статусбар, навигация, скриншот, power-меню.
hl.on("hyprland.start", function()
    hl.exec_cmd("sh /usr/share/hypr/shell/shell.sh")
end)

-- Удержание питания → показать power-меню (если уже открыто — ничего). Короткое нажатие пока ничего не делает.
hl.bind("XF86PowerOff", hl.dsp.exec_cmd("/usr/share/hypr/shell/shell.sh powermenu"), { long_press = true, locked = true })

-- Скриншот: громкость+ и питание, громкость- и питание, обе громкости.
-- Вторая клавиша может прийти любой, поэтому оба порядка.
local screenshot = hl.dsp.exec_cmd("/usr/share/hypr/shell/shell.sh screenshot")
hl.bind("XF86AudioRaiseVolume + XF86PowerOff", screenshot, { locked = true })
hl.bind("XF86PowerOff + XF86AudioRaiseVolume", screenshot, { locked = true })
hl.bind("XF86AudioLowerVolume + XF86PowerOff", screenshot, { locked = true })
hl.bind("XF86PowerOff + XF86AudioLowerVolume", screenshot, { locked = true })
hl.bind("XF86AudioRaiseVolume + XF86AudioLowerVolume", screenshot, { locked = true })
hl.bind("XF86AudioLowerVolume + XF86AudioRaiseVolume", screenshot, { locked = true })
hl.permission({ binary = "/usr/bin/qs", type = "screencopy", mode = "allow" })

hl.config({
    debug = {
        enable_stdout_logs = true, -- весь лог — в hyprland-glibc.log лаунчера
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

-- Бар и power-меню — layer-shell: рамки/скругления композитора на них не рисуются.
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
