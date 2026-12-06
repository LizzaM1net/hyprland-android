# TODO

Открытые задачи по цвету/форматам и то, что сознательно отложено.

## FP16 (half float, `AB4H` / `GL_RGBA16F`)

- [x] `DRM_FORMAT_ABGR16161616F` добавлен в Android-таблицу `OpenGL.cpp::initDRMFormats`, чтобы `fp16Supported()` был true (оверлей FP16 гаснет). В аллокатор / сканаут не клали.
- [x] `render:use_fp16` снова дефолт `auto`. На SDR 8-bit панели `useFP16()` всё равно false; внутренний workbuffer включится при `enable` или HDR/10-bit.
- [ ] linux-dmabuf импорт `AB4H` на PowerVR падает. Формат светится клиентам; наши (ws-egl) шлют `AB24`. Чужой клиент с `AB4H` сломает импорт.
- [ ] Сканаут FP16 не делать: DSI остаётся 8888 (или 10-bit).

Пробник: `sh ws-egl/run-formats.sh` → `logs/device/ahb-formats.log`.

## 10-bit (`AB30` / `AHARDWAREBUFFER_FORMAT_R10G10B10A2_UNORM`)

Ближе к OLED, чем FP16, и 4 байта/пиксель как 8888. В пробнике: allocate, native EGL, dmabuf, FBO, `AddFB2` — ок.

- [ ] Аллокатор: `DRM_FORMAT_ABGR2101010` → AHB `R10G10B10A2_UNORM` в `src/aquamarine/src/allocator/Android.cpp`.
- [ ] `CAndroidBackend::getRenderFormats` и таблица в `OpenGL.cpp::initDRMFormats` — добавить `ABGR2101010`.
- [ ] `Monitor.cpp` `formats10bit` на Android: `{ABGR2101010, …}` вместо `XRGB2101010`/`XBGR2101010` (те же «красные» fourcc, что XRGB8888).
- [ ] Проверить реальный PAGE_FLIP 10-bit на DSI-499 1344×2992@120. `AddFB2` 64×64 ≠ modeset панели.
- [ ] Клиенты (ws-egl) пока оставлять `AB24` / RGBA8888. Обычный Android UI почти всегда 8-bit; 10-bit — HDR-слои.

## Клиенты / буферы

Сейчас GPU-клиенты: AHardwareBuffer RGBA8888 внутри процесса → `zwp_linux_dmabuf_v1` fourcc `AB24` → Hyprland `createEGLImage(EGL_LINUX_DMA_BUF_EXT)`. `wl_shm` — только software-клиенты.

- [ ] Не переводить клиентов на `EGL_NATIVE_BUFFER_ANDROID`: по Wayland уходит fd, не `AHardwareBuffer*`.
