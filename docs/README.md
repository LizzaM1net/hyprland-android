# Docs

Notes from bringing Hyprland and its session menu up on stock Android (bionic, Pixel 10 Pro XL).

| File | What |
|---|---|
| [NOTES.md](NOTES.md) | Build setup, decisions, gotchas, compositor / aquamarine bring-up state |
| [TODO.md](TODO.md) | Open work: FP16/10-bit formats, client buffers |
| [NOTES-text-graphics.md](NOTES-text-graphics.md) | Text/graphics stack (glib → pango/cairo → …) recipes and status |
| [hypr-menu.md](hypr-menu.md) | Session menu (историческое): failure chain, fixes, how to run and debug |
| [qt-android-standalone.md](qt-android-standalone.md) | Running Qt 6 for Android as a root Wayland client (ABI mix, plugins, JNI, logging) |
| [qt-linux-bionic.md](qt-linux-bionic.md) | Текущая сборка Qt: Linux-cmake + NDK/bionic в префикс стека (+ quickshell) |

Related trees:

- `powermenu/README.md` — power-меню на quickshell (единственная оболочка на QML)
- `launcher/` — `hyprland.sh`, `keywatch`, `restore.sh`
