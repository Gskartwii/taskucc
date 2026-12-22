#ifndef TACC_SOFT_LL_H
#define TACC_SOFT_LL_H

#include "util.h"
#include <stdint.h>

/* A 64-bit integer, emulated in software. */
struct tacc_u64 {
    /* The low half of the number. */
    uint32_t low;
    /* The high half of the number. */
    uint32_t high;
};

struct tacc_u64 *tacc_u64_new(void);
/* Allocate a copy of the number. */
struct tacc_u64 *tacc_u64_clone(struct tacc_u64 *orig);
/* Create a new 64-bit integer from an unsigned 32-bit integer. */
struct tacc_u64 *tacc_u64_new_from_u32(uint32_t val);
/* Reset the integer to zero. */
void tacc_u64_zero(struct tacc_u64 *dst);
/* Copy an integer to another integer's storage. */
void tacc_u64_copy(struct tacc_u64 *dst, struct tacc_u64 *src);
/* Calculate 0 - src. Return 1 if the result is negative. */
uint32_t tacc_u64_neg(struct tacc_u64 *dst, struct tacc_u64 *src);
/* Calculate left + right. Return 1 if there is an overflow. */
uint32_t tacc_u64_add(struct tacc_u64 *to,
                      struct tacc_u64 *left,
                      struct tacc_u64 *right);
/*
 * Calculate left + right, where right is an unsigned 32-bit integer. Return 1
 * if there is an overflow.
 */
uint32_t tacc_u64_add_u32(struct tacc_u64 *to,
                          struct tacc_u64 *left,
                          uint32_t right);
/*
 * Calculate left + right, where right is a signed 32-bit integer. Return 1
 * if there is an overflow.
 */
uint32_t tacc_u64_add_s32(struct tacc_u64 *to,
                          struct tacc_u64 *left,
                          int32_t right);
/* Calculate left - right. Return 1 if there is an underflow. */
uint32_t tacc_u64_sub(struct tacc_u64 *to,
                      struct tacc_u64 *left,
                      struct tacc_u64 *right);
/*
 * Calculate left - right, where right is an unsigned 32-bit integer. Return 1
 * if there is an underflow.
 */
uint32_t tacc_u64_sub_u32(struct tacc_u64 *to,
                          struct tacc_u64 *left,
                          uint32_t right);
/* Calculate left * right. */
void tacc_u64_mul(struct tacc_u64 *to,
                  struct tacc_u64 *left,
                  struct tacc_u64 *right);
/* Calculate left * right, where right is an unsigned 32-bit integer. */
void tacc_u64_mul_u32(struct tacc_u64 *to,
                      struct tacc_u64 *left,
                      uint32_t right);
/* Calculate left << n, where right is a signed 32-bit integer. */
void tacc_u64_lsh_n(struct tacc_u64 *to, struct tacc_u64 *left, int n);
/* Calculate left << right. */
void tacc_u64_lsh(struct tacc_u64 *to,
                  struct tacc_u64 *left,
                  struct tacc_u64 *right);
/*
 * Calculate left >> n, where n is is a signed 32-bit integer. The shift is
 * logical.
 */
void tacc_u64_rsh_n(struct tacc_u64 *to, struct tacc_u64 *left, int n);
/* Calculate left >> right. The shift is logical. */
void tacc_u64_rsh(struct tacc_u64 *to,
                  struct tacc_u64 *left,
                  struct tacc_u64 *right);
/*
 * Calculate left >> n, where n is is a signed 32-bit integer. The shift is
 * arithmetic.
 */
void tacc_u64_arsh_n(struct tacc_u64 *to, struct tacc_u64 *left, int n);
/* Calculate left >> right. The shift is arithmetic. */
void tacc_u64_arsh(struct tacc_u64 *to,
                   struct tacc_u64 *left,
                   struct tacc_u64 *right);
/* Calculate left & right. */
void tacc_u64_and(struct tacc_u64 *to,
                  struct tacc_u64 *left,
                  struct tacc_u64 *right);
/* Calculate left | right. */
void tacc_u64_or(struct tacc_u64 *to,
                 struct tacc_u64 *left,
                 struct tacc_u64 *right);
/* Calculate left ^ right. */
void tacc_u64_xor(struct tacc_u64 *to,
                  struct tacc_u64 *left,
                  struct tacc_u64 *right);
/* Calculate ~src. */
void tacc_u64_not(struct tacc_u64 *dst, struct tacc_u64 *src);
/* Calculate the quotient and remainder of two unsigned 64-bit numbers. */
void tacc_u64_udiv(struct tacc_u64 *quot,
                   struct tacc_u64 *rem,
                   struct tacc_u64 *dividend,
                   struct tacc_u64 *divisor);
/* Calculate the quotient and remainder of two signed 64-bit numbers. */
void tacc_u64_sdiv(struct tacc_u64 *quot,
                   struct tacc_u64 *rem,
                   struct tacc_u64 *dividend,
                   struct tacc_u64 *divisor);
/* Initialize a 64-bit number by zero-extending a 32-bit unsigned number. */
void tacc_u64_from_u32(struct tacc_u64 *dst, uint32_t from);
/* Initialize a 64-bit number by sign-extending a 32-bit signed number. */
void tacc_u64_from_i32(struct tacc_u64 *dst, int32_t from);
/* If val equals zero, return true. */
tacc_bool tacc_u64_is_zero(struct tacc_u64 *val);
/* If left == right, return true. */
tacc_bool tacc_u64_eq(struct tacc_u64 *left, struct tacc_u64 *right);
/* If left != right, return true. */
tacc_bool tacc_u64_ne(struct tacc_u64 *left, struct tacc_u64 *right);
/* If left < right as unsigned numbers, return true. */
tacc_bool tacc_u64_ult(struct tacc_u64 *left, struct tacc_u64 *right);
/* If left > right as unsigned numbers, return true. */
tacc_bool tacc_u64_ugt(struct tacc_u64 *left, struct tacc_u64 *right);
/* If left <= right as unsigned numbers, return true. */
tacc_bool tacc_u64_ule(struct tacc_u64 *left, struct tacc_u64 *right);
/* If left >= right as unsigned numbers, return true. */
tacc_bool tacc_u64_uge(struct tacc_u64 *left, struct tacc_u64 *right);
/* If left < right as signed numbers, return true. */
tacc_bool tacc_u64_slt(struct tacc_u64 *left, struct tacc_u64 *right);
/* If left < right as signed numbers, where right is 32-bit, return true. */
tacc_bool tacc_u64_slt_s32(struct tacc_u64 *left, int32_t right);
/* If left > right as signed numbers, return true. */
tacc_bool tacc_u64_sgt(struct tacc_u64 *left, struct tacc_u64 *right);
/* If left > right as signed numbers, where right is 32-bit, return true. */
tacc_bool tacc_u64_sgt_s32(struct tacc_u64 *left, int32_t right);
/* If left <= right as signed numbers, return true. */
tacc_bool tacc_u64_sle(struct tacc_u64 *left, struct tacc_u64 *right);
/* If left >= right as signed numbers, return true. */
tacc_bool tacc_u64_sge(struct tacc_u64 *left, struct tacc_u64 *right);
/*
 * If src, interpreted as a signed 64-bit number, is less than zero, return
 * true.
 */
tacc_bool tacc_u64_sign(struct tacc_u64 *src);
/*
 * Sign-extend a number to a full width of 64 bits, preserving the low to_width
 * bits.
 */
void tacc_u64_sext(struct tacc_u64 *dst, struct tacc_u64 *src, int to_width);
/*
 * Zero-extend a number to a full width of 64 bits, preserving the low to_width
 * bits.
 */
void tacc_u64_zext(struct tacc_u64 *dst, struct tacc_u64 *src, int to_width);

/* If the high half equals the sign extension of the low half, return true. */
tacc_bool tacc_u64_is_sexted_32(struct tacc_u64 *num);

#endif
