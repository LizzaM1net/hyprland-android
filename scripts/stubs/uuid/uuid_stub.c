// libuuid stub: ровно то, что умеет libuuid, поверх arc4random (bionic).
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <uuid/uuid.h>

void uuid_clear(uuid_t uu) {
    memset(uu, 0, 16);
}

int uuid_compare(const uuid_t a, const uuid_t b) {
    return memcmp(a, b, 16);
}

void uuid_copy(uuid_t d, const uuid_t s) {
    memcpy(d, s, 16);
}

static void random_bytes(unsigned char* p, size_t n) {
    arc4random_buf(p, n);
}

void uuid_generate_random(uuid_t out) {
    random_bytes(out, 16);
    out[6] = (out[6] & 0x0f) | 0x40; /* version 4 */
    out[8] = (out[8] & 0x3f) | 0x80; /* variant RFC 4122 */
}

void uuid_generate(uuid_t out) {
    uuid_generate_random(out);
}

void uuid_generate_time(uuid_t out) {
    uuid_generate_random(out);
}

int uuid_is_null(const uuid_t uu) {
    static const unsigned char z[16] = {0};
    return memcmp(uu, z, 16) == 0;
}

int uuid_parse(const char* in, uuid_t uu) {
    unsigned char b[16];
    int          o = 0;
    if (!in || strlen(in) != 36 || in[8] != '-' || in[13] != '-' || in[18] != '-' || in[23] != '-')
        return -1;
    for (int i = 0; i < 36; i++) {
        if (in[i] == '-')
            continue;
        unsigned v;
        if (in[i] >= '0' && in[i] <= '9')
            v = in[i] - '0';
        else if (in[i] >= 'a' && in[i] <= 'f')
            v = in[i] - 'a' + 10;
        else if (in[i] >= 'A' && in[i] <= 'F')
            v = in[i] - 'A' + 10;
        else
            return -1;
        if ((o & 1) == 0)
            b[o >> 1] = v << 4;
        else
            b[o >> 1] |= v;
        o++;
    }
    memcpy(uu, b, 16);
    return 0;
}

static void unparse_x(const uuid_t uu, char* out, const char* fmt) {
    static const char lower[] = "0123456789abcdef";
    static const char upper[] = "0123456789ABCDEF";
    const char*   h           = (fmt[0] == 'U') ? upper : lower;
    int o = 0;
    for (int i = 0; i < 16; i++) {
        out[o++] = h[uu[i] >> 4];
        out[o++] = h[uu[i] & 0x0f];
        if (i == 3 || i == 5 || i == 7 || i == 9)
            out[o++] = '-';
    }
    out[o] = '\0';
}

void uuid_unparse(const uuid_t uu, char* out) {
    unparse_x(uu, out, "L");
}
void uuid_unparse_lower(const uuid_t uu, char* out) {
    unparse_x(uu, out, "L");
}
void uuid_unparse_upper(const uuid_t uu, char* out) {
    unparse_x(uu, out, "U");
}

int uuid_type(const uuid_t uu) {
    return (uu[6] >> 4) & 0x0f;
}

int uuid_variant(const uuid_t uu) {
    return (uu[8] & 0xe0) == 0x80 ? 1 : ((uu[8] & 0xc0) == 0x80 ? 2 : 0);
}

time_t uuid_time(const uuid_t uu, struct timeval* tv) {
    (void)uu;
    if (tv) {
        tv->tv_sec  = 0;
        tv->tv_usec = 0;
    }
    return 0;
}
