#ifndef TACC_UTIL_H
#define TACC_UTIL_H

#include "gcc_compat.h"
#include <stddef.h>
#include <stdint.h>

/* Reason for assertion. */
enum tacc_assertion_class {
    /* An internal compiler error. */
    ASSERT_ICE,
    /* A diagnostic message, indicating an issue in the compiled program. */
    ASSERT_DIAG,
    /* A feature that has not yet been implemented. */
    ASSERT_TODO,
};

/* M2 unconditionally sign-extends 0xffffffff on x86_64, but might store x in a
 * zero-extended register. So a naive comparison doesn't work. */
#define IS_U32_MAX(x)                                                \
    ((((x) & 0x7FFFFFFF) == 0x7FFFFFFF) && ((((x) >> 31) & 1) == 1))

#ifdef __M2__
#define TACC_UNUSED(x) 0
#else
#define TACC_UNUSED(x) (void) x
#endif

#ifdef __M2__
#define TACC_ATTR_NORETURN
#else
#define TACC_ATTR_NORETURN __attribute__((noreturn))
#endif

typedef int tacc_bool;

/* Exit with an error message printed to stdout. */
void tacc_die(enum tacc_assertion_class class,
              char *err,
              ...) TACC_ATTR_NORETURN;
/* Allocate sz bytes, asserting that malloc returns a non-NULL value. */
void *tacc_malloc(size_t sz);
/* Free an allocation returned by tacc_malloc or realloc. */
void tacc_free(void *allocation);
/* Convert a hexadecimal character to its integer value, from 0 to 15. */
uint8_t tacc_hex_to_dec(char hex);
/*
 * Try to parse a string slice as an unsigned integer, returning 1 on success.
 * Overflow is not checked.
 */
tacc_bool tacc_str_try_parse_num(char *str, char *end, uint32_t *val_out);
/* Compute a pointer offset for use with M2-Planet. */
size_t tacc_sizeadj(size_t count, size_t size);
/* If the two strings have the same content, returns true. */
tacc_bool tacc_str_is_eq(const char *a, const char *b);
/* Aligns the number to a pointer of two, decreasing it toward zero. */
size_t tacc_align_down(size_t x, size_t alignment_p2);
/* Aligns the number to a pointer of two, increasing it farther from zero. */
size_t tacc_align_up(size_t x, size_t alignment_p2);

#endif
