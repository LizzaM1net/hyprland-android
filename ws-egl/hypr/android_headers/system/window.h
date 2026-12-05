/*
 * [hypr-android] Compact, self-contained stand-in for AOSP <system/window.h>
 * (NDK does not ship the ANativeWindow producer vtable ABI).
 *
 * Definitions copied textually from AOSP android-15.0.0_r1:
 *   - libs/nativebase/include/nativebase/nativebase.h
 *     (android_native_base_t, ANativeWindowBuffer, ANDROID_NATIVE_BUFFER_MAGIC)
 *   - libs/nativewindow/include/system/window.h
 *     (struct ANativeWindow + vtable, NATIVE_WINDOW_* enums, ANDROID_NATIVE_WINDOW_MAGIC)
 *   - libs/nativewindow/include/apex/window.h
 *     (ANATIVEWINDOW_PERFORM_* numeric values)
 * Struct layouts are the frozen producer/consumer ABI since Android Q (the
 * modern 64-bit usage + layerCount layout) — matches what a current vendor
 * EGL blob dereferences behind our fake ANativeWindow.
 */
#ifndef HYPR_ANDROID_SYSTEM_WINDOW_H
#define HYPR_ANDROID_SYSTEM_WINDOW_H

#include <cutils/native_handle.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/cdefs.h>
#include <unistd.h>

__BEGIN_DECLS

#define ANDROID_NATIVE_MAKE_CONSTANT(a, b, c, d) \
    (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))

#define ANDROID_NATIVE_WINDOW_MAGIC  ANDROID_NATIVE_MAKE_CONSTANT('_','w','n','d')
#define ANDROID_NATIVE_BUFFER_MAGIC  ANDROID_NATIVE_MAKE_CONSTANT('_','b','f','r')

/* === nativebase.h === */

typedef struct android_native_base_t
{
    int magic;
    int version;
    void* reserved[4];
    void (*incRef)(struct android_native_base_t* base);
    void (*decRef)(struct android_native_base_t* base);
} android_native_base_t;

/* === nativebase.h: ANativeWindowBuffer (Q+ layout) === */

typedef struct ANativeWindowBuffer
{
#ifdef __cplusplus
    ANativeWindowBuffer() {
        common.magic = ANDROID_NATIVE_BUFFER_MAGIC;
        common.version = sizeof(ANativeWindowBuffer);
        memset(common.reserved, 0, sizeof(common.reserved));
    }
#endif

    struct android_native_base_t common;

    int width;
    int height;
    int stride;
    int format;
    int usage_deprecated;
    uintptr_t layerCount;

    void* reserved[1];

    const native_handle_t* handle;
    uint64_t usage;

    void* reserved_proc[8 - (sizeof(uint64_t) / sizeof(void*))];
} ANativeWindowBuffer_t;

typedef struct ANativeWindowBuffer ANativeWindowBuffer;

typedef ANativeWindowBuffer_t android_native_buffer_t;

/* === system/window.h: struct ANativeWindow (producer vtable) === */

struct ANativeWindow
{
#ifdef __cplusplus
    ANativeWindow()
        : flags(0), minSwapInterval(0), maxSwapInterval(0), xdpi(0), ydpi(0)
    {
        common.magic = ANDROID_NATIVE_WINDOW_MAGIC;
        common.version = sizeof(ANativeWindow);
        memset(common.reserved, 0, sizeof(common.reserved));
    }

    void incStrong(const void* /*id*/) const {
        common.incRef(const_cast<android_native_base_t*>(&common));
    }
    void decStrong(const void* /*id*/) const {
        common.decRef(const_cast<android_native_base_t*>(&common));
    }
#endif

    struct android_native_base_t common;

    const uint32_t flags;

    const int   minSwapInterval;

    const int   maxSwapInterval;

    const float xdpi;
    const float ydpi;

    intptr_t    oem[4];

    int     (*setSwapInterval)(struct ANativeWindow* window, int interval);

    int     (*dequeueBuffer_DEPRECATED)(struct ANativeWindow* window,
                struct ANativeWindowBuffer** buffer);

    int     (*lockBuffer_DEPRECATED)(struct ANativeWindow* window,
                struct ANativeWindowBuffer* buffer);

    int     (*queueBuffer_DEPRECATED)(struct ANativeWindow* window,
                struct ANativeWindowBuffer* buffer);

    int     (*query)(const struct ANativeWindow* window, int what, int* value);

    int     (*perform)(struct ANativeWindow* window, int operation, ...);

    int     (*cancelBuffer_DEPRECATED)(struct ANativeWindow* window,
                struct ANativeWindowBuffer* buffer);

    int     (*dequeueBuffer)(struct ANativeWindow* window,
                struct ANativeWindowBuffer** buffer, int* fenceFd);

    int     (*queueBuffer)(struct ANativeWindow* window,
                struct ANativeWindowBuffer* buffer, int fenceFd);

    int     (*cancelBuffer)(struct ANativeWindow* window,
                struct ANativeWindowBuffer* buffer, int fenceFd);
};

typedef struct ANativeWindow android_native_window_t;

typedef struct android_native_rect_t
{
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} android_native_rect_t;

/* (NO_ERROR / BAD_VALUE intentionally not defined here — upstream
 * nativewindowbase.h provides them.) */

/* === NATIVE_WINDOW query opcodes === */

enum {
    NATIVE_WINDOW_WIDTH                     = 0,
    NATIVE_WINDOW_HEIGHT                    = 1,
    NATIVE_WINDOW_FORMAT                    = 2,
    NATIVE_WINDOW_MIN_UNDEQUEUED_BUFFERS    = 3,
    NATIVE_WINDOW_QUEUES_TO_WINDOW_COMPOSER = 4,
    NATIVE_WINDOW_CONSUMER_RUNNING_BEHIND   = 5,
    NATIVE_WINDOW_DEFAULT_WIDTH             = 6,
    NATIVE_WINDOW_DEFAULT_HEIGHT            = 7,
    NATIVE_WINDOW_TRANSFORM_HINT            = 8,
    /* 9 removed in modern AOSP; legacy NATIVE_WINDOW_CONCRETE_TYPE users
     * (nativewindowbase.cpp diagnostics) never receive it from a modern blob */
    NATIVE_WINDOW_CONCRETE_TYPE             = 9,
    NATIVE_WINDOW_CONSUMER_USAGE_BITS       = 10,
    NATIVE_WINDOW_STICKY_TRANSFORM          = 11,
    NATIVE_WINDOW_DEFAULT_DATASPACE         = 12,
    NATIVE_WINDOW_BUFFER_AGE                = 13,
    NATIVE_WINDOW_LAST_DEQUEUE_DURATION     = 14,
    NATIVE_WINDOW_LAST_QUEUE_DURATION       = 15,
    NATIVE_WINDOW_LAYER_COUNT               = 16,
    NATIVE_WINDOW_IS_VALID                  = 17,
    NATIVE_WINDOW_FRAME_TIMESTAMPS_SUPPORTS_PRESENT = 18,
    NATIVE_WINDOW_CONSUMER_IS_PROTECTED     = 19,
    NATIVE_WINDOW_DATASPACE                 = 20,
    NATIVE_WINDOW_MAX_BUFFER_COUNT          = 21,
};

/* === NATIVE_WINDOW perform opcodes (incl. ANATIVEWINDOW_PERFORM_* aliases) === */

enum {
    NATIVE_WINDOW_SET_USAGE                       = 0,
    NATIVE_WINDOW_CONNECT                         = 1,
    NATIVE_WINDOW_DISCONNECT                      = 2,
    NATIVE_WINDOW_SET_CROP                        = 3,
    NATIVE_WINDOW_SET_BUFFER_COUNT                = 4,
    NATIVE_WINDOW_SET_BUFFERS_GEOMETRY            = 5,
    NATIVE_WINDOW_SET_BUFFERS_TRANSFORM           = 6,
    NATIVE_WINDOW_SET_BUFFERS_TIMESTAMP           = 7,
    NATIVE_WINDOW_SET_BUFFERS_DIMENSIONS          = 8,
    NATIVE_WINDOW_SET_BUFFERS_FORMAT              = 9,
    NATIVE_WINDOW_SET_SCALING_MODE                = 10,
    NATIVE_WINDOW_LOCK                            = 11,
    NATIVE_WINDOW_UNLOCK_AND_POST                 = 12,
    NATIVE_WINDOW_API_CONNECT                     = 13,
    NATIVE_WINDOW_API_DISCONNECT                  = 14,
    NATIVE_WINDOW_SET_BUFFERS_USER_DIMENSIONS     = 15,
    NATIVE_WINDOW_SET_POST_TRANSFORM_CROP         = 16,
    NATIVE_WINDOW_SET_BUFFERS_STICKY_TRANSFORM    = 17,
    NATIVE_WINDOW_SET_SIDEBAND_STREAM             = 18,
    NATIVE_WINDOW_SET_BUFFERS_DATASPACE           = 19,
    NATIVE_WINDOW_SET_SURFACE_DAMAGE              = 20,
    NATIVE_WINDOW_SET_SHARED_BUFFER_MODE          = 21,
    NATIVE_WINDOW_SET_AUTO_REFRESH                = 22,
    NATIVE_WINDOW_GET_REFRESH_CYCLE_DURATION      = 23,
    NATIVE_WINDOW_GET_NEXT_FRAME_ID               = 24,
    NATIVE_WINDOW_ENABLE_FRAME_TIMESTAMPS         = 25,
    NATIVE_WINDOW_GET_COMPOSITOR_TIMING           = 26,
    NATIVE_WINDOW_GET_FRAME_TIMESTAMPS            = 27,
    NATIVE_WINDOW_SET_USAGE64                     = 30,
    NATIVE_WINDOW_GET_CONSUMER_USAGE64            = 31,
    NATIVE_WINDOW_SET_BUFFERS_SMPTE2086_METADATA  = 32,
    NATIVE_WINDOW_SET_BUFFERS_CTA861_3_METADATA   = 33,
    NATIVE_WINDOW_SET_BUFFERS_HDR10_PLUS_METADATA = 34,
    NATIVE_WINDOW_SET_AUTO_PREROTATION            = 35,
};

/* === misc === */

enum {
    NATIVE_WINDOW_API_EGL   = 1,
    NATIVE_WINDOW_API_CPU   = 2,
    NATIVE_WINDOW_API_MEDIA = 3,
    NATIVE_WINDOW_API_CAMERA = 4,
};

enum {
    NATIVE_WINDOW_FRAMEBUFFER = 0,
    NATIVE_WINDOW_SURFACE     = 1,
};

static const int64_t NATIVE_WINDOW_TIMESTAMP_AUTO = (-9223372036854775807LL - 1);
static const int64_t NATIVE_WINDOW_TIMESTAMP_PENDING = -2;
static const int64_t NATIVE_WINDOW_TIMESTAMP_INVALID = -1;

/* === system/graphics.h subset === */

enum {
    HAL_PIXEL_FORMAT_RGBA_8888          = 1,
    HAL_PIXEL_FORMAT_RGBX_8888          = 2,
    HAL_PIXEL_FORMAT_RGB_565            = 4,
    HAL_PIXEL_FORMAT_BGRA_8888          = 5,
};

/* dataspace subset used by nativewindowbase.cpp */
enum {
    HAL_DATASPACE_UNKNOWN = 0,
};

/* === legacy gralloc usage bits (android14 hardware/gralloc.h) === */

enum {
    GRALLOC_USAGE_SW_READ_NEVER         = 0x00000000U,
    GRALLOC_USAGE_SW_READ_RARELY        = 0x00000002U,
    GRALLOC_USAGE_SW_READ_OFTEN         = 0x00000003U,
    GRALLOC_USAGE_SW_READ_MASK          = 0x0000000FU,
    GRALLOC_USAGE_SW_WRITE_NEVER        = 0x00000000U,
    GRALLOC_USAGE_SW_WRITE_RARELY       = 0x00000020U,
    GRALLOC_USAGE_SW_WRITE_OFTEN        = 0x00000030U,
    GRALLOC_USAGE_SW_WRITE_MASK         = 0x000000F0U,
    GRALLOC_USAGE_HW_TEXTURE            = 0x00000100U,
    GRALLOC_USAGE_HW_RENDER             = 0x00000200U,
    GRALLOC_USAGE_HW_2D                 = 0x00000400U,
    GRALLOC_USAGE_HW_COMPOSER           = 0x00000800U,
    GRALLOC_USAGE_HW_FB                 = 0x00001000U,
    GRALLOC_USAGE_EXTERNAL_DISP         = 0x00002000U,
    GRALLOC_USAGE_PROTECTED             = 0x00004000U,
    GRALLOC_USAGE_CURSOR                = 0x00008000U,
};

typedef uint64_t gralloc_usage_bits_t;

/* [hypr-android] No gralloc HAL in bionic userspace — allocation is backed by
 * AHardwareBuffer (see ws-egl/hypr/gralloc_ahb.cpp implementing the
 * hybris/gralloc/gralloc.h contract). */

__END_DECLS

#endif /* HYPR_ANDROID_SYSTEM_WINDOW_H */
