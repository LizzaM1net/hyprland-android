/* libudev.h — минимальный API libudev для Android (без демона udevd).
 * Ровно то, что использует libinput (path-бэкенд, quirks) и могут использовать другие потребители.
 * Раскладка и прототипы совместимы с systemd/libudev.h; всё читается напрямую из sysfs. */
#ifndef _LIBUDEV_H_
#define _LIBUDEV_H_

#include <sys/types.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct udev;
struct udev_device;

/* контекст */
struct udev*       udev_new(void);
struct udev*       udev_ref(struct udev* udev);
struct udev*       udev_unref(struct udev* udev);
void*              udev_get_userdata(const struct udev* udev);
void               udev_set_userdata(struct udev* udev, void* userdata);

/* устройства */
struct udev_device* udev_device_new_from_syspath(struct udev* udev, const char* syspath);
struct udev_device* udev_device_new_from_devpath(struct udev* udev, const char* devpath);
struct udev_device* udev_device_new_from_devnum(struct udev* udev, char type, dev_t devnum);
struct udev_device* udev_device_new_from_subsystem_sysname(struct udev* udev, const char* subsystem, const char* sysname);
struct udev_device* udev_device_new_from_environment(struct udev* udev);
struct udev_device* udev_device_ref(struct udev_device* udev_device);
struct udev_device* udev_device_unref(struct udev_device* udev_device);
struct udev*        udev_device_get_udev(const struct udev_device* udev_device);

const char* udev_device_get_devpath(struct udev_device* udev_device);
const char* udev_device_get_subsystem(struct udev_device* udev_device);
const char* udev_device_get_devtype(struct udev_device* udev_device);
const char* udev_device_get_syspath(const struct udev_device* udev_device);
const char* udev_device_get_sysname(const struct udev_device* udev_device);
const char* udev_device_get_sysnum(const struct udev_device* udev_device);
const char* udev_device_get_devnode(struct udev_device* udev_device);
dev_t       udev_device_get_devnum(const struct udev_device* udev_device);
const char* udev_device_get_driver(struct udev_device* udev_device);
const char* udev_device_get_action(struct udev_device* udev_device);
uint64_t    udev_device_get_seqnum(const struct udev_device* udev_device);
uint64_t    udev_device_get_usec_since_initialized(const struct udev_device* udev_device);
const char* udev_device_get_sysattr_value(struct udev_device* udev_device, const char* sysattr);

/* свойства: из uevent-файла устройства (+ родителей), для input — вычисленные ID_INPUT_* как у udev builtin input_id */
const char*        udev_device_get_property_value(const struct udev_device* udev_device, const char* key);
struct udev_list_entry* udev_device_get_properties_list_entry(const struct udev_device* udev_device);
int                udev_device_get_is_initialized(const struct udev_device* udev_device);
int                udev_device_has_tag(const struct udev_device* udev_device, const char* tag);

struct udev_device* udev_device_get_parent(const struct udev_device* udev_device);
struct udev_device* udev_device_get_parent_with_subsystem_devtype(const struct udev_device* udev_device, const char* subsystem, const char* devtype);

/* список (заглушка): всегда пустой */
struct udev_list_entry;
/* помощники для __attribute__((cleanup)) — как в systemd/libudev.h */
static inline void udev_unrefp(struct udev** p) {
    if (*p)
        *p = udev_unref(*p);
}
static inline void udev_device_unrefp(struct udev_device** p) {
    if (*p)
        *p = udev_device_unref(*p);
}
struct udev_enumerate;
struct udev_monitor;
static inline void udev_enumerate_unrefp(struct udev_enumerate** p) {
    (void)p;
}
static inline void udev_monitor_unrefp(struct udev_monitor** p) {
    (void)p;
}

struct udev_list_entry* udev_list_entry_get_next(struct udev_list_entry* list_entry);
struct udev_list_entry* udev_list_entry_get_by_name(struct udev_list_entry* list_entry, const char* name);
const char*             udev_list_entry_get_name(struct udev_list_entry* list_entry);
const char*             udev_list_entry_get_value(struct udev_list_entry* list_entry);

#ifdef __cplusplus
}
#endif

#endif
