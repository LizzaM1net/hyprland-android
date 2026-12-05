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
