#ifndef TACC_SOFT_FLOAT_H
#define TACC_SOFT_FLOAT_H

#include "soft_u64.h"
#include "util.h"
#include <stdint.h>

/* 128-bit floating point in e15m112 precision. */
struct tacc_f128 {
    /* The high 32 bits of the mantissa. */
    uint32_t mant_a;
    /* The middle-high 32 bits of the mantissa. */
    uint32_t mant_b;
    /* The middle-low 32 bits of the mantissa. */
    uint32_t mant_c;
    /*
     * The low 16 bits of the mantissa, stored in the high 16 bits of this
     * integer.
     */
    uint32_t mant_d;
    /* The exponent, biased by 32768. */
    uint16_t exponent;
    /* If true, the number is negative. */
    tacc_bool sign;
};

/* Reset the number to positive zero. */
void tacc_f128_zero(struct tacc_f128 *f);
/* Copy the floating-point number. */
void tacc_f128_copy(struct tacc_f128 *dst, struct tacc_f128 *src);
/* Load the smallest positive normal number into f. */
void tacc_f128_epsilonl128(struct tacc_f128 *f);
/* If f is positive or negative zero, return true. */
tacc_bool tacc_f128_is_zero(struct tacc_f128 *f);
/* If f is NaN, return true. */
tacc_bool tacc_f128_is_nan(struct tacc_f128 *f);
/* If left is greater than or equal to right, return true. */
tacc_bool tacc_f128_ge(struct tacc_f128 *left, struct tacc_f128 *right);
/* Convert unsigned n into f128 format. */
void tacc_f128_from_u32(struct tacc_f128 *f, uint32_t n);
/* Convert signed n into f128 format. */
void tacc_f128_from_s32(struct tacc_f128 *f, int32_t n);
/* Compute a signed division. */
void tacc_f128_from_frac(struct tacc_f128 *f, int dividend, int divisor);
/* Multiply by 2^exp and round to e11m52-equivalent precision. */
void tacc_f128_scalbn(struct tacc_f128 *dst, struct tacc_f128 *src, int exp);
/* Multiply by 2^exp. */
void tacc_f128_scalbnl(struct tacc_f128 *dst, struct tacc_f128 *src, int exp);
/* Add two floating-point numbers, rounding to nearest, ties to even. */
void tacc_f128_addl(struct tacc_f128 *dst,
                    struct tacc_f128 *a,
                    struct tacc_f128 *b);
/* Subtract two floating-point numbers, rounding to nearest, ties to even. */
void tacc_f128_subl(struct tacc_f128 *dst,
                    struct tacc_f128 *a,
                    struct tacc_f128 *b);
/* Multiply two floating-point numbers, rounding to nearest, ties to even. */
void tacc_f128_mull(struct tacc_f128 *dst,
                    struct tacc_f128 *a,
                    struct tacc_f128 *b);
/* Divide two floating-point numbers, rounding to nearest, ties to even. */
void tacc_f128_divl(struct tacc_f128 *dst,
                    struct tacc_f128 *a,
                    struct tacc_f128 *b);
/*
 * Add a floating-point number and an unsigned integer, rounding to nearest,
 * ties to even.
 */
void tacc_f128_addl_u32(struct tacc_f128 *dst, struct tacc_f128 *a, uint32_t b);
/*
 * Subtract a floating-point number and an unsigned integer, rounding to
 * nearest, ties to even.
 */
void tacc_f128_subl_u32(struct tacc_f128 *dst, struct tacc_f128 *a, uint32_t b);
/*
 * Multiply a floating-point number and an unsigned integer, rounding to
 * nearest, ties to even.
 */
void tacc_f128_mull_u32(struct tacc_f128 *dst, struct tacc_f128 *a, uint32_t b);
/*
 * Divide a floating-point number by an unsigned integer, rounding to
 * nearest, ties to even.
 */
void tacc_f128_divl_u32(struct tacc_f128 *dst, struct tacc_f128 *a, uint32_t b);
/* Compute the absolute value of a floating-point number. */
void tacc_f128_absl(struct tacc_f128 *dst, struct tacc_f128 *src);
/*
 * Combine the magnitude of one floating-point number with the sign of another.
 */
void tacc_f128_copysignl(struct tacc_f128 *dst,
                         struct tacc_f128 *orig,
                         struct tacc_f128 *sign_src);
/* Compute fmodl(dividend, 2^modulus_p2), rounding to nearest, ties to even. */
void tacc_f128_fmodl_p2(struct tacc_f128 *dst,
                        struct tacc_f128 *dividend,
                        int modulus_p2);
/* Round a floating-point number to the nearest e11m52 number, ties to even. */
void tacc_f128_round_f64(struct tacc_f128 *dst, struct tacc_f128 *src);
/*
 * For debugging purposes, print the bits of a floating point number to stdout.
 */
void tacc_f128_dump(struct tacc_f128 *f, char *name);
/*
 * Round a floating-point number to the nearest e15m64 (x87 long double),
 * storing the result in two parts.
 */
void tacc_f128_serialize_round_f80(struct tacc_u64 *low_64,
                                   uint16_t *high_16,
                                   struct tacc_f128 *src);
/* Serialize a floating point number into IEEE-754 128-bit format. */
void tacc_f128_serialize_f128(struct tacc_u64 *low_64,
                              struct tacc_u64 *high_64,
                              struct tacc_f128 *src);

#endif
