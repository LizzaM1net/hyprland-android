# hypr-menu — session menu bring-up

> **HISTORICAL document** (the QQuickRenderControl + waylandwm + hyprheadless path was
> removed on 05.12; the current GPU path is the stock wayland-egl QPA through the ws-egl
> shim — see `../ws-egl/README.md` and `../hypr-menu/README.md`). The failure analysis
> below still applies to any Qt client on stock Android (JNI, QFactoryLoader, fonts).

> **SUPERSEDED (06.12):** hypr-menu удалён — клиент перебазирован на quickshell как
> `powermenu/` (чистый QML, своих плагинов нет). Текущая сборка Qt — `docs/qt-linux-bionic.md`;
> способ запуска меню и разбор граблей QPA/plugins ниже остаются справкой.

Power menu for Hyprland-on-Android: dark scrim, four buttons (exit to Android / reboot / power off / cancel). Wayland client of the live compositor. Two binaries, same `main.qml` (root `Item`):

| Binary | Path | Renderer | Transport |
|---|---|---|---|
| `hypr-menu` | GPU | Qt Quick via RHI/OpenGL (QQuickRenderControl) → FBO on EGLImage of an AHardwareBuffer | own Wayland client, `zwp_linux_dmabuf_v1` (wl_buffer = dmabuf) |
| `hypr-menu-sw` | CPU | `QT_QUICK_BACKEND=software` | qwayland QPA, `wl_shm` |

Opened by a long press on power (`hl.bind("XF86PowerOff", …, { long_press = true })` in `conf/hyprland-phone.lua`) or:

```sh
adb shell "su -c 'sh /data/local/tmp/hypr/menu/menu.sh'"          # GPU path
adb shell "su -c 'HYPR_MENU_SOFTWARE=1 sh /data/local/tmp/hypr/menu/menu.sh'"   # software fallback
```

Prefix on device: `R=/data/local/tmp/hypr`. QML/Quick runtime reused from `/data/local/tmp/qmlshell`.

## Why software rendering was the only option (diagnosis, 2026-12-05)

Two independent walls, one on each side of the Wayland connection. The GPU (PowerVR, GLES 3.2, `DXT-48-1536`) *does* import dmabufs (`eglCreateImageKHR(EGL_LINUX_DMA_BUF_EXT)` works — probe verified), but it **does not advertise it**:

```
EGL global extensions: EGL_ANDROID_GLES_layers EGL_ANGLE_platform_angle EGL_EXT_client_extensions EGL_KHR_platform_android
```

No `EXT_image_dma_buf_import`, no `EXT_platform_wayland`, no `eglQueryDmaBufFormatsEXT`.

**Compositor side:** `CHyprOpenGLImpl::initDRMFormats()` (OpenGL.cpp) bails when `EXT_image_dma_buf_import` is absent → `m_drmFormats` stays empty → `ProtocolManager` never binds `linux-dmabuf`/`wl_drm` ("Not binding linux-dmabuf and MesaDRM: DMABUF not available"). **Fixed** by probing a real import (64×64 AHardwareBuffer → dmabuf fd → EGL image) and, on success, forcing the ext flags and feeding a hardcoded format table (ABGR8888/XBGR8888/RGB565 × LINEAR — exactly what the AHardwareBuffer allocator can produce). `getModsForFormat` now returns LINEAR instead of `nullopt` when the driver has no modifiers query. Escape hatch: `HYPR_ANDROID_NO_DMABUF=1`.

**Client side (the reason for the custom client):** the only hardware client-buffer integration in Qt 6.10 is `wayland-egl`, and it requires the EGL driver to implement the Wayland platform (`eglGetPlatformDisplay(EGL_PLATFORM_WAYLAND_KHR)`). PowerVR Android EGL has only `EGL_KHR_platform_android` → integration init fails → Quick falls back to software. All the `*-server` integrations (`drm-egl-server`, `dmabuf-server`, …) are *server-buffer importers*, not render paths. No Qt knob fixes this — the EGL driver simply cannot be handed a `wl_surface`.

### The GPU path (hypr-menu)

> **State at the end of the 2026-12-05 session — read first.** The pipeline below works: a panel recording
> (`AQ_PANEL_RECORD`, i.e. what goes to PAGE_FLIP; `img/panel-final.png`) shows the menu upright, at full
> brightness, sharp, with a smooth fade-in and no flicker. Not verified: touch input, `hypr-menu-sw` with the new QML.
> Text further down that is superseded: scale is **not** 1:1 any more — the client binds `wp_fractional_scale_v1` +
> `wp_viewporter`, the buffer is `ceil(logical × scale)` (1319×2967 for 412×927 @3.2) and QML works in physical
> pixels with dpr 1; root size is set by the app; the fade is started by the app (`show()`) after the size/scale
> settle. Buffer lifetime is release-driven (`wl_buffer.release`), frames are committed only if rendered, pacing is
> the client's own (8 ms) with a 24 ms frame-callback timeout. Details and open items: NOTES.md.

Since Quick needs an EGL context (has it: surfaceless, `EGL_KHR_surfaceless_context` ✓) and Quick can render into a user FBO (`QQuickRenderTarget::fromOpenGLTexture` + `setDevicePixelRatio`), the chain is:

```
QQuickRenderControl → RHI/OpenGL → FBO
  FBO color = GL_TEXTURE_2D from EGLImage(EGL_LINUX_DMA_BUF_EXT, AHardwareBuffer dmabuf fd)
  AHardwareBuffer RGBA8888, usage GPU_COLOR_OUTPUT|GPU_SAMPLED_IMAGE|CPU_READ_OFTEN (→ LINEAR)
  → zwp_linux_dmabuf_v1 v3 params.add(fd, stride*4) → create_immed → wl_buffer → wl_surface.attach
  Hyprland imports the dmabuf as a texture and renders it (same import it already does for its own swapchain)
```

**Verified on device (2026-12-05):** client pool allocates, compositor logs `Creating a dmabuf … fmt AB24 … mod 0`, window maps, and a CPU dump of the buffer shows the fully rendered menu (buttons, emoji icons, text). Dumps read GL-oriented (row 0 = bottom) — flip when viewing. Render rate is VFR: renders only on scene change/frame callback, a static menu draws a handful of frames.

Pieces:

| File | Role |
|---|---|
| `waylandwm.{h,cpp}` | Wayland client: registry/compositor/seat/xdg_wm_base/linux-dmabuf, AHardwareBuffer pool (2), EGLImages+FBOs, frame callbacks, pointer → Qt mouse events, QSocketNotifier dispatch, `glFinish` before commit (no explicit fences on v3) |
| `qpa-headless/` | QPA plugin `hyprheadless`: `QEGLPlatformContext` over `EGL_DEFAULT_DISPLAY`, FreeType fonts (`QT_QPA_FONTDIR`), stub window/backing store, no input. **Built against our qtbase private headers** (`out/qt-android-wayland`), not the official kit |
| `main.cpp` | QQuickRenderControl glue: `setGraphicsDevice(fromOpenGLContext)`, `setRenderTarget(fromOpenGLTexture + dpr)`, polish→beginFrame→sync→render→endFrame, then attach+commit. Debug envs: `HYPR_MENU_DEBUG=1` (scene state), `HYPR_MENU_DUMP=path` (CPU dump of frames 20–24), `HYPR_MENU_PATTERN=1` (red screen + white bar instead of QML — buffer layout test) |
| `main_legacy.cpp` | old software path as `hypr-menu-sw` (QPA wayland + wl_shm) |
| `main.qml` | root is now `Item` (window created by the binary; root size set by the app — `contentItem` of a RenderControl window does not grow by itself); shared by both paths |
| `session.{h,cpp}` | power actions QML context property (shared) |

Protocol C code is generated at build time by `out/host/bin/wayland-scanner` from `src/wayland-protocols` XMLs (xdg-shell, linux-dmabuf-unstable-v1). Scale: v1 renders 1:1 physical (dpr=1, no fractional-scale binding) — the QML sizes everything off `height`, so proportions match the old 3.2-scaled software window exactly.

### GPU-path traps (each cost a round trip)

1. **Plugin metadata**: `Q_PLUGIN_METADATA(FILE x.json)` must use `"Keys"` (capital K) — lowercase `"keys"` parses but yields empty keys → "Could not find the Qt platform plugin". AUTOMOC does not track the json — `set_source_files_properties(... OBJECT_DEPENDS ...)` on the plugin main.cpp.
2. **Two Guis again**: compiling the plugin against official Qt headers (vulkan ON) pulls `QPlatformIntegration::createPlatformVulkanInstance` into the vtable — our Gui (vulkan OFF) doesn't export it → dlopen fails. Build the plugin against `out/qt-android-wayland` includes/libs. Diagnose real dlopen errors with a tiny `dlopen(RTLD_NOW)` tester (Android QFactoryLoader retrries with mangled names and shows that dlerror instead).
3. **`platformNativeInterface()` must not be null**: on Android `qt_gl_resolve_extensions()` calls `platformNativeInterface()->nativeResourceForIntegration("AndroidDeviceName")` with no null check → alignment-fault tombstone inside `QRhiGles2::create`. Integration must return a `QPlatformNativeInterface`.
4. **Root item size**: a RenderControl window's `contentItem` does not resize automatically; the QML root must be sized by the app (`rootItem->setSize(window.size())` on width/heightChanged). `anchors.fill: parent` set at creation does not re-grab after a later `setParentItem`, and bindings on `parent.width` stay 0.
5. **Buffer orientation**: GL renders bottom-origin; CPU dumps of the buffer read top-origin → flip before viewing. The compositor sees it correctly (same GL orientation as its own swapchain).
6. Also on this device: the compositor's `vs-drm` has no render node → Hyprland logs an ERR "disabling linux dmabuf checks" — benign, it only skips the KMS pre-check of client fds.

## What failed (first bring-up, software era)

After the first deploy, `hypr-menu` never became a process. Log:

```
CANNOT LINK EXECUTABLE "/data/local/tmp/hypr/menu/hypr-menu":
cannot locate symbol "_ZN20QRhiVulkanInitParams27preferredInstanceExtensionsEv"
referenced by "/data/local/tmp/qmlshell/lib/libQt6Quick_arm64-v8a.so"
```

`menu.sh` put our qtbase (`$R/qt/lib`, `-DFEATURE_vulkan=OFF`) ahead of qmlshell. `libQt6Quick` from the official Android build is compiled with Vulkan on and has an undefined reference to that Gui private symbol. Our `libQt6Gui` does not export it.

Several other bugs sat behind that linker error. They only showed up after the binary could load.

## Failure chain

### 1. Two Guis, opposite features

| Build | Path | wayland | vulkan |
|---|---|---|---|
| Our qtbase 6.10.3 | `$R/qt/lib`, `out/qt-android-wayland` | ON | OFF (`-DFEATURE_vulkan=OFF` in `hypr-menu/build-qtbase.sh`) |
| Official Qt 6.10.3 android_arm64_v8a | `/data/local/tmp/qmlshell/lib` | OFF (android QPA only) | ON |

Quick (qmlshell) needs Gui Vulkan symbols. WaylandClient (ours) needs `typeinfo for QNativeInterface::QWaylandApplication` (`_ZTIN16QNativeInterface19QWaylandApplicationE`) from Gui.

Putting qmlshell Gui first satisfies Quick and then `dlopen` of `libQt6WaylandClient` fails on the missing Wayland typeinfo. Putting our Gui first satisfies WaylandClient and then the executable fails to link Quick.

Those two Guis cannot be mixed. `QWindowPrivate::vulkanInstance` is `#if QT_CONFIG(vulkan)` and is the last field, so that particular layout hole is small, but native-interface and QRhi private ABI still diverge.

Vulkan symbols Quick actually needed from official Gui (all missing from ours):

| Symbol | Version |
|---|---|
| `QRhiVulkanInitParams::preferredInstanceExtensions()` | `Qt_6_PRIVATE_API` |
| `QVulkanDefaultInstance::setFlag` | `Qt_6_PRIVATE_API` |
| `QVulkanDefaultInstance::instance` | `Qt_6_PRIVATE_API` |
| `QWindow::setVulkanInstance` | `Qt_6` |
| `QWindow::vulkanInstance` | `Qt_6` |
| `QVulkanInstance::apiVersion` | `Qt_6` |

NDK r28 already has Vulkan headers and `libvulkan.so`. The OFF flag was explicit, not a missing dependency.

**What we did:** keep our Gui first (`LD_LIBRARY_PATH=$R/qt/lib:$Q/lib:$R/lib`) and provide the six symbols from `libqt-vulkan-abi-stub.so` (`hypr-menu/vulkan_abi_stub.cpp` + version script). The menu uses `QT_QUICK_BACKEND=software`, so those functions are for the dynamic linker. `LD_PRELOAD` plus `DT_NEEDED` on the binary both load the stub.

Lasting fix: rebuild `out/qt-android-wayland` with `-DFEATURE_vulkan=ON` and drop the stub.

### 2. JNI without a VM

Official (and our) `libQt6Core` for Android calls `QtAndroidPrivate::javaVM()` during `QCoreApplication` init. There is no setter. Without a JVM, `GetEnv` on a null `JavaVM*` aborts.

`jnishim.cpp` already decoded the `adrp/ldr/ret` of `javaVM()` and planted a fake VM (GetEnv/Attach return a stub `JNIEnv`). `main.cpp` never called `installFakeJavaVM()`. That is required before `QGuiApplication`.

Prologue of `QtAndroidPrivate::javaVM()` matched the decoder on both official and custom Core (no BTI/PAC landing pad on these builds).

### 3. Wayland plugin “found” but not loaded

With qmlshell Gui first, Qt aborted:

```
This application failed to start because no Qt platform plugin could be initialized.
Available platform plugins are: wayland-brcm, wayland-egl, wayland, android.
```

Keys listed means metadata was parsed. `QLibraryPrivate::load_sys` then `dlopen`’d the absolute path, failed, retried with `/` replaced by `_` (`qlibrary_unix.cpp` Android branch), and **dlerror was the second attempt**:

```
dlopen failed: library "_data_local_tmp_hypr_qt_plugins_platforms_libplugins_platforms_qwayland_arm64-v8a.so" not found
```

That mangled name is a red herring. A tiny `dlopen(path, RTLD_NOW)` tester printed the real error:

```
cannot locate symbol "_ZTIN16QNativeInterface19QWaylandApplicationE"
referenced by ".../libQt6WaylandClient_arm64-v8a.so"
```

`libwayland-client.so.0` itself `dlopen`s fine from `$R/lib` (versioned SONAME works for this executable).

Logging that actually reaches a file on this device:

```
export QT_FORCE_STDERR_LOGGING=1
export QT_DEBUG_PLUGINS=1
export QT_LOGGING_RULES=qt.qpa.*=true
```

Default Qt-for-Android logging goes to logcat (`__android_log_print`). Tombstones under `/data/tombstones` catch the `qFatal` abort (signal 6).

### 4. Android QFactoryLoader ignores plugin subdirectories

On desktop, `QFactoryLoader("/wayland-shell-integration")` scans `$QT_PLUGIN_PATH/wayland-shell-integration/`.

On Android (`qfactoryloader.cpp`):

- the leading `/` of the suffix is stripped
- each `QCoreApplication::libraryPaths()` entry is scanned **as-is** (no subdirectory appended)
- glob is `libplugins_<suffix>_*.so`

xdg-shell lives at `$R/qt/plugins/wayland-shell-integration/libplugins_wayland-shell-integration_xdg-shell_arm64-v8a.so`. With only `$R/qt/plugins` on `QT_PLUGIN_PATH`, the loader never sees it:

```
No shell integration named "xdg-shell" found
Loading shell integration failed.
Attempted to load the following shells QList("xdg-shell", "wl-shell", "ivi-shell", "qt-shell")
```

`QWaylandDisplay::initialize()` then returns false unless `QT_WAYLAND_DONT_CHECK_SHELL_INTEGRATION` is set, and the QPA plugin’s `create()` returns null.

**What we did:** `deploy.sh` pushes `platforms`, `wayland-shell-integration`, `wayland-graphics-integration-client`, `wayland-decoration-client`. `menu.sh` puts each of those directories on `QT_PLUGIN_PATH`. `QT_QPA_PLATFORM_PLUGIN_PATH` still points at `.../plugins/platforms` so the QPA factory finds `libplugins_platforms_qwayland_arm64-v8a.so`.

### 5. `pgrep -f` matched itself

```sh
pgrep -f "$R/menu/hypr-menu" && exit 0
```

The pgrep command line contains that path, so the single-instance guard always succeeded and `menu.sh` exited without starting the binary and without creating the log. Use `pgrep -x hypr-menu`.

## Layout on device

```
/data/local/tmp/hypr/menu/hypr-menu
/data/local/tmp/hypr/menu/main.qml
/data/local/tmp/hypr/menu/menu.sh
/data/local/tmp/hypr/menu/hypr-menu.log
/data/local/tmp/hypr/menu/fonts/{Roboto-Regular,NotoColorEmoji}.ttf
/data/local/tmp/hypr/qt/lib/libQt6{Core,Gui,WaylandClient,...}_arm64-v8a.so
/data/local/tmp/hypr/qt/lib/libqt-vulkan-abi-stub.so
/data/local/tmp/hypr/qt/plugins/platforms/libplugins_platforms_qwayland_arm64-v8a.so
/data/local/tmp/hypr/qt/plugins/wayland-shell-integration/libplugins_wayland-shell-integration_xdg-shell_arm64-v8a.so
/data/local/tmp/qmlshell/lib/libQt6{Quick,Qml,...}_arm64-v8a.so
/data/local/tmp/qmlshell/qml/          # QML imports
/data/local/tmp/hypr/run/wayland-1     # compositor socket (srwxrwxrwx)
```

Compositor env: `XDG_RUNTIME_DIR=$R/run`, `WAYLAND_DISPLAY=wayland-1`.

## Session actions

`Session` in `main.cpp` (QML context property):

| Button | Action |
|---|---|
| Выйти в Android | `pkill -TERM -x start-hyprland` (и Hyprland) — `hyprland.sh` trap restores the Android graphics stack |
| Перезагрузка | `setprop sys.powerctl reboot` |
| Выключение | `setprop sys.powerctl shutdown` |
| Отмена / tap scrim | `Qt.quit()` |

Power long-press: Hyprland bind `XF86PowerOff` `{ long_press = true }` (threshold `input.repeat_delay`, 700 ms) → `menu.sh`. Volume-down hold remains `keywatch` (emergency compositor kill).

## Verification (2026-12-05, software era)

After the fixes, `menu.sh` left `hypr-menu` in `S` (poll). Maps showed qwayland, xdg-shell, Quick, and the vulkan stub. Hyprland log:

```
CWindow::onUpdateMeta  Window ... set title to hypr-menu
CWindow::onUpdateMeta  Window ... set class to hypr-menu
CWindow::commitWindow  Layout predicts size [Vector2D: x: 420, y: 935]
CWindow::mapWindow     ... hypr-menu, workspace: 1, monitor: 0
CFocusState            Set keyboard focus to ... hypr-menu
```

`420×935` is the panel `1344×2992` at config scale `3.2`. QML sizes against the window; Wayland scale makes that fullscreen in physical pixels.

Build / deploy from the Mac:

```sh
sh hypr-menu/build.sh
sh hypr-menu/deploy.sh
```

## Source map

| File | Role |
|---|---|
| `hypr-menu/main.cpp` | GPU path: RenderControl + wayland client glue |
| `hypr-menu/main_legacy.cpp` | software path (built as `hypr-menu-sw`) |
| `hypr-menu/waylandwm.{h,cpp}` | Wayland client + AHardwareBuffer/EGLImage/FBO pool |
| `hypr-menu/qpa-headless/` | `hyprheadless` QPA plugin (EGL contexts, fonts) |
| `hypr-menu/session.{h,cpp}` | `Session` QML context property |
| `hypr-menu/main.qml` | UI (root `Item`) |
| `hypr-menu/jnishim.{h,cpp}` | fake `JavaVM` |
| `hypr-menu/vulkan_abi_stub.cpp` / `.map` | Vulkan symbols for Quick |
| `hypr-menu/menu.sh` | device env + binary selection (`HYPR_MENU_SOFTWARE=1`) |
| `hypr-menu/build.sh` / `CMakeLists.txt` | cross-build vs official Qt + our prefix; wayland-scanner protocol codegen |
| `hypr-menu/deploy.sh` | push binaries, QML, stub, QPA plugin, wayland plugins |
| `hypr-menu/build-qtbase.sh` | our qtbase with wayland QPA |
| `conf/hyprland-phone.lua` | `hl.bind("XF86PowerOff", …, { long_press = true })` → `menu.sh` |
