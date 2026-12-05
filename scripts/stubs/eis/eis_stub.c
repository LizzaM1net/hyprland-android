// libeis stub for Android: Emulated Input Server is not available on the device (no portal / no
// libei clients). Every call fails the way libeis fails on error: eis_new() returns NULL, integer
// results are negative errno, pointer results NULL. Hyprland checks for these (CEis/InputCapture).
#include <libeis.h>
#include <errno.h>

struct eis *
eis_new(void *user_data) {
    return NULL;
}

struct eis *
eis_unref(struct eis *eis) {
    return NULL;
}

int
eis_setup_backend_socket(struct eis *ctx, const char *path) {
    return -EINVAL;
}

int
eis_backend_fd_add_client(struct eis *ctx) {
    return -EINVAL;
}

int
eis_get_fd(struct eis *eis) {
    return -EINVAL;
}

void
eis_dispatch(struct eis *eis) {
    
}

struct eis_event *
eis_get_event(struct eis *eis) {
    return NULL;
}

uint64_t
eis_now(struct eis *eis) {
    return 0;
}

struct eis_event *
eis_event_unref(struct eis_event *event) {
    return NULL;
}

enum eis_event_type
eis_event_get_type(struct eis_event *event) {
    return 0;
}

struct eis_client *
eis_event_get_client(struct eis_event *event) {
    return NULL;
}

struct eis_device *
eis_event_get_device(struct eis_event *event) {
    return NULL;
}

bool
eis_event_seat_has_capability(struct eis_event *event, enum eis_device_capability cap) {
    return false;
}

void
eis_client_connect(struct eis_client *client) {
    
}

void
eis_client_disconnect(struct eis_client *client) {
    
}

bool
eis_client_is_sender(struct eis_client *client) {
    return false;
}

const char *
eis_client_get_name(struct eis_client *client) {
    return NULL;
}

struct eis_seat *
eis_client_new_seat(struct eis_client *client, const char *name) {
    return NULL;
}

void
eis_seat_add(struct eis_seat *seat) {
    
}

struct eis_seat *
eis_seat_unref(struct eis_seat *seat) {
    return NULL;
}

void
eis_seat_configure_capability(struct eis_seat *seat, enum eis_device_capability cap) {
    
}

void
eis_device_add(struct eis_device *device) {
    
}

struct eis_device *
eis_device_unref(struct eis_device *device) {
    return NULL;
}

void
eis_device_remove(struct eis_device *device) {
    
}

void
eis_device_resume(struct eis_device *device) {
    
}

void
eis_device_configure_name(struct eis_device *device, const char *name) {
    
}

void
eis_device_configure_capability(struct eis_device *device, enum eis_device_capability cap) {
    
}

void
eis_device_start_emulating(struct eis_device *device, uint32_t sequence) {
    
}

void
eis_device_stop_emulating(struct eis_device *device) {
    
}

void
eis_device_frame(struct eis_device *device, uint64_t time) {
    
}

void
eis_device_pointer_motion(struct eis_device *device, double x, double y) {
    
}

void
eis_device_button_button(struct eis_device *device, uint32_t button, bool is_press) {
    
}

void
eis_device_scroll_delta(struct eis_device *device, double x, double y) {
    
}

void
eis_device_scroll_discrete(struct eis_device *device, int32_t x, int32_t y) {
    
}

void
eis_device_scroll_stop(struct eis_device *device, bool stop_x, bool stop_y) {
    
}

void
eis_device_keyboard_key(struct eis_device *device, uint32_t keycode, bool is_press) {
    
}

void
eis_device_keyboard_send_xkb_modifiers(struct eis_device *device, uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group) {
    
}

struct eis_region *
eis_device_new_region(struct eis_device *device) {
    return NULL;
}

struct eis_keymap *
eis_device_new_keymap(struct eis_device *device, enum eis_keymap_type type, int fd, size_t size) {
    return NULL;
}

void
eis_region_add(struct eis_region *region) {
    
}

struct eis_region *
eis_region_unref(struct eis_region *region) {
    return NULL;
}

void
eis_region_set_offset(struct eis_region *region, uint32_t x, uint32_t y) {
    
}

void
eis_region_set_size(struct eis_region *region, uint32_t w, uint32_t h) {
    
}

void
eis_region_set_physical_scale(struct eis_region *region, double scale) {
    
}

void
eis_keymap_add(struct eis_keymap *keymap) {
    
}

struct eis_keymap *
eis_keymap_unref(struct eis_keymap *keymap) {
    return NULL;
}

struct eis_device *
eis_seat_new_device(struct eis_seat *seat) {
    (void)seat;
    return NULL;
}
