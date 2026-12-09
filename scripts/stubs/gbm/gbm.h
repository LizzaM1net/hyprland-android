/* Урезанный gbm.h (коды формул fourcc = как в Mesa gbm.h / drm_fourcc.h) для Android.
   Реального GBM здесь нет: буферы выделяет alлокатор aquamarine (gralloc/AHardwareBuffer). */
#ifndef __GBM_H__
#define __GBM_H__
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define __gbm_fourcc_code(a, b, c, d) ((uint32_t)(a) | ((uint32_t)(b) << 8) | ((uint32_t)(c) << 16) | ((uint32_t)(d) << 24))
#define GBM_FORMAT_BIGENDIAN __gbm_fourcc_code('-', 'B', 'E', '>')
#define GBM_FORMAT_C8 __gbm_fourcc_code('C', '8')
#define GBM_FORMAT_R8 __gbm_fourcc_code('R', '8')
#define GBM_FORMAT_GR88 __gbm_fourcc_code('G', 'R', '8', '8')
#define GBM_FORMAT_RGB332 __gbm_fourcc_code('R', 'G', 'B', '2')
#define GBM_FORMAT_BGR233 __gbm_fourcc_code('B', 'G', 'R', '3')
#define GBM_FORMAT_XRGB4444 __gbm_fourcc_code('X', 'R', '1', '2')
#define GBM_FORMAT_XBGR4444 __gbm_fourcc_code('X', 'B', '1', '2')
#define GBM_FORMAT_RGBX4444 __gbm_fourcc_code('R', 'X', '1', '2')
#define GBM_FORMAT_BGRX4444 __gbm_fourcc_code('B', 'X', '1', '2')
#define GBM_FORMAT_ARGB4444 __gbm_fourcc_code('A', 'R', '1', '2')
#define GBM_FORMAT_ABGR4444 __gbm_fourcc_code('A', 'B', '1', '2')
#define GBM_FORMAT_RGBA4444 __gbm_fourcc_code('R', 'A', '1', '2')
#define GBM_FORMAT_BGRA4444 __gbm_fourcc_code('B', 'A', '1', '2')
#define GBM_FORMAT_XRGB1555 __gbm_fourcc_code('X', 'R', '1', '5')
#define GBM_FORMAT_XBGR1555 __gbm_fourcc_code('X', 'B', '1', '5')
#define GBM_FORMAT_RGBX5551 __gbm_fourcc_code('R', 'X', '5', '1')
#define GBM_FORMAT_BGRX5551 __gbm_fourcc_code('B', 'X', '5', '1')
#define GBM_FORMAT_ARGB1555 __gbm_fourcc_code('A', 'R', '1', '5')
#define GBM_FORMAT_ABGR1555 __gbm_fourcc_code('A', 'B', '1', '5')
#define GBM_FORMAT_RGBA5551 __gbm_fourcc_code('R', 'A', '5', '1')
#define GBM_FORMAT_BGRA5551 __gbm_fourcc_code('B', 'A', '5', '1')
#define GBM_FORMAT_RGB565 __gbm_fourcc_code('R', 'G', 'B', '6')
#define GBM_FORMAT_BGR565 __gbm_fourcc_code('B', 'G', 'R', '6')
#define GBM_FORMAT_RGB888 __gbm_fourcc_code('R', 'G', '2', '4')
#define GBM_FORMAT_BGR888 __gbm_fourcc_code('B', 'G', '2', '4')
#define GBM_FORMAT_XRGB8888 __gbm_fourcc_code('X', 'R', '2', '4')
#define GBM_FORMAT_XBGR8888 __gbm_fourcc_code('X', 'B', '2', '4')
#define GBM_FORMAT_RGBX8888 __gbm_fourcc_code('R', 'X', '2', '4')
#define GBM_FORMAT_BGRX8888 __gbm_fourcc_code('B', 'X', '2', '4')
#define GBM_FORMAT_ARGB8888 __gbm_fourcc_code('A', 'R', '2', '4')
#define GBM_FORMAT_ABGR8888 __gbm_fourcc_code('A', 'B', '2', '4')
#define GBM_FORMAT_RGBA8888 __gbm_fourcc_code('R', 'A', '2', '4')
#define GBM_FORMAT_BGRA8888 __gbm_fourcc_code('B', 'A', '2', '4')
#define GBM_FORMAT_XRGB2101010 __gbm_fourcc_code('X', 'R', '3', '0')
#define GBM_FORMAT_XBGR2101010 __gbm_fourcc_code('X', 'B', '3', '0')
#define GBM_FORMAT_ARGB2101010 __gbm_fourcc_code('A', 'R', '3', '0')
#define GBM_FORMAT_ABGR2101010 __gbm_fourcc_code('A', 'B', '3', '0')
#define GBM_FORMAT_AXBXGXRX106106106106 __gbm_fourcc_code('A', 'B', '1', '0')
#define GBM_FORMAT_NV12 __gbm_fourcc_code('N', 'V', '1', '2')
#define GBM_FORMAT_XBGR16161616F __gbm_fourcc_code('X', 'B', '4', 'H')
#define GBM_FORMAT_ABGR16161616F __gbm_fourcc_code('A', 'B', '4', 'H')
#define GBM_FORMAT_ABGR16161616 __gbm_fourcc_code('A', 'B', '4', '8')
#define GBM_FORMAT_XBGR16161616 __gbm_fourcc_code('X', 'B', '4', '8')
#define GBM_FORMAT_YUYV __gbm_fourcc_code('Y', 'U', 'Y', 'V')
#define GBM_FORMAT_YVYU __gbm_fourcc_code('Y', 'V', 'Y', 'U')
#define GBM_FORMAT_UYVY __gbm_fourcc_code('U', 'Y', 'V', 'Y')
#define GBM_FORMAT_VYUY __gbm_fourcc_code('V', 'Y', 'U', 'Y')
#define GBM_FORMAT_ABGR8888_PRE __gbm_fourcc_code('A', 'B', '8', 'P')
#define GBM_FORMAT_ARGB8888_PRE __gbm_fourcc_code('A', 'R', '8', 'P')
#define GBM_FORMAT_sRGB8_ALPHA8 __gbm_fourcc_code('_', 's', 'R', '8')

struct gbm_device;
struct gbm_bo;
struct gbm_surface;
struct gbm_format_desc {
   uint32_t format;
   const char *name;
};
enum gbm_bo_format { GBM_BO_FORMAT_XRGB8888, GBM_BO_FORMAT_ARGB8888 };
enum gbm_bo_flags {
   GBM_BO_USE_SCANOUT = (1 << 0), GBM_BO_USE_CURSOR_64X64 = (1 << 1), GBM_BO_USE_RENDERING = (1 << 2),
   GBM_BO_USE_LINEAR = (1 << 4), GBM_BO_USE_PROTECTED = (1 << 5), GBM_BO_USE_FRONT_RENDERING = (1 << 6)
};
#define GBM_BO_IMPORT_EGL_IMAGE 0x5504
#define GBM_BO_IMPORT_FD_MODIFIER 0x550e
#define GBM_BO_PLANES_MAX 4
struct gbm_device *gbm_create_device(int fd);
void gbm_device_destroy(struct gbm_device *gbm);
const char *gbm_device_get_backend_name(struct gbm_device *gbm);
int gbm_device_get_fd(struct gbm_device *gbm);
/* Выделение bo на этом устройстве невозможно: gbm_create_device возвращает NULL,
   ниже — только чтобы клиенты (quickshell screencopy) слинковались и ушли в shm. */
struct gbm_bo *gbm_bo_create(struct gbm_device *gbm, uint32_t width, uint32_t height,
                             uint32_t format, uint32_t flags);
struct gbm_bo *gbm_bo_create_with_modifiers2(struct gbm_device *gbm, uint32_t width, uint32_t height,
                                             uint32_t format, const uint64_t *modifiers,
                                             unsigned int count, uint32_t flags);
int gbm_bo_get_plane_count(struct gbm_bo *bo);
uint64_t gbm_bo_get_modifier(struct gbm_bo *bo);
int gbm_bo_get_fd_for_plane(struct gbm_bo *bo, int plane);
uint32_t gbm_bo_get_stride_for_plane(struct gbm_bo *bo, int plane);
uint32_t gbm_bo_get_offset(struct gbm_bo *bo, int plane);
void gbm_bo_destroy(struct gbm_bo *bo);
#ifdef __cplusplus
}
#endif
#endif
