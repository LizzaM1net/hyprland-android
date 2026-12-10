# Provenance

Files under `upstream/` are vendored verbatim from **libhybris**
(`https://github.com/libhybris/libhybris`), commit
`7079712a42ea2754adf747e70c6cc75764c8596e` (2026-06-24, master).

UBports/Halium trees (xenial, 2019 forks) carry the same wayland platform
code — upstream is the maintained canonical source.

Confirmed: UBports packaging (`debian/ubports.source_location`) pulls exactly
this commit (`7079712...`) from upstream master. Their packaging patches
(`debian/patches/`, checked 2026-10 snapshot) touch only the glibc-host
bionic-emulation layer (hooks, linker, TLS, vulkan symbol resolution) — none
affect `egl/platforms/**` or `platforms/**`, so they do not apply to a
bionic-native host like ours.

## Vendored files

```
upstream/egl/{egl.c, eglhybris.h, ws.c, ws.h, helper.cpp, helper.h}
upstream/egl/glvnd/{eglglvnd.cpp, egldispatchstubs.c/.h, 10_libhybris.json.in,
                    generate/{gen_egl_dispatch.py, genCommon.py, eglFunctionList.py,
                              static_data.py, egl.xml, egl_other.xml, egl_hybris.xml}}
upstream/egl/platforms/common/{eglplatformcommon.cpp/.h, eglnativewindowbase.h, hybris_nativebufferext.h}
upstream/egl/platforms/wayland/{eglplatform_wayland.cpp, wayland_window.cpp, wayland_window.h}
upstream/egl/platforms/null/eglplatform_null.c
upstream/platforms/common/{nativewindowbase.cpp/.h, platformcommon.h, platformcommon.cpp, support.h, windowbuffer.cpp/.h}
upstream/platforms/wayland/{wayland_window_common.cpp, wayland_window_common.h}
upstream/common/{logging.h, native_handle.c}
upstream/include/hybris/{gralloc/gralloc.h, common/binding.h, common/floating_point_abi.h}
```

`glvnd/` and `platforms/null/` are used by the glibc rootfs build only
(`WS_EGL_GLVND=ON` in packages/ws-egl/PKGBUILD): glvnd (libglvnd on Arch)
owns `libEGL.so.1` and needs a vendor ICD with `__egl_Main`; without the
glue glvnd silently drops libEGLws.so → zero EGL extensions → Hyprland
aborts at `loadGLProc(eglCreateImageKHR)`. The codegen (python) is run at
build time (`ws-egl/glvnd-gen.sh` → `g_egldispatchstubs.{c,h}`), same as
upstream's Makefile.am BUILT_SOURCES. The glue object files compile with
`-fvisibility=hidden` — only `__egl_Main` is exported; the wrapper's own
exports (egl*, used by the ws module and bionic clients) stay visible.

## Licenses

- `egl/egl.c`, `egl/ws.c`, `egl/ws.h`, `egl/helper.*`, `egl/eglhybris.h`,
  `common/logging.h`, `include/hybris/**`, `egl/platforms/common/**` — Apache-2.0
- `egl/platforms/wayland/**`, `platforms/**` — LGPL-2.1 (Jolla/Collabora)

Both are fine for a dynamically linked library; this repo ships the sources,
keeping compliance.

## Local deltas (everything else is verbatim)

Our host is *stock Android with bionic* (no glibc, no hybris loader), and our
compositor is Hyprland which speaks `zwp_linux_dmabuf_v1`, not Mir's private
`android_wlegl`. Deltas, all marked `// [hypr-android]`:

| File | Delta |
|---|---|
| `platforms/wayland/wayland_window_common.*` | buffer export: `android_wlegl` → `zwp_linux_dmabuf_v1` (`init`, `wlbuffer_from_native_handle`); fd 0 + pitch `stride*4`, LINEAR |
| `egl/platforms/wayland/eglplatform_wayland.cpp` | registry binds `zwp_linux_dmabuf_v1` instead of `android_wlegl`; member `wlegl` → `dmabuf` |
| `egl/platforms/wayland/wayland_window.{h,cpp}` | member `m_android_wlegl` → `m_dmabuf` |
| `egl/egl.c` | NDK: `EGLNativeWindowType` = `void*` → add `EGLNativeWindowType()` around the two `(uintptr_t)` casts; GLES loader paths `libGLESv2.so` (bionic has no version suffixes) |
| `hypr/bionic_compat.cpp` *(new)* | `android_dlopen/dlsym/dlclose` = plain `dlopen/dlsym/dlclose` (bionic-native host); `sync_wait/merge` resolved from libc/libsync.so at runtime; glibc host: `hypr_bionic_tls_install` — bionic errno block per glibc thread (see comment) |
| `hypr/gralloc_ahb.cpp` *(new)* | `hybris_gralloc_*` backed by `AHardwareBuffer` (device has no gralloc HAL in bionic userspace; AHB is allocated through the same vendor gralloc underneath) |
| `hypr/logging_impl.cpp` *(new)* | backend for upstream `common/logging.h` (opt-in via `HYPR_WS_LOG=1`) |
| `hypr/android_headers/*` *(new)* | minimal AOSP headers the NDK does not ship: compact `system/window.h` (ANativeWindow producer vtable + Q+ ANativeWindowBuffer layout, textually copied from android-15.0.0_r1), `cutils/native_handle.h` (verbatim, minus `<stdalign.h>`), `hardware/gralloc.h` + `system/graphics.h` forwarders, `sync/sync.h` |
| `hypr/config.h`, `hypr/android-config.h` *(new)* | replacement for upstream autotools config (`DEFAULT_EGL_PLATFORM="wayland"`, `ANDROID_VERSION_MAJOR=9` for the sync paths) |

Build definitions replacing upstream autotools config:
`WANT_WAYLAND` (egl.c only — eglplatformcommon.cpp compiles without it, as
upstream does), `HYBRIS_NO_SERVER_SIDE_BUFFERS`, `DEBUG` (HYBRIS_LOG_,
gated by `HYPR_WS_LOG` env), `PKGLIBDIR` (CMake).

Deployment note: the wrapper loads the vendor EGL via `LIBEGL` env
(upstream feature), so `launcher/hyprland.sh` sets
`LIBEGL=/system/lib64/libEGL.so` to avoid dlopen'ing our own wrapper
(soname is also `libEGL.so`).
