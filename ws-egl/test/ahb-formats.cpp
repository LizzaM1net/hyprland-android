// ahb-formats — probe which pixel formats this Android GPU/gralloc actually supports.
//
// Android has no eglQueryDmaBufFormatsEXT on this driver, and AHardwareBuffer has
// no "list formats" API. Ground truth is: allocate, import, attach as FBO, AddFB2.
//
// Columns:
//   alloc   AHardwareBuffer_allocate
//   native  EGL_NATIVE_BUFFER_ANDROID  (Android-native import, no fourcc)
//   dmabuf  EGL_LINUX_DMA_BUF_EXT      (Hyprland/linux-dmabuf path)
//   fbo     GLES framebuffer-complete after import (GPU color output / effects)
//   drm     drmModeAddFB2 on /dev/dri/card0 (KMS scanout)
//
// Usage rows:
//   gpu          GPU_SAMPLED | GPU_COLOR          offscreen effects
//   gpu+cpu      + CPU_READ_OFTEN                 Hyprland allocator (forces LINEAR)
//   overlay      + COMPOSER_OVERLAY               display HAL / scanout intent
//   overlay+cpu  overlay + CPU_READ_OFTEN         Hyprland scanout buffers
//
// Does not need Hyprland. Uses vendor EGL (system libEGL), not ws-egl.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>

#include <android/hardware_buffer.h>
#include <drm_fourcc.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <string>
#include <vector>

#ifndef EGL_LINUX_DMA_BUF_EXT
#define EGL_LINUX_DMA_BUF_EXT 0x3270
#endif

struct NativeHandle {
    int version;
    int numFds;
    int numInts;
    int data[0];
};

using GetNativeHandleFn = const NativeHandle* (*)(AHardwareBuffer*);
using GetNativeClientFn = EGLClientBuffer (*)(const AHardwareBuffer*);
using CreateImageFn     = EGLImageKHR (*)(EGLDisplay, EGLContext, EGLenum, EGLClientBuffer, const EGLint*);
using DestroyImageFn    = EGLBoolean (*)(EGLDisplay, EGLImageKHR);
using TargetTextureFn   = void (*)(GLenum, GLeglImageOES);
using QueryFormatsFn    = EGLBoolean (*)(EGLDisplay, EGLint, EGLint*, EGLint*);

static GetNativeHandleFn getNativeHandle;
static GetNativeClientFn getNativeClient;
static CreateImageFn     createImage;
static DestroyImageFn    destroyImage;
static TargetTextureFn   targetTexture;
static QueryFormatsFn    queryFormats;

static EGLDisplay g_dpy = EGL_NO_DISPLAY;
static EGLContext g_ctx = EGL_NO_CONTEXT;
static EGLSurface g_surf = EGL_NO_SURFACE;
static int        g_drmFd = -1;

static const char* ok(bool v) {
    return v ? "ok" : "-";
}

static const char* fourccName(uint32_t f) {
    static char buf[16];
    if (!f)
        return "-";
    if (char* n = drmGetFormatName(f)) {
        snprintf(buf, sizeof(buf), "%s", n);
        free(n);
        return buf;
    }
    snprintf(buf, sizeof(buf), "%c%c%c%c", f, f >> 8, f >> 16, f >> 24);
    return buf;
}

static bool hasGlExt(const char* needle) {
    const char* e = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    return e && strstr(e, needle);
}

static bool hasEglExt(const char* all, const char* needle) {
    return all && strstr(all, needle);
}

struct Format {
    uint32_t    ahb;
    const char* name;
    uint32_t    drm;
    int         bpp; // bytes/pixel for plane0 pitch; 0 = skip dmabuf
    bool        color;
};

// NDK AHardwareBuffer_Format plus HAL BGRA8888 (5), which the NDK enum omits.
static const Format kFormats[] = {
    {1, "RGBA8888", DRM_FORMAT_ABGR8888, 4, true},
    {2, "RGBX8888", DRM_FORMAT_XBGR8888, 4, true},
    {3, "RGB888", DRM_FORMAT_BGR888, 3, true},
    {4, "RGB565", DRM_FORMAT_RGB565, 2, true},
    {5, "BGRA8888", DRM_FORMAT_ARGB8888, 4, true},
    {0x16, "RGBA16F", DRM_FORMAT_ABGR16161616F, 8, true},
    {0x2b, "RGBA1010102", DRM_FORMAT_ABGR2101010, 4, true},
    {0x3b, "RGBA10101010", DRM_FORMAT_AXBXGXRX106106106106, 8, true},
    {0x38, "R8", DRM_FORMAT_R8, 1, true},
    {0x39, "R16UI", DRM_FORMAT_R16, 2, false},
    {0x3a, "RG16UI", DRM_FORMAT_GR1616, 4, false},
    {0x23, "YUV420", DRM_FORMAT_YUV420, 0, false},
    {0x36, "P010", DRM_FORMAT_P010, 0, false},
    {0x30, "D16", DRM_FORMAT_R16, 2, false},
    {0x33, "D32F", 0, 4, false},
    {0x21, "BLOB", 0, 0, false},
};

struct Usage {
    uint64_t    bits;
    const char* name;
};

static const Usage kUsages[] = {
    {AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT, "gpu"},
    {AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT | AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN, "gpu+cpu"},
    {AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT | AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY, "overlay"},
    {AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT | AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY | AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN,
     "overlay+cpu"},
};

static bool initEgl() {
    g_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (g_dpy == EGL_NO_DISPLAY) {
        printf("FAIL: eglGetDisplay\n");
        return false;
    }
    if (!eglInitialize(g_dpy, nullptr, nullptr)) {
        printf("FAIL: eglInitialize 0x%x\n", eglGetError());
        return false;
    }

    const EGLint attrs[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    EGLConfig cfg{};
    EGLint    n = 0;
    if (!eglChooseConfig(g_dpy, attrs, &cfg, 1, &n) || n < 1) {
        printf("FAIL: eglChooseConfig 0x%x\n", eglGetError());
        return false;
    }

    const EGLint ctxAttrs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    g_ctx                   = eglCreateContext(g_dpy, cfg, EGL_NO_CONTEXT, ctxAttrs);
    if (g_ctx == EGL_NO_CONTEXT) {
        printf("FAIL: eglCreateContext 0x%x\n", eglGetError());
        return false;
    }

    if (eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, g_ctx))
        return true;

    const EGLint pbuf[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
    g_surf              = eglCreatePbufferSurface(g_dpy, cfg, pbuf);
    if (g_surf == EGL_NO_SURFACE || !eglMakeCurrent(g_dpy, g_surf, g_surf, g_ctx)) {
        printf("FAIL: eglMakeCurrent 0x%x\n", eglGetError());
        return false;
    }
    return true;
}

static void loadProcs() {
    if (void* lib = dlopen("libnativewindow.so", RTLD_NOW | RTLD_LOCAL))
        getNativeHandle = reinterpret_cast<GetNativeHandleFn>(dlsym(lib, "AHardwareBuffer_getNativeHandle"));
    getNativeClient = reinterpret_cast<GetNativeClientFn>(eglGetProcAddress("eglGetNativeClientBufferANDROID"));
    createImage     = reinterpret_cast<CreateImageFn>(eglGetProcAddress("eglCreateImageKHR"));
    destroyImage    = reinterpret_cast<DestroyImageFn>(eglGetProcAddress("eglDestroyImageKHR"));
    targetTexture   = reinterpret_cast<TargetTextureFn>(eglGetProcAddress("glEGLImageTargetTexture2DOES"));
    queryFormats    = reinterpret_cast<QueryFormatsFn>(eglGetProcAddress("eglQueryDmaBufFormatsEXT"));
}

static bool fboFromImage(EGLImageKHR image) {
    if (!targetTexture || image == EGL_NO_IMAGE_KHR)
        return false;

    GLuint tex = 0, fbo = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glGetError();
    targetTexture(GL_TEXTURE_2D, image);
    GLenum err = glGetError();
    GLenum tgt = GL_TEXTURE_2D;
    if (err != GL_NO_ERROR) {
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindTexture(GL_TEXTURE_EXTERNAL_OES, tex);
        glGetError();
        targetTexture(GL_TEXTURE_EXTERNAL_OES, image);
        err = glGetError();
        tgt = GL_TEXTURE_EXTERNAL_OES;
        if (err != GL_NO_ERROR) {
            glDeleteTextures(1, &tex);
            return false;
        }
    }

    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, tgt, tex, 0);
    const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &tex);
    return ok;
}

static bool tryNativeImport(AHardwareBuffer* ahb, bool* fboOut) {
    *fboOut = false;
    if (!createImage || !getNativeClient)
        return false;
    EGLClientBuffer nb = getNativeClient(ahb);
    if (!nb)
        return false;
    const EGLint attribs[] = {EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};
    EGLImageKHR  image     = createImage(g_dpy, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID, nb, attribs);
    if (image == EGL_NO_IMAGE_KHR) {
        eglGetError();
        return false;
    }
    *fboOut = fboFromImage(image);
    destroyImage(g_dpy, image);
    return true;
}

static bool tryDmabufImport(AHardwareBuffer* ahb, const Format& fmt, const AHardwareBuffer_Desc& real, bool* fboOut) {
    *fboOut = false;
    if (!createImage || !getNativeHandle || !fmt.drm || !fmt.bpp)
        return false;
    const NativeHandle* h = getNativeHandle(ahb);
    if (!h || h->numFds < 1)
        return false;

    const EGLint pitch   = static_cast<EGLint>(real.stride * fmt.bpp);
    const EGLint attribs[] = {
        EGL_WIDTH,
        static_cast<EGLint>(real.width),
        EGL_HEIGHT,
        static_cast<EGLint>(real.height),
        EGL_LINUX_DRM_FOURCC_EXT,
        static_cast<EGLint>(fmt.drm),
        EGL_DMA_BUF_PLANE0_FD_EXT,
        h->data[0],
        EGL_DMA_BUF_PLANE0_OFFSET_EXT,
        0,
        EGL_DMA_BUF_PLANE0_PITCH_EXT,
        pitch,
        EGL_IMAGE_PRESERVED_KHR,
        EGL_TRUE,
        EGL_NONE,
    };
    EGLImageKHR image = createImage(g_dpy, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, nullptr, attribs);
    if (image == EGL_NO_IMAGE_KHR) {
        eglGetError();
        return false;
    }
    *fboOut = fboFromImage(image);
    destroyImage(g_dpy, image);
    return true;
}

static bool tryAddFb2(AHardwareBuffer* ahb, const Format& fmt, const AHardwareBuffer_Desc& real) {
    if (g_drmFd < 0 || !getNativeHandle || !fmt.drm || !fmt.bpp)
        return false;
    const NativeHandle* h = getNativeHandle(ahb);
    if (!h || h->numFds < 1)
        return false;
    uint32_t gem = 0;
    if (drmPrimeFDToHandle(g_drmFd, h->data[0], &gem) != 0)
        return false;
    uint32_t handles[4] = {gem, 0, 0, 0};
    uint32_t pitches[4] = {static_cast<uint32_t>(real.stride * fmt.bpp), 0, 0, 0};
    uint32_t offsets[4] = {0, 0, 0, 0};
    uint32_t fb         = 0;
    const int rc        = drmModeAddFB2(g_drmFd, real.width, real.height, fmt.drm, handles, pitches, offsets, &fb, 0);
    if (rc == 0 && fb)
        drmModeRmFB(g_drmFd, fb);
    drmCloseBufferHandle(g_drmFd, gem);
    return rc == 0;
}

static bool tryGlInternal(GLenum internal, GLenum format, GLenum type) {
    GLuint tex = 0, fbo = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGetError();
    glTexImage2D(GL_TEXTURE_2D, 0, internal, 64, 64, 0, format, type, nullptr);
    if (glGetError() != GL_NO_ERROR) {
        glDeleteTextures(1, &tex);
        return false;
    }
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &tex);
    return complete;
}

int main() {
    printf("ahb-formats: vendor EGL + AHardwareBuffer + optional vs-drm\n");
    if (!initEgl())
        return 1;
    loadProcs();
    g_drmFd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);

    const char* eglExt = eglQueryString(g_dpy, EGL_EXTENSIONS);
    printf("\n=== EGL / GLES ===\n");
    printf("EGL vendor   %s\n", eglQueryString(g_dpy, EGL_VENDOR));
    printf("EGL version  %s\n", eglQueryString(g_dpy, EGL_VERSION));
    printf("GL vendor    %s\n", glGetString(GL_VENDOR));
    printf("GL renderer  %s\n", glGetString(GL_RENDERER));
    printf("GL version   %s\n", glGetString(GL_VERSION));
    printf("EGL_EXT_image_dma_buf_import            %s\n", ok(hasEglExt(eglExt, "EGL_EXT_image_dma_buf_import")));
    printf("EGL_EXT_image_dma_buf_import_modifiers  %s\n", ok(hasEglExt(eglExt, "EGL_EXT_image_dma_buf_import_modifiers")));
    printf("EGL_ANDROID_image_native_buffer         %s\n", ok(hasEglExt(eglExt, "EGL_ANDROID_image_native_buffer")));
    printf("eglQueryDmaBufFormatsEXT                %s\n", queryFormats ? "present" : "-");
    printf("eglGetNativeClientBufferANDROID         %s\n", getNativeClient ? "present" : "-");
    printf("AHardwareBuffer_getNativeHandle         %s\n", getNativeHandle ? "present" : "-");
    printf("GL_EXT_color_buffer_half_float          %s\n", ok(hasGlExt("GL_EXT_color_buffer_half_float")));
    printf("GL_EXT_color_buffer_float               %s\n", ok(hasGlExt("GL_EXT_color_buffer_float")));
    printf("drm card0                               %s\n", g_drmFd >= 0 ? "open" : "unavailable");

    if (queryFormats) {
        EGLint len = 0;
        if (queryFormats(g_dpy, 0, nullptr, &len) && len > 0) {
            std::vector<EGLint> fmts(static_cast<size_t>(len));
            if (queryFormats(g_dpy, len, fmts.data(), &len)) {
                printf("eglQueryDmaBufFormatsEXT (%d):", len);
                for (int i = 0; i < len; ++i)
                    printf(" %s", fourccName(static_cast<uint32_t>(fmts[i])));
                printf("\n");
            }
        } else
            printf("eglQueryDmaBufFormatsEXT call failed 0x%x\n", eglGetError());
    } else
        printf("no format query entry point — probing by allocate/import\n");

    printf("\n=== GLES internal FBO (no AHardwareBuffer) ===\n");
    struct GlFmt {
        const char* name;
        GLenum      internal;
        GLenum      format;
        GLenum      type;
    };
    const GlFmt glFmts[] = {
        {"RGBA8", GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE},
        {"RGB8", GL_RGB8, GL_RGB, GL_UNSIGNED_BYTE},
        {"RGB565", GL_RGB565, GL_RGB, GL_UNSIGNED_SHORT_5_6_5},
        {"RGB10_A2", GL_RGB10_A2, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV},
        {"RGBA16F", GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT},
        {"RGB16F", GL_RGB16F, GL_RGB, GL_HALF_FLOAT},
        {"R16F", GL_R16F, GL_RED, GL_HALF_FLOAT},
        {"RG16F", GL_RG16F, GL_RG, GL_HALF_FLOAT},
        {"RGBA32F", GL_RGBA32F, GL_RGBA, GL_FLOAT},
    };
    for (const auto& g : glFmts)
        printf("  %-10s  %s\n", g.name, tryGlInternal(g.internal, g.format, g.type) ? "renderable" : "-");

    printf("\n=== AHardwareBuffer ===\n");
    printf("%-14s %-12s %4s %5s %6s %6s %4s %4s %6s %s\n", "format", "usage", "isSup", "alloc", "native", "dmabuf", "fbo", "drm", "stride", "fourcc");

    struct Hit {
        std::string name;
        bool        fx     = false;
        bool        scan   = false;
        bool        dmabuf = false;
    };
    std::vector<Hit> hits;

    for (const auto& fmt : kFormats) {
        Hit hit;
        hit.name = fmt.name;
        for (const auto& usage : kUsages) {
            AHardwareBuffer_Desc desc{};
            if (fmt.ahb == AHARDWAREBUFFER_FORMAT_BLOB) {
                desc.width  = 256;
                desc.height = 1;
            } else {
                desc.width  = 64;
                desc.height = 64;
            }
            desc.layers = 1;
            desc.format = fmt.ahb;
            desc.usage  = usage.bits;

            const int  supported = AHardwareBuffer_isSupported(&desc);
            AHardwareBuffer* ahb = nullptr;
            const int        err = AHardwareBuffer_allocate(&desc, &ahb);
            const bool       allocated = err == 0 && ahb;

            bool native = false, dmabuf = false, fboN = false, fboD = false, drm = false;
            uint32_t stride = 0;
            if (allocated) {
                AHardwareBuffer_Desc real{};
                AHardwareBuffer_describe(ahb, &real);
                stride = real.stride;
                if (fmt.ahb != AHARDWAREBUFFER_FORMAT_BLOB) {
                    native = tryNativeImport(ahb, &fboN);
                    dmabuf = tryDmabufImport(ahb, fmt, real, &fboD);
                    drm    = tryAddFb2(ahb, fmt, real);
                }
                AHardwareBuffer_release(ahb);
            }

            const bool fbo = fboN || fboD;
            if (allocated && fbo && fmt.color)
                hit.fx = true;
            if (allocated && drm)
                hit.scan = true;
            if (allocated && dmabuf)
                hit.dmabuf = true;

            char allocBuf[16];
            if (allocated)
                snprintf(allocBuf, sizeof(allocBuf), "ok");
            else
                snprintf(allocBuf, sizeof(allocBuf), "%d", err);

            printf(" %-14s %-12s %4s %5s %6s %6s %4s %4s %6u %s\n", fmt.name, usage.name, supported ? "Y" : "n", allocBuf, ok(native), ok(dmabuf), ok(fbo), ok(drm), stride,
                   fourccName(fmt.drm));
        }
        hits.push_back(hit);
    }

    printf("\n=== summary (any usage) ===\n");
    printf("effects (AHB + FBO):");
    for (const auto& h : hits)
        if (h.fx)
            printf(" %s", h.name.c_str());
    printf("\nscanout (AddFB2):   ");
    for (const auto& h : hits)
        if (h.scan)
            printf(" %s", h.name.c_str());
    printf("\ndmabuf import:      ");
    for (const auto& h : hits)
        if (h.dmabuf)
            printf(" %s", h.name.c_str());
    printf("\n");
    printf("GLES RGBA16F FBO is the GPU-only effects path; AHB RGBA16F + dmabuf is what Hyprland's fp16Supported() wants.\n");

    if (g_drmFd >= 0)
        close(g_drmFd);
    eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (g_surf != EGL_NO_SURFACE)
        eglDestroySurface(g_dpy, g_surf);
    eglDestroyContext(g_dpy, g_ctx);
    eglTerminate(g_dpy);
    return 0;
}
