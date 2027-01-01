#include "soft_u64.h"
#include "util.h"

struct tacc_u64 *tacc_u64_new(void) {
    struct tacc_u64 *u64;

    u64 = tacc_malloc(sizeof(struct tacc_u64));
    u64->high = 0;
    u64->low = 0;

    return u64;
}

struct tacc_u64 *tacc_u64_clone(struct tacc_u64 *orig) {
    struct tacc_u64 *u64;

    u64 = tacc_malloc(sizeof(struct tacc_u64));
    u64->high = orig->high;
    u64->low = orig->low;

    return u64;
}

struct tacc_u64 *tacc_u64_new_from_u32(uint32_t val) {
    struct tacc_u64 *u64;

    u64 = tacc_malloc(sizeof(struct tacc_u64));
    u64->high = 0;
    u64->low = val;

    return u64;
}

void tacc_u64_from_u32(struct tacc_u64 *dst, uint32_t from) {
    dst->high = 0;
    dst->low = from;
}

void tacc_u64_from_i32(struct tacc_u64 *dst, int32_t from) {
    dst->low = (uint32_t) from;
    if ((from >> 31) != 0) {
        dst->high = 0xFFFFFFFF;
    } else {
        dst->high = 0;
    }
}

void tacc_u64_zero(struct tacc_u64 *dst) {
    dst->high = 0;
    dst->low = 0;
}
void tacc_u64_copy(struct tacc_u64 *dst, struct tacc_u64 *src) {
    dst->high = src->high;
    dst->low = src->low;
}
uint32_t tacc_u64_neg(struct tacc_u64 *dst, struct tacc_u64 *src) {
    /* Hacker's Delight 2-2 (a) */
    dst->high = ~(src->high);
    dst->low = ~(src->low);
    if (IS_U32_MAX(dst->low)) {
        dst->high = dst->high + 1;
    }
    dst->low = dst->low + 1;
    return dst->high >> ((unsigned) 31);
}
uint32_t tacc_u64_add(struct tacc_u64 *to,
                      struct tacc_u64 *left,
                      struct tacc_u64 *right) {
    /* Hacker's Delight 2-16 */
    uint32_t carry;
    uint32_t l_lo;
    uint32_t r_lo;
    uint32_t l_hi;
    uint32_t r_hi;

    l_lo = left->low;
    r_lo = right->low;
    l_hi = left->high;
    r_hi = right->high;

    to->low = l_lo + r_lo;
    carry = to->low < l_lo;
    to->high = l_hi + r_hi + carry;
    if (l_hi + r_hi < l_hi) {
        return 1;
    }
    if ((IS_U32_MAX(l_hi + r_hi))) {
        return carry;
    }
    return 0;
}
uint32_t tacc_u64_add_u32(struct tacc_u64 *to,
                          struct tacc_u64 *left,
                          uint32_t right) {
    /* Hacker's Delight 2-16 */
    uint32_t carry;
    uint32_t l_lo;
    uint32_t r_lo;
    uint32_t l_hi;
    uint32_t r_hi;

    l_lo = left->low;
    r_lo = right;
    l_hi = left->high;
    r_hi = 0;

    to->low = l_lo + r_lo;
    carry = to->low < l_lo;
    to->high = l_hi + r_hi + carry;
    if (l_hi + r_hi < l_hi) {
        return 1;
    }
    if ((IS_U32_MAX(l_hi + r_hi))) {
        return carry;
    }
    return 0;
}

uint32_t tacc_u64_add_s32(struct tacc_u64 *to,
                          struct tacc_u64 *left,
                          int32_t right) {
    struct tacc_u64 aux;
    tacc_u64_from_i32(&aux, right);
    return tacc_u64_add(to, left, &aux);
}

uint32_t tacc_u64_sub(struct tacc_u64 *to,
                      struct tacc_u64 *left,
                      struct tacc_u64 *right) {
    /* Hacker's Delight 2-16 */
    uint32_t carry;
    uint32_t l_lo;
    uint32_t r_lo;
    uint32_t l_hi;
    uint32_t r_hi;

    l_lo = left->low;
    r_lo = right->low;
    l_hi = left->high;
    r_hi = right->high;

    to->low = l_lo - r_lo;
    carry = (uint32_t) (to->low > l_lo);
    to->high = l_hi - r_hi - carry;
    if (l_hi - r_hi < l_hi) {
        return 1;
    }
    if (l_hi == r_hi) {
        return carry;
    }
    return 0;
}
uint32_t tacc_u64_sub_u32(struct tacc_u64 *to,
                          struct tacc_u64 *left,
                          uint32_t right) {
    /* Hacker's Delight 2-16 */
    uint32_t carry;
    uint32_t l_lo;
    uint32_t r_lo;
    uint32_t l_hi;
    uint32_t r_hi;

    l_lo = left->low;
    r_lo = right;
    l_hi = left->high;
    r_hi = 0;

    to->low = l_lo - r_lo;
    carry = (uint32_t) (to->low > l_lo);
    to->high = l_hi - r_hi - carry;
    if (l_hi - r_hi < l_hi) {
        return 1;
    }
    if (l_hi == r_hi) {
        return carry;
    }
    return 0;
}
void tacc_u64_mul(struct tacc_u64 *to,
                  struct tacc_u64 *left,
                  struct tacc_u64 *right) {
    uint32_t low;

    low = left->low * right->low;
    to->high =
        (left->low >> ((unsigned) 16)) * (right->low >> ((unsigned) 16)) +
        left->high * right->low + left->low * right->high;
    to->low = low;
}

void tacc_u64_mul_u32(struct tacc_u64 *to,
                      struct tacc_u64 *left,
                      uint32_t right) {
    uint32_t low;

    low = left->low * right;
    to->high = (left->low >> ((unsigned) 16)) * (right >> ((unsigned) 16)) +
               left->high * right;
    to->low = low;
}

void tacc_u64_or(struct tacc_u64 *to,
                 struct tacc_u64 *left,
                 struct tacc_u64 *right) {
    to->low = left->low | right->low;
    to->high = left->high | right->high;
}

void tacc_u64_lsh_n(struct tacc_u64 *to, struct tacc_u64 *left, int n) {
    int count;
    uint32_t high;
    uint32_t low;

    count = n & 63;

    if (count == 0) {
        tacc_u64_copy(to, left);
        return;
    }

    high = left->high;
    low = left->low;
    if (count == 0) {
        to->high = left->high;
        to->low = left->low;
    } else if (count > 31) {
        to->low = 0;
        to->high = low << (count - 32);
    } else {
        to->low = low << count;
        to->high = (high << count) | (low >> ((unsigned) (32 - count)));
    }
}
void tacc_u64_lsh(struct tacc_u64 *to,
                  struct tacc_u64 *left,
                  struct tacc_u64 *right) {
    tacc_u64_lsh_n(to, left, (int) (right->low & 63));
}
void tacc_u64_rsh_n(struct tacc_u64 *to, struct tacc_u64 *left, int n) {
    int count;
    uint32_t high;
    uint32_t low;

    count = n & 63;

    if (count == 0) {
        tacc_u64_copy(to, left);
        return;
    }

    high = left->high;
    low = left->low;
    if (count > 31) {
        to->high = 0;
        /*
         * M2 hack: must cast right-hand side of rsh to unsigned for the
         * operation to be recognized as operating on unsigned shiftee
         */
        to->low = high >> ((unsigned) (count - 32));
    } else {
        to->high = high >> ((unsigned) count);
        to->low = (low >> ((unsigned) count)) | (high << (32 - count));
    }
}
void tacc_u64_rsh(struct tacc_u64 *to,
                  struct tacc_u64 *left,
                  struct tacc_u64 *right) {
    tacc_u64_rsh_n(to, left, (int) (right->low & 63));
}
void tacc_u64_arsh_n(struct tacc_u64 *to, struct tacc_u64 *left, int n) {
    int count;
    uint32_t high;
    uint32_t low;

    count = n & 63;

    if (count == 0) {
        tacc_u64_copy(to, left);
        return;
    }

    high = left->high;
    low = left->low;
    if (count > 31) {
        to->high = -(high >> (unsigned) 31);
        to->low = high >> ((unsigned) (count - 32));
    } else {
        to->high =
            (high >> ((unsigned) count)) | ((-(high >> 31)) << (32 - count));
        to->low = (low >> ((unsigned) count)) | (high << (32 - count));
    }
}
void tacc_u64_arsh(struct tacc_u64 *to,
                   struct tacc_u64 *left,
                   struct tacc_u64 *right) {
    tacc_u64_arsh_n(to, left, (int) (right->low & 63));
}

tacc_bool tacc_u64_eq(struct tacc_u64 *left, struct tacc_u64 *right) {
    return (left->high == right->high) && (left->low == right->low);
}
tacc_bool tacc_u64_ne(struct tacc_u64 *left, struct tacc_u64 *right) {
    return !tacc_u64_eq(left, right);
}
tacc_bool tacc_u64_ult(struct tacc_u64 *left, struct tacc_u64 *right) {
    return left->high < right->high ||
           (left->high == right->high && left->low < right->low);
}
tacc_bool tacc_u64_ugt(struct tacc_u64 *left, struct tacc_u64 *right) {
    return left->high > right->high ||
           (left->high == right->high && left->low > right->low);
}
tacc_bool tacc_u64_ule(struct tacc_u64 *left, struct tacc_u64 *right) {
    return left->high < right->high ||
           (left->high == right->high && left->low <= right->low);
}
tacc_bool tacc_u64_uge(struct tacc_u64 *left, struct tacc_u64 *right) {
    return left->high > right->high ||
           (left->high == right->high && left->low >= right->low);
}
tacc_bool tacc_u64_slt(struct tacc_u64 *left, struct tacc_u64 *right) {
    int32_t l_hi;
    int32_t r_hi;

    l_hi = (int32_t) (left->high);
    r_hi = (int32_t) (right->high);

    if (l_hi < r_hi) {
        return 1;
    }
    if (l_hi > r_hi) {
        return 0;
    }
    return left->low < right->low;
}

tacc_bool tacc_u64_slt_s32(struct tacc_u64 *left, int32_t right) {
    struct tacc_u64 aux;
    tacc_u64_from_i32(&aux, right);
    return tacc_u64_slt(left, &aux);
}

tacc_bool tacc_u64_sgt(struct tacc_u64 *left, struct tacc_u64 *right) {
    int32_t l_hi;
    int32_t r_hi;

    l_hi = (int32_t) (left->high);
    r_hi = (int32_t) (right->high);

    if (l_hi < r_hi) {
        return 0;
    }
    if (l_hi > r_hi) {
        return 1;
    }
    return left->low > right->low;
}

tacc_bool tacc_u64_sgt_s32(struct tacc_u64 *left, int32_t right) {
    struct tacc_u64 aux;
    tacc_u64_from_i32(&aux, right);
    return tacc_u64_sgt(left, &aux);
}

tacc_bool tacc_u64_sle(struct tacc_u64 *left, struct tacc_u64 *right) {
    int32_t l_hi;
    int32_t r_hi;

    l_hi = (int32_t) (left->high);
    r_hi = (int32_t) (right->high);

    if (l_hi < r_hi) {
        return 1;
    }
    if (l_hi > r_hi) {
        return 0;
    }
    return left->low <= right->low;
}
tacc_bool tacc_u64_sge(struct tacc_u64 *left, struct tacc_u64 *right) {
    int32_t l_hi;
    int32_t r_hi;

    l_hi = (int32_t) (left->high);
    r_hi = (int32_t) (right->high);

    if (l_hi < r_hi) {
        return 0;
    }
    if (l_hi > r_hi) {
        return 1;
    }
    return left->low >= right->low;
}

tacc_bool tacc_u64_sign(struct tacc_u64 *src) {
    return (src->high >> ((unsigned) 31)) != 0;
}

void tacc_u64_udiv(struct tacc_u64 *quot,
                   struct tacc_u64 *rem,
                   struct tacc_u64 *dividend,
                   struct tacc_u64 *divisor) {
    int i;
    int clz;
    uint32_t clz_src;
    struct tacc_u64 divisor_aux;
    struct tacc_u64 rem_aux;
    struct tacc_u64 quot_aux;

    clz = 0;
    clz_src = divisor->high;
    if (clz_src == 0) {
        clz = 32;
        clz_src = divisor->low;
    }
    for (i = 0; i < 32; i = i + 1) {
        if ((clz_src >> ((unsigned) 31)) == 1) {
            break;
        }
        clz_src = clz_src << 1;
        clz = clz + 1;
    }

    tacc_u64_copy(&rem_aux, dividend);
    tacc_u64_zero(&quot_aux);
    for (i = 0; i < clz; i = i + 1) {
        tacc_u64_lsh_n(&divisor_aux, divisor, clz - i);
        if (tacc_u64_uge(&rem_aux, &divisor_aux)) {
            /* remainder >= aux * 2**(63-i) */
            tacc_u64_sub(&rem_aux, &rem_aux, &divisor_aux);
            if (clz - i > 32) {
                quot_aux.high =
                    quot_aux.high | (((uint32_t) 1) << (clz - i - 32));
            } else {
                quot_aux.low = quot_aux.low | (((uint32_t) 1) << (clz - i));
            }
        }
    }
    tacc_u64_copy(rem, &rem_aux);
    tacc_u64_copy(quot, &quot_aux);
}

void tacc_u64_sdiv(struct tacc_u64 *quot,
                   struct tacc_u64 *rem,
                   struct tacc_u64 *dividend,
                   struct tacc_u64 *divisor) {
    tacc_bool result_negative;

    result_negative = tacc_u64_sign(dividend) != tacc_u64_sign(divisor);
    if (tacc_u64_sign(dividend)) {
        tacc_u64_neg(dividend, dividend);
    }
    if (tacc_u64_sign(divisor)) {
        tacc_u64_neg(divisor, divisor);
    }
    tacc_u64_udiv(quot, rem, dividend, divisor);
    if (result_negative) {
        tacc_u64_neg(quot, quot);
        tacc_u64_neg(rem, rem);
    }
}

tacc_bool tacc_u64_is_zero(struct tacc_u64 *val) {
    return (val->low == 0) && (val->high == 0);
}

void tacc_u64_sext(struct tacc_u64 *dst, struct tacc_u64 *src, int to_width) {
    tacc_u64_lsh_n(dst, src, 64 - to_width);
    tacc_u64_arsh_n(dst, dst, 64 - to_width);
}
void tacc_u64_zext(struct tacc_u64 *dst, struct tacc_u64 *src, int to_width) {
    tacc_u64_lsh_n(dst, src, 64 - to_width);
    tacc_u64_rsh_n(dst, dst, 64 - to_width);
}

tacc_bool tacc_u64_is_sexted_32(struct tacc_u64 *num) {
    if ((num->low >> 31) != 0) {
        return IS_U32_MAX(num->high);
    }
    return num->high == 0;
}
