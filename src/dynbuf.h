#ifndef TACC_DYNBUF_H
#define TACC_DYNBUF_H

#include <stddef.h>
#include <stdint.h>

/* A dynamically-resizable buffer in binary data. */
struct tacc_buf {
    /* Buffer containing the contents. */
    char *buf;
    /* Capacity currently allocated, in bytes. */
    size_t cap;
    /* Length currently occupied, in bytes. */
    size_t len;
};

struct tacc_buf *tacc_buf_new(void);
/* Write an 8-bit value to the end of the buffer, growing it as needed. */
void tacc_buf_w8(struct tacc_buf *buf, uint8_t value);
/* Write a 16-bit value to the end of the buffer, growing it as needed. */
void tacc_buf_w16(struct tacc_buf *buf, uint16_t value);
/* Write a 32-bit value to the end of the buffer, growing it as needed. */
void tacc_buf_w32(struct tacc_buf *buf, uint32_t value);
/* Write a 64-bit value to the end of the buffer, growing it as needed. */
void tacc_buf_w64(struct tacc_buf *buf,
                  uint32_t value_low,
                  uint32_t value_high);
/*
 * Copy the entire contents of another buffer to the end of this buffer, growing
 * it as needed.
 */
void tacc_buf_append(struct tacc_buf *buf, struct tacc_buf *src);
/*
 * Copy the entire contents of a null-terminated string to the end of this
 * buffer, growing it as needed.
 */
void tacc_buf_push_str(struct tacc_buf *buf, char *str);
/* The length currently occupied in the buffer. */
size_t tacc_buf_len(struct tacc_buf *buf);
void tacc_buf_free(struct tacc_buf *buf);

#endif
