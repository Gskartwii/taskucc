#ifndef TACC_DYNSTRING_H
#define TACC_DYNSTRING_H

#include <stdarg.h>
#include <stddef.h>

/* Dynamically-growable string. */
struct tacc_string {
    /*
     * The string. It is guaranteed to have a NULL byte at the end, and may have
     * other NULL bytes within.
     */
    char *string;
    /* Capacity, in bytes, of the allocation, excluding the NULL terminator. */
    size_t cap;
    /* Length, in bytes, of the string, excluding the NULL terminator. */
    size_t len;
};
typedef struct tacc_string *tacc_string_p;

tacc_string_p tacc_dynstring_new(void);
void tacc_dynstring_init(tacc_string_p string);

/* Reset the string to an empty string. */
void tacc_dynstring_reset(tacc_string_p string);

/*
 * Copy a NULL-terminated string to the end of this string, growing the buffer
 * as needed.
 */
void tacc_dynstring_concat(tacc_string_p string, const char *continuation);
/*
 * Write a formatted string to the end of this string, growing the buffer as
 * needed.
 */
void tacc_dynstring_printf(tacc_string_p string, char *fmt, ...);
/*
 * Write a formatted string to the end of this string, growing the buffer as
 * needed.
 */
void tacc_dynstring_vprintf(tacc_string_p string, char *fmt, va_list va);
/*
 * Copy another string to the end of this string, growing the buffer as needed.
 */
void tacc_dynstring_join(tacc_string_p string, tacc_string_p continuation);
/* Add a character to the end of this string, growing the buffer as needed. */
void tacc_dynstring_push(tacc_string_p string, char to_push);
/* Borrow the string as a plain C string. */
char *tacc_dynstring_as_str(tacc_string_p string);
/* Make a deep copy of this string. */
tacc_string_p tacc_dynstring_clone(tacc_string_p string);
/* Get the length of this string. */
size_t tacc_dynstring_len(tacc_string_p string);
/* Get the character at the given index, asserting that the index is bounds. */
char tacc_dynstring_at(tacc_string_p string, size_t index);
void tacc_dynstring_free(tacc_string_p string);
/* Reset the string, returning the old contents as an owned plain string. */
char *tacc_dynstring_take_str(tacc_string_p string);

#endif
