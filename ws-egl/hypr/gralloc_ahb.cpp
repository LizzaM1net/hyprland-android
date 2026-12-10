/*
 * [hypr-android] Implementation of the hybris/gralloc/gralloc.h contract backed
 * by AHardwareBuffer. On a bionic-native host there is no gralloc HAL to load
 * (and hybris' libgralloc wraps exactly that); AHardwareBuffer_allocate goes
 * through the *same* vendor gralloc underneath, so the native handles handed
 * to the vendor EGL driver are indistinguishable from real gralloc ones.
 *
 * Usage translation follows what the aquamarine Android allocator already
 * proved works on this device (GPU_SAMPLED_IMAGE|GPU_COLOR_OUTPUT|CPU_READ_OFTEN,
 * COMPOSER_OVERLAY for scanout).
 */
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <unordered_map>

#include <cutils/native_handle.h>
#include <android/hardware_buffer.h>
#include <hybris/gralloc/gralloc.h>

/* AHardwareBuffer_getNativeHandle is VNDK-only: pull it from libnativewindow,
 * same as the aquamarine allocator and hypr-menu/waylandwm.cpp do. */
struct AHBNativeHandleLayout {
    int version;
    int numFds;
    int numInts;
    int data[0];
};

typedef const AHBNativeHandleLayout *(*TGetNativeHandle)(AHardwareBuffer *);

static TGetNativeHandle _get_native_handle = NULL;

static void _init_nativewindow()
{
    if (_get_native_handle)
        return;
    void *lib = dlopen("libnativewindow.so", RTLD_NOW | RTLD_LOCAL);
    if (lib)
        _get_native_handle = (TGetNativeHandle) dlsym(lib, "AHardwareBuffer_getNativeHandle");
}

static uint64_t _gr_to_ahb_usage(int usage)
{
    uint64_t u = 0;
    if (usage & GRALLOC_USAGE_HW_RENDER)
        u |= AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT;
    if (usage & GRALLOC_USAGE_HW_TEXTURE)
        u |= AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE;
    if (usage & (GRALLOC_USAGE_HW_COMPOSER | GRALLOC_USAGE_HW_FB))
        u |= AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY;
    if (usage & GRALLOC_USAGE_SW_READ_RARELY)
        u |= AHARDWAREBUFFER_USAGE_CPU_READ_RARELY;
    if (usage & GRALLOC_USAGE_SW_READ_OFTEN)
        u |= AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN;
    if (usage & GRALLOC_USAGE_SW_WRITE_RARELY)
        u |= AHARDWAREBUFFER_USAGE_CPU_WRITE_RARELY;
    if (usage & GRALLOC_USAGE_SW_WRITE_OFTEN)
        u |= AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN;

    /* base set proven on this device (PowerVR + AHB dmabuf import) */
    u |= AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE
       | AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT
       | AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN;
    return u;
}

/* HAL_PIXEL_FORMAT_* -> AHARDWAREBUFFER_FORMAT_*: identical numbering for the
 * formats we care about (RGBA8888 1, RGBX8888 2, RGB565 4, BGRA8888 5). */
static uint32_t _gr_to_ahb_format(int format)
{
    switch (format) {
    case 1: return AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM;
    case 2: return AHARDWAREBUFFER_FORMAT_R8G8B8X8_UNORM;
    case 4: return AHARDWAREBUFFER_FORMAT_R5G6B5_UNORM;
    case 5: return 5; /* AHARDWAREBUFFER_FORMAT_B8G8R8A8_UNORM — нет имени в NDK-хедере */
    default: return (uint32_t) format;
    }
}

namespace {
pthread_mutex_t _registry_mutex = PTHREAD_MUTEX_INITIALIZER;
std::unordered_map<const native_handle_t *, AHardwareBuffer *> _registry;
}

extern "C" {

/* bionic errno block installer for glibc threads — see bionic_compat.cpp */
void hypr_bionic_tls_install(void);

void hybris_gralloc_initialize(int framebuffer)
{
    hypr_bionic_tls_install();
    (void) framebuffer;
    _init_nativewindow();
}

void hybris_gralloc_deinitialize(void)
{
}

int hybris_gralloc_allocate(int width, int height, int format, int usage,
                            buffer_handle_t *out_handle, uint32_t *out_stride)
{
    /* client render threads (glibc) land here before the vendor mapper/DDK
     * chain runs its first failing syscall — install bionic TLS first */
    hypr_bionic_tls_install();
    _init_nativewindow();
    if (!_get_native_handle)
        return -1;

    AHardwareBuffer_Desc desc = {};
    desc.width  = width > 0 ? width : 1;
    desc.height = height > 0 ? height : 1;
    desc.layers = 1;
    desc.format = _gr_to_ahb_format(format);
    desc.usage  = _gr_to_ahb_usage(usage);

    AHardwareBuffer *ahb = NULL;
    if (AHardwareBuffer_allocate(&desc, &ahb) != 0 || !ahb) {
        fprintf(stderr, "ws-egl: gralloc AHB_allocate FAILED %dx%d fmt%d usage%x\n", width, height, format, usage);
        return -1;
    }
    fprintf(stderr, "ws-egl: gralloc AHB_allocate %dx%d fmt%d usage%x -> ahb=%p\n",
            width, height, format, usage, (void *) ahb);

    AHardwareBuffer_Desc real = {};
    AHardwareBuffer_describe(ahb, &real);

    const AHBNativeHandleLayout *nh = _get_native_handle(ahb);

    pthread_mutex_lock(&_registry_mutex);
    _registry[(const native_handle_t *) nh] = ahb;
    pthread_mutex_unlock(&_registry_mutex);

    *out_handle = (buffer_handle_t) nh;
    *out_stride = real.stride; /* pixels, gralloc semantics */
    return 0;
}

int hybris_gralloc_release(buffer_handle_t handle, int was_allocated)
{
    if (!handle || !was_allocated)
        return 0;

    pthread_mutex_lock(&_registry_mutex);
    auto it = _registry.find(handle);
    if (it == _registry.end()) {
        pthread_mutex_unlock(&_registry_mutex);
        return 0;
    }
    AHardwareBuffer *ahb = it->second;
    _registry.erase(it);
    pthread_mutex_unlock(&_registry_mutex);

    AHardwareBuffer_release(ahb);
    return 0;
}

int hybris_gralloc_retain(buffer_handle_t handle)
{
    pthread_mutex_lock(&_registry_mutex);
    auto it = _registry.find(handle);
    AHardwareBuffer *ahb = (it != _registry.end()) ? it->second : NULL;
    pthread_mutex_unlock(&_registry_mutex);

    if (ahb) {
        AHardwareBuffer_acquire(ahb);
        return 0;
    }
    return -1;
}

int hybris_gralloc_import_buffer(buffer_handle_t raw_handle, buffer_handle_t *out_handle)
{
    /* client-side window buffers are always locally allocated; import only
     * existed for hybris' server-side buffer path (not compiled in) */
    (void) raw_handle;
    (void) out_handle;
    return -1;
}

int hybris_gralloc_lock(buffer_handle_t handle, int usage, int l, int t, int w, int h, void **vaddr)
{
    int ret = hybris_gralloc_retain(handle);
    if (ret)
        return ret;

    pthread_mutex_lock(&_registry_mutex);
    AHardwareBuffer *ahb = _registry.count(handle) ? _registry[handle] : NULL;
    pthread_mutex_unlock(&_registry_mutex);

    if (!ahb)
        return -1;

    ARect rect = { l, t, l + w, t + h };
    /* [hypr-android] AHARDWAREBUFFER_USAGE_CPU_MASK отсутствует в NDK-хедере:
     * CPU_READ_MASK 0xF | CPU_WRITE_MASK 0xF0 */
    uint64_t u = _gr_to_ahb_usage(usage) & 0xFFull;
    return AHardwareBuffer_lock(ahb, u, -1, w || h ? &rect : NULL, vaddr);
}

int hybris_gralloc_unlock(buffer_handle_t handle)
{
    pthread_mutex_lock(&_registry_mutex);
    AHardwareBuffer *ahb = _registry.count(handle) ? _registry[handle] : NULL;
    pthread_mutex_unlock(&_registry_mutex);

    if (!ahb)
        return -1;
    return AHardwareBuffer_unlock(ahb, NULL);
}

/* framebuffer-only helpers: meaningless without the fbdev platform */
int hybris_gralloc_fbdev_format(void) { return 0; }
int hybris_gralloc_fbdev_framebuffer_count(void) { return 0; }
int hybris_gralloc_fbdev_setSwapInterval(int interval) { (void) interval; return 0; }
int hybris_gralloc_fbdev_post(buffer_handle_t handle) { (void) handle; return -1; }
int hybris_gralloc_fbdev_width(void) { return 0; }
int hybris_gralloc_fbdev_height(void) { return 0; }

} /* extern "C" */
