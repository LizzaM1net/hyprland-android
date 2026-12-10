// mini-libudev для Android: на устройстве нет ни udevd, ни его базы (/run/udev), но libinput (даже
// path-бэкенд и подбор quirks) работает через udev_device. Здесь всё читается напрямую из sysfs:
//   - uevent-файл устройства -> свойства (NAME, PRODUCT, UNIQ, MODALIAS, PROP, DEVNAME, MAJOR, MINOR…);
//   - для input-устройств ID_INPUT_* вычисляется по capabilities/* (аналог builtin input_id);
//   - родители — по каталогу sysfs (eventN -> inputN -> ...).
// Чего здесь нет (и не нужно одному libinput): udev_monitor, udev_enumerate, udev_hwdb, udev_rule.
#include "libudev.h"

#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#define MAX_PROPS 128
#define MAX_BITS 1024 /* KEY_MAX/C ABS_MAX < 1024 */

struct udev {
    int   refcount;
    void* userdata;
};

struct udev_device {
    struct udev* udev;
    int          refcount;
    char*        syspath;
    char*        sysname;
    dev_t        devnum;
    int          loaded;      /* базовые поля прочитаны */
    int          propsLoaded; /* свойства собраны */
    int          nprops;
    char*        keys[MAX_PROPS];
    char*        vals[MAX_PROPS];
};

static char* xstrdup(const char* s) {
    char* p = strdup(s ? s : "");
    return p;
}

static void strip(char* s) { /* убрать \n и пробелы по краям */
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = '\0';
}

/* чтение небольшого текстового файла из sysfs; возвращает malloc-строку без завершающего \n или NULL */
static char* read_small_file(const char* path) {
    int    fd = open(path, O_RDONLY | O_CLOEXEC);
    char   buf[8192];
    ssize_t n;
    if (fd < 0)
        return NULL;
    n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n < 0)
        return NULL;
    buf[n] = '\0';
    strip(buf);
    return xstrdup(buf);
}

static char* readlink_alloc(const char* path) {
    ssize_t n;
    char*   p;
    for (size_t cap = 256; cap <= 8192; cap *= 2) {
        p = malloc(cap);
        if (!p)
            return NULL;
        n = readlink(path, p, cap - 1);
        if (n < 0) {
            free(p);
            return NULL;
        }
        if ((size_t)n < cap - 1) {
            p[n] = '\0';
            return p;
        }
        free(p);
    }
    return NULL;
}

/* собрать syspath из readlink-цели вида ../../devices/... относительно /sys, нормализовав «..» */
static char* syspath_from_link(const char* link) {
    const char* parts[128];
    int         top   = 0;
    char*       tmp   = xstrdup(link);
    char*       save  = NULL;
    char*       tok;
    char        out[PATH_MAX];
    for (tok = strtok_r(tmp, "/", &save); tok; tok = strtok_r(NULL, "/", &save)) {
        if (!strcmp(tok, "."))
            continue;
        if (!strcmp(tok, "..")) {
            if (top > 0)
                top--;
            continue;
        }
        if (top < 128)
            parts[top++] = tok;
    }
    out[0] = '\0';
    strcat(out, "/sys");
    for (int i = 0; i < top; i++) {
        strncat(out, "/", sizeof(out) - strlen(out) - 1);
        strncat(out, parts[i], sizeof(out) - strlen(out) - 1);
    }
    /* parts[] указывают внутрь tmp — освобождать только после сборки out */
    free(tmp);
    char* real = realpath(out, NULL);
    return real ? real : xstrdup(out);
}

static void dev_add_prop(struct udev_device* d, const char* key, const char* val) {
    if (!key || !val || d->nprops >= MAX_PROPS)
        return;
    for (int i = 0; i < d->nprops; i++) {
        if (!strcmp(d->keys[i], key)) {
            free(d->vals[i]);
            d->vals[i] = xstrdup(val);
            return;
        }
    }
    d->keys[d->nprops] = xstrdup(key);
    d->vals[d->nprops] = xstrdup(val);
    d->nprops++;
}

static const char* dev_prop_local(const struct udev_device* d, const char* key) {
    for (int i = 0; i < d->nprops; i++)
        if (!strcmp(d->keys[i], key))
            return d->vals[i];
    return NULL;
}

static struct udev_device* dev_new(struct udev* udev, const char* syspath) {
    struct udev_device* d = calloc(1, sizeof(*d));
    if (!d)
        return NULL;
    d->udev         = udev;
    d->refcount     = 1;
    d->syspath      = xstrdup(syspath);
    const char* sl  = strrchr(syspath, '/');
    d->sysname      = xstrdup(sl ? sl + 1 : syspath);
    return d;
}

/* --- capabilities -> биты --------------------------------------------------------------- */
typedef struct {
    unsigned long w[16]; /* биты 0..1023 */
} bits_t;

static int test_bit(const bits_t* b, int bit) {
    return (bit / 64 < 16) ? !!((b->w[bit / 64] >> (bit % 64)) & 1UL) : 0;
}

/* sysfs печатает битмап словами по 64 бита, СТАРШЕЕ слово первым: "%016lx %016lx …" */
static void bits_from_str(bits_t* b, const char* s) {
    unsigned long words[16];
    int           n = 0;
    char*         tmp = xstrdup(s);
    char*         save = NULL;
    memset(b, 0, sizeof(*b));
    for (char* tok = strtok_r(tmp, " \t", &save); tok && n < 16; tok = strtok_r(NULL, " \t", &save))
        words[n++] = strtoul(tok, NULL, 16);
    free(tmp);
    for (int i = 0; i < n; i++)
        b->w[i] = words[n - 1 - i];
}

static int bits_empty(const bits_t* b) {
    for (int i = 0; i < 16; i++)
        if (b->w[i])
            return 0;
    return 1;
}

static int bits_any_in(const bits_t* b, int lo, int hi) {
    for (int i = lo; i <= hi; i++)
        if (test_bit(b, i))
            return 1;
    return 0;
}

/* коды linux/input-event-codes.h */
enum {
    EV_KEY = 0x01, EV_REL = 0x02, EV_ABS = 0x03, EV_SW = 0x05,
    KEY_ESC = 1, KEY_MICMUTE = 248, KEY_OK = 0x160, KEY_MAX_ = 0x2ff,
    BTN_MISC = 0x100, BTN_LEFT = 0x100, BTN_TASK = 0x107, BTN_MOUSE = 0x110, BTN_TOUCH = 0x110,
    BTN_TRIGGER = 0x120, BTN_JOYSTICK = 0x130, BTN_GAMEPAD = 0x130, BTN_TOOL_PEN = 0x140, BTN_TOOL_RUBBER = 0x141, BTN_TOOL_BRUSH = 0x142,
    BTN_TOOL_PENCIL = 0x143, BTN_TOOL_AIRBRUSH = 0x144, BTN_TOOL_FINGER = 0x145, BTN_TOOL_MOUSE = 0x146, BTN_TOOL_LENS = 0x147,
    BTN_TOOL_QUINTTAP = 0x148, BTN_STYLUS3 = 0x149, BTN_STYLUS = 0x14b,
    REL_X = 0x00, REL_Y = 0x01,
    ABS_X = 0x00, ABS_Y = 0x01, ABS_MT_POSITION_X = 0x35, ABS_MT_POSITION_Y = 0x36,
    INPUT_PROP_POINTER = 0x00, INPUT_PROP_DIRECT = 0x01, INPUT_PROP_BUTTONPAD = 0x02, INPUT_PROP_POINTING_STICK = 0x05, INPUT_PROP_ACCELEROMETER = 0x06,
    SW_LID = 0x00, SW_MAX_ = 0x0f,
};

/* Аналог udev builtin input_id (systemd src/udev/udev-builtin-input_id.c): классификация по capabilities. */
static void input_add_tags(struct udev_device* d, const char* devdir) {
    bits_t ev, key, rel, abs, props;
    char   path[PATH_MAX];
    char*  s;
    int    is_keyboard = 0, is_mouse = 0, is_touchpad = 0, is_touchscreen = 0, is_tablet = 0, is_joystick = 0, is_switch = 0, is_pointingstick = 0, is_trackball = 0, is_accel = 0;
    int    has_keys, has_abs;

    memset(&ev, 0, sizeof(ev)), memset(&key, 0, sizeof(key)), memset(&rel, 0, sizeof(rel)), memset(&abs, 0, sizeof(abs)), memset(&props, 0, sizeof(props));
#define LOAD(var, name)                                                                                                                                                 \
    snprintf(path, sizeof(path), "%s/capabilities/" name, devdir);                                                                                                     \
    if ((s = read_small_file(path))) {                                                                                                                                              \
        bits_from_str(&var, s);                                                                                                                                                      \
        free(s);                                                                                                                                                                     \
    }
    LOAD(ev, "ev")
    LOAD(key, "key")
    LOAD(rel, "rel")
    LOAD(abs, "abs")
#undef LOAD
    /* INPUT_PROP_* лежат не в capabilities/, а в <inputN>/properties */
    snprintf(path, sizeof(path), "%s/properties", devdir);
    if ((s = read_small_file(path))) {
        bits_from_str(&props, s);
        free(s);
    }

    int has_mt = test_bit(&abs, ABS_MT_POSITION_X) && test_bit(&abs, ABS_MT_POSITION_Y);
    int has_xy = test_bit(&abs, ABS_X) && test_bit(&abs, ABS_Y);

    has_keys = !bits_empty(&key);
    has_abs  = test_bit(&ev, EV_ABS) && !bits_empty(&abs);
    if (!has_keys && !has_abs && !test_bit(&ev, EV_SW))
        return;

    /* «настоящие» клавиши (не BTN_*): KEY_ESC..KEY_MICMUTE и расширенные от KEY_OK */
    is_keyboard = bits_any_in(&key, KEY_ESC, BTN_MISC - 1) || bits_any_in(&key, KEY_OK, KEY_MAX_);
    is_mouse    = test_bit(&key, BTN_MOUSE) || bits_any_in(&key, BTN_LEFT, BTN_TASK) ||
                  (test_bit(&ev, EV_REL) && test_bit(&rel, REL_X) && test_bit(&rel, REL_Y));
    is_switch   = test_bit(&ev, EV_SW) && bits_any_in(&key, SW_LID, SW_MAX_);
    is_accel    = test_bit(&props, INPUT_PROP_ACCELEROMETER);
    is_tablet   = test_bit(&key, BTN_TOOL_PEN) || test_bit(&key, BTN_TOOL_RUBBER) || test_bit(&key, BTN_TOOL_BRUSH) ||
                  test_bit(&key, BTN_TOOL_PENCIL) || test_bit(&key, BTN_TOOL_AIRBRUSH) || test_bit(&key, BTN_STYLUS) || test_bit(&key, BTN_STYLUS3);
    /* прямой ввод (пальцем по экрану) или BTN_TOUCH + координаты — тачскрин; тачпад — INPUT_PROP_POINTER / палец без DIRECT */
    is_touchscreen = has_abs && (has_mt || has_xy) && (test_bit(&props, INPUT_PROP_DIRECT) || (!test_bit(&props, INPUT_PROP_POINTER) && test_bit(&key, BTN_TOUCH)));
    is_touchpad    = has_abs && !is_touchscreen && !is_tablet && test_bit(&key, BTN_TOUCH) &&
                     (test_bit(&props, INPUT_PROP_POINTER) || test_bit(&key, BTN_TOOL_FINGER) || test_bit(&props, INPUT_PROP_BUTTONPAD));
    is_joystick    = has_abs && !is_touchscreen && !is_touchpad && !is_tablet &&
                     (bits_any_in(&key, BTN_TRIGGER, BTN_TRIGGER + 0x0f) || bits_any_in(&key, BTN_GAMEPAD, BTN_GAMEPAD + 0x0f));
    is_pointingstick = test_bit(&props, INPUT_PROP_POINTING_STICK);
    is_trackball     = 0; /* в udev назначается hwdb-правилами, у нас таких устройств нет */

    dev_add_prop(d, "ID_INPUT", "1");
    if (is_touchscreen || is_touchpad || is_tablet || is_joystick || is_accel)
        ;
    else if (is_keyboard)
        dev_add_prop(d, "ID_INPUT_KEYBOARD", "1");
    else if (has_keys)
        dev_add_prop(d, "ID_INPUT_KEY", "1");
    if (is_mouse)
        dev_add_prop(d, "ID_INPUT_MOUSE", "1");
    if (is_touchpad)
        dev_add_prop(d, "ID_INPUT_TOUCHPAD", "1");
    if (is_touchscreen)
        dev_add_prop(d, "ID_INPUT_TOUCHSCREEN", "1");
    if (is_tablet)
        dev_add_prop(d, "ID_INPUT_TABLET", "1");
    if (is_joystick)
        dev_add_prop(d, "ID_INPUT_JOYSTICK", "1");
    if (is_switch)
        dev_add_prop(d, "ID_INPUT_SWITCH", "1");
    if (is_pointingstick)
        dev_add_prop(d, "ID_INPUT_POINTINGSTICK", "1");
    if (is_trackball)
        dev_add_prop(d, "ID_INPUT_TRACKBALL", "1");
    if (is_accel)
        dev_add_prop(d, "ID_INPUT_ACCELEROMETER", "1");
}

/* uevent-файл устройства -> свойства */
static void dev_load_uevent(struct udev_device* d) {
    char  path[PATH_MAX];
    char  buf[16384];
    int   fd;
    char *line, *save;
    snprintf(path, sizeof(path), "%s/uevent", d->syspath);
    fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return;
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0)
        return;
    buf[n] = '\0';
    for (line = strtok_r(buf, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        char* eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq       = '\0';
        dev_add_prop(d, line, eq + 1);
    }
}

static void input_add_tags(struct udev_device* d, const char* devdir);
static struct udev_device* parent_of(const struct udev_device* d);
static void dev_load(struct udev_device* d) {
    char      path[PATH_MAX];
    char*     s;
    char*     link;
    if (d->loaded)
        return;
    d->loaded = 1;
    dev_load_uevent(d);
    const char* maj = dev_prop_local(d, "MAJOR"), *min = dev_prop_local(d, "MINOR");
    if (maj && min)
        d->devnum = makedev((unsigned)atoi(maj), (unsigned)atoi(min));
    /* subsystem: симлинк <syspath>/subsystem -> /sys/class/<subsystem> или /sys/bus/<subsystem> */
    snprintf(path, sizeof(path), "%s/subsystem", d->syspath);
    if ((link = readlink_alloc(path))) {
        const char* base = strrchr(link, '/');
        if (base)
            dev_add_prop(d, "SUBSYSTEM", base + 1);
        free(link);
    }
    /* driver: <syspath>/driver -> /sys/bus/.../drivers/<drv> */
    snprintf(path, sizeof(path), "%s/driver", d->syspath);
    if ((link = readlink_alloc(path))) {
        const char* base = strrchr(link, '/');
        if (base)
            dev_add_prop(d, "DRIVER", base + 1);
        free(link);
    }
    /* input: классификация по capabilities самого устройства (inputN), а для eventN — по родителю */
    snprintf(path, sizeof(path), "%s/capabilities/ev", d->syspath);
    s = read_small_file(path);
    if (s) {
        free(s);
        input_add_tags(d, d->syspath);
    } else {
        struct udev_device* parent = parent_of(d);
        if (parent) {
            snprintf(path, sizeof(path), "%s/capabilities/ev", parent->syspath);
            if ((s = read_small_file(path))) {
                free(s);
                input_add_tags(d, parent->syspath);
            }
            udev_device_unref(parent);
        }
    }
}

/* --- public ------------------------------------------------------------------------------ */
struct udev* udev_new(void) {
    struct udev* u = calloc(1, sizeof(*u));
    if (u)
        u->refcount = 1;
    return u;
}
struct udev* udev_ref(struct udev* u) {
    if (u)
        u->refcount++;
    return u;
}
struct udev* udev_unref(struct udev* u) {
    if (u && --u->refcount <= 0)
        free(u);
    return NULL;
}
void* udev_get_userdata(const struct udev* u) {
    return u ? u->userdata : NULL;
}
void udev_set_userdata(struct udev* u, void* ud) {
    if (u)
        u->userdata = ud;
}

struct udev_device* udev_device_new_from_syspath(struct udev* udev, const char* syspath) {
    char*               real;
    struct udev_device* d;
    if (!udev || !syspath || strncmp(syspath, "/sys", 4))
        return NULL;
    real = realpath(syspath, NULL);
    if (!real)
        return NULL;
    if (strncmp(real, "/sys/", 5) && strcmp(real, "/sys")) {
        free(real);
        return NULL;
    }
    d = dev_new(udev, real);
    free(real);
    return d;
}
struct udev_device* udev_device_new_from_devpath(struct udev* udev, const char* devpath) {
    char path[PATH_MAX];
    if (!devpath)
        return NULL;
    snprintf(path, sizeof(path), "/sys%s", devpath[0] == '/' ? devpath : devpath - 1);
    return udev_device_new_from_syspath(udev, path);
}
struct udev_device* udev_device_new_from_devnum(struct udev* udev, char type, dev_t devnum) {
    char path[PATH_MAX];
    char* link;
    char* syspath;
    struct udev_device* d;
    if (!udev || (type != 'c' && type != 'b'))
        return NULL;
    snprintf(path, sizeof(path), "/sys/dev/%s/%u:%u", type == 'c' ? "char" : "block", major(devnum), minor(devnum));
    link = readlink_alloc(path);
    if (!link)
        return NULL;
    syspath = syspath_from_link(link);
    free(link);
    if (!syspath)
        return NULL;
    d = udev_device_new_from_syspath(udev, syspath);
    free(syspath);
    if (d)
        d->devnum = devnum;
    return d;
}
struct udev_device* udev_device_new_from_subsystem_sysname(struct udev* udev, const char* subsystem, const char* sysname) {
    char path[PATH_MAX];
    if (!udev || !subsystem || !sysname)
        return NULL;
    if (strchr(sysname, '/'))
        return NULL;
    snprintf(path, sizeof(path), "/sys/class/%s/%s", subsystem, sysname);
    struct udev_device* d = udev_device_new_from_syspath(udev, path);
    if (d)
        return d;
    snprintf(path, sizeof(path), "/sys/bus/%s/devices/%s", subsystem, sysname);
    return udev_device_new_from_syspath(udev, path);
}
struct udev_device* udev_device_new_from_environment(struct udev* udev) {
    (void)udev;
    return NULL;
}
struct udev_device* udev_device_ref(struct udev_device* d) {
    if (d)
        d->refcount++;
    return d;
}
struct udev_device* udev_device_unref(struct udev_device* d) {
    if (d && --d->refcount <= 0) {
        for (int i = 0; i < d->nprops; i++) {
            free(d->keys[i]);
            free(d->vals[i]);
        }
        free(d->syspath);
        free(d->sysname);
        free(d);
    }
    return NULL;
}
struct udev* udev_device_get_udev(const struct udev_device* d) {
    return d ? d->udev : NULL;
}


const char* udev_device_get_devpath(struct udev_device* d) {
    return d && !strncmp(d->syspath, "/sys/", 5) ? d->syspath + 4 : NULL;
}
const char* udev_device_get_syspath(const struct udev_device* d) {
    return d ? d->syspath : NULL;
}
const char* udev_device_get_sysname(const struct udev_device* d) {
    return d ? d->sysname : NULL;
}
const char* udev_device_get_sysnum(const struct udev_device* d) {
    if (!d)
        return NULL;
    const char* p = d->sysname;
    while (*p && !(*p >= '0' && *p <= '9'))
        p++;
    return *p ? p : NULL;
}
dev_t udev_device_get_devnum(const struct udev_device* d) {
    return d ? d->devnum : 0;
}
const char* udev_device_get_devnode(struct udev_device* d) {
    const char* cached;
    const char* devname;
    char        path[PATH_MAX];
    char*       link;
    int         is_usb = 0;
    if (!d)
        return NULL;
    dev_load(d);
    if ((cached = dev_prop_local(d, "__DEVNODE")))
        return cached;
    devname = dev_prop_local(d, "DEVNAME");
    if (devname)
        snprintf(path, sizeof(path), "/dev/%s", devname);
    else if (d->devnum) {
        /* usb-устройства без DEVNAME: /dev/bus/usb/BBB/DDD; остальное (шины, блоки) не нужно */
        snprintf(path, sizeof(path), "%s/subsystem", d->syspath);
        if ((link = readlink_alloc(path))) {
            is_usb = strstr(link, "/usb") != NULL;
            free(link);
        }
        if (!is_usb)
            return NULL;
        snprintf(path, sizeof(path), "/dev/bus/usb/%03u/%03u", major(d->devnum), minor(d->devnum));
    } else
        return NULL;
    dev_add_prop((struct udev_device*)d, "__DEVNODE", path);
    return dev_prop_local(d, "__DEVNODE");
}
const char* udev_device_get_subsystem(struct udev_device* d) {
    if (!d)
        return NULL;
    dev_load(d);
    return dev_prop_local(d, "SUBSYSTEM");
}
const char* udev_device_get_devtype(struct udev_device* d) {
    if (!d)
        return NULL;
    dev_load(d);
    return dev_prop_local(d, "DEVTYPE");
}
const char* udev_device_get_driver(struct udev_device* d) {
    if (!d)
        return NULL;
    dev_load(d);
    return dev_prop_local(d, "DRIVER");
}
const char* udev_device_get_action(struct udev_device* d) {
    return d ? "add" : NULL;
}
uint64_t udev_device_get_seqnum(const struct udev_device* d) {
    return d ? 1 : 0;
}
uint64_t udev_device_get_usec_since_initialized(const struct udev_device* d) {
    return d ? 0 : 0;
}

const char* udev_device_get_sysattr_value(struct udev_device* d, const char* attr) {
    char  path[PATH_MAX];
    char* s;
    char  key[256];
    if (!d || !attr || strchr(attr, '/'))
        return NULL;
    snprintf(key, sizeof(key), "__ATTR_%s", attr);
    if ((s = (char*)dev_prop_local(d, key)))
        return s[0] ? s : NULL;
    for (struct udev_device* cur = d;;) {
        struct stat st;
        snprintf(path, sizeof(path), "%s/%s", cur->syspath, attr);
        if (!stat(path, &st) && S_ISREG(st.st_mode)) {
            if ((s = read_small_file(path))) {
                dev_add_prop(d, key, s);
                free(s);
                return dev_prop_local(d, key);
            }
            return NULL;
        }
        /* как в libudev: поднимаемся к родителям */
        char* parent = xstrdup(cur->syspath);
        char* sl     = strrchr(parent, '/');
        if (!sl || !strcmp(parent, "/sys")) {
            free(parent);
            return NULL;
        }
        *sl = '\0';
        if (cur != d)
            udev_device_unref(cur);
        cur = udev_device_new_from_syspath(d->udev, parent);
        free(parent);
        if (!cur)
            return NULL;
    }
}

const char* udev_device_get_property_value(const struct udev_device* d, const char* key) {
    if (!d || !key)
        return NULL;
    dev_load((struct udev_device*)d);
    if (!strncmp(key, "__", 2))
        return dev_prop_local(d, key);
    return dev_prop_local(d, key);
}
int udev_device_get_is_initialized(const struct udev_device* d) {
    return d ? 1 : 0;
}
int udev_device_has_tag(const struct udev_device* d, const char* tag) {
    (void)d;
    (void)tag;
    return 0;
}
struct udev_list_entry* udev_device_get_properties_list_entry(const struct udev_device* d) {
    (void)d;
    return NULL;
}

static struct udev_device* parent_of(const struct udev_device* d) {
    char* parent = xstrdup(d->syspath);
    char* sl     = strrchr(parent, '/');
    if (!sl || !strcmp(parent, "/sys")) {
        free(parent);
        return NULL;
    }
    *sl = '\0';
    struct udev_device* p = strcmp(parent, "/sys") ? udev_device_new_from_syspath(d->udev, parent) : NULL;
    free(parent);
    return p;
}

struct udev_device* udev_device_get_parent(const struct udev_device* d) {
    return d ? parent_of(d) : NULL;
}
struct udev_device* udev_device_get_parent_with_subsystem_devtype(const struct udev_device* d, const char* subsystem, const char* devtype) {
    struct udev_device* p;
    if (!d)
        return NULL;
    p = parent_of(d);
    while (p) {
        const char* sub = udev_device_get_subsystem(p);
        if (sub && !strcmp(sub, subsystem) && (!devtype || (udev_device_get_devtype(p) && !strcmp(udev_device_get_devtype(p), devtype))))
            return p;
        struct udev_device* next = parent_of(p);
        udev_device_unref(p);
        p = next;
    }
    return NULL;
}

struct udev_list_entry* udev_list_entry_get_next(struct udev_list_entry* e) {
    (void)e;
    return NULL;
}
struct udev_list_entry* udev_list_entry_get_by_name(struct udev_list_entry* e, const char* name) {
    (void)e;
    (void)name;
    return NULL;
}
const char* udev_list_entry_get_name(struct udev_list_entry* e) {
    (void)e;
    return NULL;
}
const char* udev_list_entry_get_value(struct udev_list_entry* e) {
    (void)e;
    return NULL;
}
