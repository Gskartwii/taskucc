#ifndef TACC_TARGET_DEFS_H
#define TACC_TARGET_DEFS_H

#include "soft_u64.h"

/* A description of an integer type's representation. */
struct tacc_int_type {
    /* The number of bits occupied by values of this integer type. */
    size_t bit_width;
    /* log2(the required alignment) for this type. */
    size_t alignment_p2;
    /* The minimum value permitted, sign-extended to 64 bits. */
    struct tacc_u64 *min;
    /* The maximum value permitted, zero-extended to 64 bits. */
    struct tacc_u64 *max;
    /*
     * If true, this is a signed integer type. If false, this is an unsigned
     * integer type.
     */
    tacc_bool is_signed;
};

/* A description of a floating-point type's representation. */
struct tacc_float_type {
    /* The number of bits occupied by values of this floating-point type. */
    size_t bit_width;
    /* log2(the required alignment) for this type. */
    size_t alignment_p2;
};

/* A description of the representation of all pointer types. */
struct tacc_ptr_type {
    /* The number of bits occupied by values of pointer types. */
    size_t bit_width;
    /* log2(the required alignment) for pointer types. */
    size_t alignment_p2;
};

/* Information about the data representation for a target machine. */
struct tacc_target {
    /* The representation of a char without specific signedness. */
    struct tacc_int_type *cchar;
    /* The representation of signed char. */
    struct tacc_int_type *schar;
    /* The representation of unsigned char. */
    struct tacc_int_type *uchar;
    /* The representation of signed short. */
    struct tacc_int_type *sshort;
    /* The representation of unsigned short. */
    struct tacc_int_type *ushort;
    /* The representation of signed int. */
    struct tacc_int_type *sint;
    /* The representation of unsigned int. */
    struct tacc_int_type *uint;
    /* The representation of signed long. */
    struct tacc_int_type *slong;
    /* The representation of unsigned long. */
    struct tacc_int_type *ulong;
    /* The representation of signed long long. */
    struct tacc_int_type *sllong;
    /* The representation of unsigned long long. */
    struct tacc_int_type *ullong;
    /* The representation of _Bool. */
    struct tacc_int_type *bool_ty;
    /* The representation of pointer types. */
    struct tacc_ptr_type *pointer_ty;
    /* The representation of float. */
    struct tacc_float_type *float_ty;
    /* The representation of double. */
    struct tacc_float_type *double_ty;
    /* The representation of long double. */
    struct tacc_float_type *ldouble_ty;
};

struct tacc_target *tacc_target_new(void);
void tacc_target_free(struct tacc_target *free);

#endif
