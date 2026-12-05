/*
 * [hypr-android] Forwarder: the only thing the vendored libhybris code uses
 * from <hardware/gralloc.h> is the GRALLOC_USAGE_* bits, which live in our
 * compact <system/window.h> (no gralloc HAL exists in bionic userspace).
 */
#ifndef HYPR_ANDROID_HARDWARE_GRALLOC_H
#define HYPR_ANDROID_HARDWARE_GRALLOC_H

#include <system/window.h>

#endif
