# Docs

Notes from bringing Hyprland and its session menu up on stock Android (bionic, Pixel 10 Pro XL).

| File | What |
|---|---|
| [NOTES.md](NOTES.md) | Build setup, decisions, gotchas, compositor / aquamarine bring-up state |
| [NOTES-text-graphics.md](NOTES-text-graphics.md) | Text/graphics stack (glib → pango/cairo → …) recipes and status |
| [hypr-menu.md](hypr-menu.md) | Session menu: failure chain, fixes, how to run and debug |
| [qt-android-standalone.md](qt-android-standalone.md) | Running Qt 6 for Android as a root Wayland client (ABI mix, plugins, JNI, logging) |

Related trees:

- `hypr-menu/README.md` — qtbase-wayland build gotchas
- `launcher/` — `hyprland.sh`, `powerwatch`, `keywatch`, `restore.sh`
