#ifndef TACC_SOFT_U128_H
#define TACC_SOFT_U128_H

#include "util.h"
#include <stdint.h>

/* An 128-bit integer, emulated in software. */
struct tacc_u128 {
    /* The high quarter of the bits. */
    uint32_t a;
    /* The mid-high quarter of the bits. */
    uint32_t b;
    /* The mid-low quarter of the bits. */
    uint32_t c;
    /* The low quarter of the bits. */
    uint32_t d;
};

/* Initialize an 128-bit integer from its bits. */
void tacc_u128_from_limbs(
    struct tacc_u128 *n, uint32_t a, uint32_t b, uint32_t c, uint32_t d);
/* If the number equals zero, return true. */
tacc_bool tacc_u128_is_zero(struct tacc_u128 *n);
/* Copy an 128-bit integer. */
void tacc_u128_copy(struct tacc_u128 *dst, struct tacc_u128 *src);
/* Count the leading zeroes in n; between 0 and 128 inclusive. */
int tacc_u128_clz(struct tacc_u128 *n);
/* Calculate src << n. */
void tacc_u128_lsh_n(struct tacc_u128 *dst, struct tacc_u128 *src, int n);
/* Calculate src >> n. The shift is logical. */
void tacc_u128_rsh_n(struct tacc_u128 *dst, struct tacc_u128 *src, int n);
/* Calculate a | b, where b is an unsigned 32-bit value. */
void tacc_u128_or_u32(struct tacc_u128 *dst, struct tacc_u128 *a, uint32_t b);
/* Calculate a + b. */
tacc_bool tacc_u128_add(struct tacc_u128 *dst,
                        struct tacc_u128 *a,
                        struct tacc_u128 *b);
/* Calculate a + b, where b is an unsigned 32-bit value. */
void tacc_u128_add_u32(struct tacc_u128 *dst, struct tacc_u128 *a, uint32_t b);
/* Calculate a - b. */
void tacc_u128_sub(struct tacc_u128 *dst,
                   struct tacc_u128 *a,
                   struct tacc_u128 *b);
/* Perform a widening multiplication of a * b, storing a 256-bit result. */
void tacc_u128_mul_widening(struct tacc_u128 *dst_high,
                            struct tacc_u128 *dst_low,
                            struct tacc_u128 *a,
                            struct tacc_u128 *b);
/* If left >= right as unsigned numbers, return true. */
tacc_bool tacc_u128_uge(struct tacc_u128 *left, struct tacc_u128 *right);

#endif
