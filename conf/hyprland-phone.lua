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

hl.config({
    debug = {
        enable_stdout_logs = true, -- весь лог — в hyprland.log лаунчера
        disable_logs       = false, -- иначе после загрузки конфига LOG() Hyprland молча выбрасывается (дефолт true!)
        disable_time       = false, -- таймштампы в логе
        -- Qt wayland-egl шлёт мелкий damage у повёрнутой полосы → старый кадр полосы
        -- остаётся в свопчейне (два куска линии на одном кадре). Пока рисуем весь монитор.
        damage_tracking    = 0,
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
})

-- Меню сессии (hypr-menu): поверх всего, без рамки и скруглений. Окно мапится прозрачным и показывается
-- только после того, как устаканятся размер и дробный масштаб, — рамка выдавала его раньше времени.
hl.window_rule({
    name        = "hypr-menu-noframe",
    match       = { class = "^hypr-menu$" },
    border_size = 0,
    rounding    = 0,
})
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
