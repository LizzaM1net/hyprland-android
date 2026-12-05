// libcanberra stub: на устройстве нет аудио-стека для системных событий. Контекст и proplist
// создаются (Hyprland ожидает не-NULL и в деструкторе вызывает *_destroy без проверок),
// воспроизведение молча «успешается».
#include <canberra.h>
#include <stdlib.h>

struct ca_context {
    int dummy;
};
struct ca_proplist {
    int dummy;
};

int ca_context_create(ca_context** c) {
    if (!c)
        return CA_ERROR_INVALID;
    *c = calloc(1, sizeof(**c));
    return *c ? CA_SUCCESS : CA_ERROR_OOM;
}

int ca_context_destroy(ca_context* c) {
    free(c);
    return CA_SUCCESS;
}

int ca_context_change_props(ca_context* c, ...) {
    return c ? CA_SUCCESS : CA_ERROR_STATE;
}

int ca_context_play_full(ca_context* c, uint32_t id, ca_proplist* p, ca_finish_callback_t cb, void* userdata) {
    (void)id;
    (void)p;
    (void)userdata;
    (void)cb; // без звука: обратный вызов не нужен
    return c ? CA_SUCCESS : CA_ERROR_STATE;
}

int ca_proplist_create(ca_proplist** p) {
    if (!p)
        return CA_ERROR_INVALID;
    *p = calloc(1, sizeof(**p));
    return *p ? CA_SUCCESS : CA_ERROR_OOM;
}

int ca_proplist_destroy(ca_proplist* p) {
    free(p);
    return CA_SUCCESS;
}

int ca_proplist_sets(ca_proplist* p, const char* key, const char* value) {
    (void)key;
    (void)value;
    return p ? CA_SUCCESS : CA_ERROR_INVALID;
}

int ca_proplist_set(ca_proplist* p, const char* key, const void* data, size_t nbytes) {
    (void)key;
    (void)data;
    (void)nbytes;
    return p ? CA_SUCCESS : CA_ERROR_INVALID;
}

const char* ca_strerror(int code) {
    (void)code;
    return "Sound is not available on this device (libcanberra stub)";
}
