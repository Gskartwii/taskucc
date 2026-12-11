#ifndef TACC_DYNBUF_H
#define TACC_DYNBUF_H

#include <stddef.h>
#include <stdint.h>

struct tacc_buf {
    char *buf;
    size_t cap;
    size_t len;
};

struct tacc_buf *tacc_buf_new(void);
void tacc_buf_w8(struct tacc_buf *buf, uint8_t value);
void tacc_buf_w16(struct tacc_buf *buf, uint16_t value);
void tacc_buf_w32(struct tacc_buf *buf, uint32_t value);
void tacc_buf_w64(struct tacc_buf *buf,
                  uint32_t value_low,
                  uint32_t value_high);
void tacc_buf_append(struct tacc_buf *buf, struct tacc_buf *src);
void tacc_buf_push_str(struct tacc_buf *buf, char *str);
size_t tacc_buf_len(struct tacc_buf *buf);
void tacc_buf_free(struct tacc_buf *buf);

#endif
