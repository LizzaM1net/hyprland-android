// gbm stub для Android: реального GBM (Mesa) для PowerVR на стоковом Android нет.
// Буферы выделяет alлокатор aquamarine (AHardwareBuffer/gralloc), а EGL идёт через EGL_DEFAULT_DISPLAY.
#include "gbm.h"
struct gbm_device {
    int fd;
};
struct gbm_device* gbm_create_device(int fd) {
    (void)fd;
    return NULL; // осознанно: GBM-путь не используется
}
void gbm_device_destroy(struct gbm_device* gbm) {
    (void)gbm;
}
const char* gbm_device_get_backend_name(struct gbm_device* gbm) {
    (void)gbm;
    return "android-stub";
}
int gbm_device_get_fd(struct gbm_device* gbm) {
    return gbm ? gbm->fd : -1;
}
struct gbm_bo* gbm_bo_create(struct gbm_device* gbm, uint32_t width, uint32_t height,
                             uint32_t format, uint32_t flags) {
    (void)gbm; (void)width; (void)height; (void)format; (void)flags;
    return NULL;
}
struct gbm_bo* gbm_bo_create_with_modifiers2(struct gbm_device* gbm, uint32_t width, uint32_t height,
                                             uint32_t format, const uint64_t* modifiers,
                                             unsigned int count, uint32_t flags) {
    (void)gbm; (void)width; (void)height; (void)format; (void)modifiers; (void)count; (void)flags;
    return NULL;
}
int gbm_bo_get_plane_count(struct gbm_bo* bo) { (void)bo; return 0; }
uint64_t gbm_bo_get_modifier(struct gbm_bo* bo) { (void)bo; return 0; }
int gbm_bo_get_fd_for_plane(struct gbm_bo* bo, int plane) { (void)bo; (void)plane; return -1; }
uint32_t gbm_bo_get_stride_for_plane(struct gbm_bo* bo, int plane) { (void)bo; (void)plane; return 0; }
uint32_t gbm_bo_get_offset(struct gbm_bo* bo, int plane) { (void)bo; (void)plane; return 0; }
void gbm_bo_destroy(struct gbm_bo* bo) { (void)bo; }
