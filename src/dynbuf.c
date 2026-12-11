#include "dynbuf.h"
#include "util.h"
#include <stdlib.h>
#include <string.h>

static void tacc_dynbuf_init(struct tacc_buf *buf) {
    buf->buf = tacc_malloc(1);
    buf->cap = 1;
    buf->len = 0;
}

struct tacc_buf *tacc_buf_new(void) {
    struct tacc_buf *buf;

    buf = tacc_malloc(sizeof(struct tacc_buf));
    tacc_dynbuf_init(buf);

    return buf;
}

static void tacc_dynbuf_grow_to(struct tacc_buf *buf, size_t target_cap) {
    char *end;
    if (buf->cap >= target_cap) {
        return;
    }
    tacc_assert(ASSERT_ICE,
                target_cap >= buf->len,
                "cannot shrink tacc_buf below its used length");
    tacc_assert(ASSERT_ICE, target_cap != 0, "cannot grow to zero");

    buf->buf = realloc(buf->buf, target_cap + 1);
    tacc_assert(ASSERT_ICE, buf->buf != NULL, "failed to realloc buf");
    buf->cap = target_cap;
    end = buf->buf + buf->cap;
    *end = 0;
}

static void tacc_dynbuf_ensure_further_cap(struct tacc_buf *buf,
                                           size_t required_cap) {
    size_t required_full_cap;
    size_t required_cap_p2;

    tacc_assert(
        ASSERT_ICE, 0x7FFFFFFF - required_cap > buf->len, "overlong buffer");
    required_full_cap = required_cap + buf->len + 1;

    if (buf->cap >= required_full_cap) {
        return;
    }
    /*
     * round up to power of 2
     * https://graphics.stanford.edu/%7Eseander/bithacks.html#RoundUpPowerOf2
     */
    required_cap_p2 = required_full_cap;
    required_cap_p2 = required_cap_p2 | (required_cap_p2 >> ((unsigned) 1));
    required_cap_p2 = required_cap_p2 | (required_cap_p2 >> ((unsigned) 2));
    required_cap_p2 = required_cap_p2 | (required_cap_p2 >> ((unsigned) 4));
    required_cap_p2 = required_cap_p2 | (required_cap_p2 >> ((unsigned) 8));
    required_cap_p2 = required_cap_p2 | (required_cap_p2 >> ((unsigned) 16));
    required_cap_p2 = required_cap_p2 + 1;
    tacc_assert(ASSERT_ICE,
                (required_cap_p2 & (required_cap_p2 - 1)) == 0,
                "didn't compute a power of two as cap");
    tacc_assert(ASSERT_ICE,
                required_cap_p2 >= required_full_cap,
                "cap_p2 doesn't cover expected cap");

    tacc_dynbuf_grow_to(buf, required_cap_p2);
}

void tacc_buf_w8(struct tacc_buf *buf, uint8_t value) {
    char *old_end;

    tacc_dynbuf_ensure_further_cap(buf, 1);

    old_end = buf->buf + buf->len;
    buf->len = buf->len + 1;
    *old_end = (char) value;
}

void tacc_buf_w16(struct tacc_buf *buf, uint16_t value) {
    tacc_buf_w8(buf, (uint8_t) (value & 0xFF));
    tacc_buf_w8(buf, (uint8_t) ((value >> 8) & 0xFF));
}

void tacc_buf_w32(struct tacc_buf *buf, uint32_t value) {
    tacc_buf_w16(buf, (uint16_t) (value & 0xFFFF));
    tacc_buf_w16(buf, (uint16_t) ((value >> 16) & 0xFFFF));
}

void tacc_buf_w64(struct tacc_buf *buf,
                  uint32_t value_low,
                  uint32_t value_high) {
    tacc_buf_w32(buf, value_low);
    tacc_buf_w32(buf, value_high);
}

void tacc_buf_append(struct tacc_buf *buf, struct tacc_buf *src) {
    size_t len;
    char *old_end;

    len = src->len;
    tacc_dynbuf_ensure_further_cap(buf, len);

    old_end = buf->buf + buf->len;
    buf->len = buf->len + len;
    memcpy(old_end, src->buf, len);
}

void tacc_buf_push_str(struct tacc_buf *buf, char *str) {
    size_t len;
    char *old_end;

    len = strlen(str) + 1;
    tacc_dynbuf_ensure_further_cap(buf, len);

    old_end = buf->buf + buf->len;
    buf->len = buf->len + len;
    memcpy(old_end, str, len);
}

size_t tacc_buf_len(struct tacc_buf *buf) { return buf->len; }

void tacc_buf_free(struct tacc_buf *buf) {
    tacc_free(buf->buf);
    tacc_free(buf);
}
