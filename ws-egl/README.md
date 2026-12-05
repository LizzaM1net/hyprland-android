# ws-egl — Wayland EGL platform для стокового Android

Собранный из кода libhybris шим, дающий **стандартный wayland-egl путь** на
устройстве, где вендорский EGL (PowerVR) знает только `EGL_KHR_platform_android`.
До этого GPU-клиенты были возможны только самописным клиентом
(`hypr-menu/waylandwm.cpp` + QQuickRenderControl) — теперь любой EGL-клиент
(Qt/SDL/GTK через wayland-egl QPA) получает GPU-рендер без копий.

## Как работает

```
Qt wayland-egl QPA → eglGetPlatformDisplay(EGL_PLATFORM_WAYLAND, wl_display)
    → libEGL.so (обёртка, ws.c)     [наша, из hybris]
        → реальный EGLDisplay через eglGetDisplay(EGL_DEFAULT_DISPLAY)  [вендор PowerVR]
    → eglCreateWindowSurface(dpy, cfg, wl_surface)
        → ws CreateWindow → WaylandNativeWindow = fake ANativeWindow  [hybris wayland_window]
    → драйвер рисует в буферы очереди (dequeue/queue + fence fd)     [вендор, штатный Android-путь]
        → буферы аллоцирует hybris_gralloc_*  → AHardwareBuffer      [наш gralloc_ahb.cpp]
    → eglSwapBuffers → ws finishSwap → attach wl_buffer              [hybris finishSwap]
        → wl_buffer = zwp_linux_dmabuf_v1 (fd0, stride*4, LINEAR)    [наша дельта: был android_wlegl]
    → Hyprland импортирует dmabuf как текстуру → PAGE_FLIP
```

Ноль копий: драйвер рендерит прямо в буфер, который уходит композитору.
`queueBuffer` ждёт fence драйвера (`sync_wait`) до commit — дешевле `glFinish`.

## Состав

- `upstream/` — вендоренный код libhybris (см. `PROVENANCE.md`: коммит, лицензии,
  точный список дельт — всё остальное verbatim)
- `hypr/` — наша прослойка: bionic_compat (dlopen/sync_wait/logging),
  gralloc на AHardwareBuffer, минимальные AOSP-заголовки (ANativeWindow-vtable,
  которого нет в NDK)
- `CMakeLists.txt`, `build.sh` — сборка тулчейном стека

## Сборка и деплой

```sh
sh ws-egl/build.sh          # → build/ws-egl/{libEGL.so, eglplatform_wayland.so}
adb push build/ws-egl/libEGL.so            /data/local/tmp/hypr/lib/
adb push build/ws-egl/eglplatform_wayland.so /data/local/tmp/hypr/lib/
```

Env для клиентов (launcher/hyprland.sh уже задаёт LD_LIBRARY_PATH на префикс):

```sh
export LIBEGL=/system/lib64/libEGL.so     # вендор, не наша обёртка (soname совпадает!)
export HYBRIS_EGLPLATFORM_DIR=/data/local/tmp/hypr/lib   # где лежит eglplatform_wayland.so
export HYPR_WS_LOG=1                       # логи шима (по умолчанию тихо)
```

Вендорский EGL ищется через `LIBEGL` (фича upstream egl.c); дефолт
`libEGL.so` опасен — разрешится в нашу же обёртку и зациклится.

## Статус

- [x] Собирается тулчейном стека (bionic/arm64, NDK r29): `libEGL.so` (~200K),
      `eglplatform_wayland.so` (~600K), экспорты и NEEDED проверены
- [ ] Прогон на устройстве: eglinfo-подобный клиент → 120fps градиент
- [ ] Перевод hypr-menu на стоковый wayland-egl QPA (удаление waylandwm.cpp,
      qpa-headless, RenderControl-обхода)
- [ ] Проверить response вендора на фейковый ANativeWindow (query/perform
      опкоды из nativewindowbase.cpp — контактный контракт блоба)
