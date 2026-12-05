# Qt 6 for Android as a standalone Wayland client

hypr-menu is a PIE executable run as root, not an APK/`QtActivity`. The official Android Qt 6.10.3 build still assumes a JVM and an android QPA. This file is the reusable part of that mismatch.

## Two prefixes

| Prefix | What we take |
|---|---|
| `out/qt-android-wayland` → `$R/qt` | Core/Gui/Network/WaylandClient built by us with `-DFEATURE_wayland=ON` (and currently `-DFEATURE_vulkan=OFF`) + QPA `qwayland` |
| `/data/local/tmp/qmlshell` | Official `libQt6Quick` / `libQt6Qml` / QML modules already on the phone from the qmlshell project |

Qt’s public 6.10 ABI is compatible across those prefixes only when **Gui feature flags match**. They do not: official Gui has Vulkan and no Wayland native interface; ours is the reverse. See [hypr-menu.md](hypr-menu.md) for the symbol lists and the stub.

Plugin file names are the Android APK form:

```
libplugins_<kind>_<name>_arm64-v8a.so
```

not `libqwayland.so`.

## QFactoryLoader on Android

`QFactoryLoader` is constructed with a suffix like `"/wayland-shell-integration"` or `"/platforms"`.

Desktop: scan `$libraryPath$suffix/` for `lib*.so`.

Android (`src/qtbase/src/corelib/plugin/qfactoryloader.cpp`):

1. Strip the leading `/` from the suffix.
2. Scan **each `QCoreApplication::libraryPaths()` directory itself**.
3. Glob `libplugins_<suffix>_*.so`.

`libraryPaths()` includes `QT_PLUGIN_PATH` entries (colon-separated) and the application directory.

So a plugin installed at

```
$QT_PLUGIN_PATH/wayland-shell-integration/libplugins_wayland-shell-integration_xdg-shell_arm64-v8a.so
```

is invisible unless that **subdirectory** is itself on `QT_PLUGIN_PATH`, or the `.so` is flattened into a path that is.

The QPA factory is a special case: `QT_QPA_PLATFORM_PLUGIN_PATH` is passed as the extra search path and is already the `platforms/` directory, so `libplugins_platforms_qwayland_arm64-v8a.so` is found there without flattening.

Needed for a Qt Wayland client against Hyprland:

| Kind | Keys | Why |
|---|---|---|
| platforms | `wayland` (also registers `wayland-egl`, `wayland-brcm`) | QPA |
| wayland-shell-integration | `xdg-shell` | Hyprland has no wl-shell; without this, `QWaylandIntegration::init()` fails |
| wayland-graphics-integration-client | shm-emulation / wayland-egl / drm-egl-server | software path uses shm |
| wayland-decoration-client | bradient | CSD if the compositor asks |

`QWaylandDisplay` connects with `wl_display_connect(nullptr)` (`WAYLAND_DISPLAY` + `XDG_RUNTIME_DIR`). `initialize()` requires a shell integration unless `QT_WAYLAND_DONT_CHECK_SHELL_INTEGRATION` is set.

## dlopen errors on Android

`QLibraryPrivate::load_sys` (`qlibrary_unix.cpp`):

```cpp
hnd = dlopen(absolutePath, flags);
#ifdef Q_OS_ANDROID
if (!hnd)
    hnd = dlopen(absolutePath.replace('/', '_'), flags);
#endif
```

The second `dlopen` overwrites `dlerror()`. Qt then reports

```
library "_data_local_tmp_..._libplugins_platforms_qwayland_arm64-v8a.so" not found
```

even when the first `dlopen` failed on a **missing symbol in a DT_NEEDED**. Metadata can still parse (mmap of the ELF), so Qt lists the plugin as “available”.

Ground truth: a one-file tester

```c
void *h = dlopen(argv[1], RTLD_NOW);
if (!h) fprintf(stderr, "%s\n", dlerror());
```

built with the NDK, `LD_LIBRARY_PATH` matching the app. That is how the WaylandApplication typeinfo miss was found.

Versioned `libwayland-client.so.0` loaded from `$R/lib` for this root executable. Do not assume a “`.so.0` is illegal on Android” failure without checking `dlopen` on that file.

## JNI

Android `libQt6Core` stores a process-global `JavaVM*` used from `QCoreApplicationPrivate` / `QJniEnvironment` with no null check on some paths.

`hypr-menu/jnishim.cpp`:

- `dlsym(RTLD_DEFAULT, "_ZN16QtAndroidPrivate6javaVMEv")`
- decode `adrp x8, page; ldr x0, [x8, #off]; ret` (skip one BTI/PAC hint if present)
- write a fake `JavaVM` whose `GetEnv` / `AttachCurrentThread` return a `JNIEnv` of no-op stubs (`GetJavaVM` returns the fake VM)

Call this **before** `QGuiApplication`. The decoder matched both official and our Core 6.10.3 arm64 builds.

## Logging

| Channel | How |
|---|---|
| Qt `qDebug` / plugin loader | `QT_FORCE_STDERR_LOGGING=1` to hit the redirected `hypr-menu.log`; otherwise logcat |
| QPA | `QT_DEBUG_PLUGINS=1`, `QT_LOGGING_RULES=qt.qpa.*=true` |
| Abort after `qFatal` | `/data/tombstones/tombstone_*` (`Abort message:` is the Qt text) |
| Hyprland | `$R/hyprland.log` — window title/class `hypr-menu`, map/unmap |

`QT_LOGGING_TO_CONSOLE` is deprecated in this Qt; it prints a warning pointing at `QT_FORCE_STDERR_LOGGING` / `QT_ASSUME_STDERR_HAS_CONSOLE`.

## Software rendering

Compositor linux-dmabuf is not bound yet (PowerVR does not advertise `EXT_image_dma_buf_import`; see `NOTES.md`). Clients must use `wl_shm`:

```
QT_QPA_PLATFORM=wayland
QT_QUICK_BACKEND=software
```

After dmabuf is patched in aquamarine/Hyprland, wayland-egl can be tried; that is a different plugin (`qt-plugin-wayland-egl`) and needs a Gui/EGL story that matches.

## JNI-less binary vs `qt_add_executable`

`qt_add_executable` on Android produces a `.so` loaded by `QtActivity`. hypr-menu uses plain `add_executable` so the product is a real PIE with `/system/bin/linker64`. Deploy as a file under `$R/menu/`, mode 755, run via `setsid` from a root shell.
