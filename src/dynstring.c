#include "dynstring.h"
#include "util.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void tacc_dynstring_init(tacc_string_p string) {
    string->string = tacc_malloc(1);
    *string->string = 0;
    string->cap = 0;
    string->len = 0;
}

tacc_string_p tacc_dynstring_new(void) {
    struct tacc_string *string;

    string = tacc_malloc(sizeof(struct tacc_string));
    tacc_dynstring_init(string);

    return string;
}

void tacc_dynstring_reset(tacc_string_p string) {
    if (string->string != NULL) {
        tacc_free(string->string);
    }
    tacc_dynstring_init(string);
}

static void tacc_dynstring_grow_to(tacc_string_p string, size_t target_cap) {
    char *end;
    if (string->cap >= target_cap) {
        return;
    }
    tacc_assert(ASSERT_ICE,
                target_cap >= string->len,
                "cannot shrink tacc_string below its used length");
    tacc_assert(ASSERT_ICE, target_cap != 0, "cannot grow to zero");

    string->string = realloc(string->string, target_cap + 1);
    tacc_assert(ASSERT_ICE, string->string != NULL, "failed to realloc string");
    string->cap = target_cap;
    end = string->string + string->cap;
    *end = 0;
}

static void tacc_dynstring_ensure_further_cap(tacc_string_p string,
                                              size_t required_cap) {
    size_t required_full_cap;
    size_t required_cap_p2;

    tacc_assert(
        ASSERT_ICE, 0x7FFFFFFF - required_cap > string->len, "overlong string");
    required_full_cap = required_cap + string->len + 1;

    if (string->cap >= required_full_cap) {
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

    tacc_dynstring_grow_to(string, required_cap_p2);
}

void tacc_dynstring_concat(tacc_string_p string, const char *continuation) {
    char *old_end;

    tacc_dynstring_ensure_further_cap(string, strlen(continuation));

    old_end = string->string + string->len;
    strcpy(old_end, continuation);
    string->len = string->len + strlen(continuation);
}

void tacc_dynstring_join(tacc_string_p string, tacc_string_p continuation) {
    char *old_end;

    tacc_dynstring_ensure_further_cap(string, continuation->len);

    old_end = string->string + string->len;
    memcpy(old_end, continuation->string, continuation->len + 1);
    string->len = string->len + continuation->len;
}

void tacc_dynstring_push(tacc_string_p string, char to_push) {
    char *old_end;

    tacc_dynstring_ensure_further_cap(string, 1);

    old_end = string->string + string->len;
    string->len = string->len + 1;
    *old_end = to_push;
    old_end = old_end + 1;
    *old_end = 0;
}

char *tacc_dynstring_as_str(tacc_string_p string) { return string->string; }

tacc_string_p tacc_dynstring_clone(tacc_string_p string) {
    tacc_string_p new_string;

    new_string = tacc_malloc(sizeof(struct tacc_string));
    new_string->cap = string->cap;
    new_string->len = string->len;
    new_string->string = tacc_malloc(string->cap + 1);
    memcpy(new_string->string, string->string, string->len + 1);

    return new_string;
}

size_t tacc_dynstring_len(tacc_string_p string) { return string->len; }

char tacc_dynstring_at(tacc_string_p string, size_t index) {
    char *at;

    tacc_assert(
        ASSERT_ICE, index < string->len, "index %u out of bounds", index);
    at = string->string + index;

    return *at;
}

void tacc_dynstring_free(tacc_string_p string) {
    if (string->string != NULL) {
        tacc_free(string->string);
    }
    tacc_free(string);
}

char *tacc_dynstring_take_str(tacc_string_p string) {
    char *str;

    str = string->string;
    tacc_dynstring_init(string);

    return str;
}

void tacc_dynstring_vprintf(tacc_string_p string, char *fmt, va_list arg) {
    va_list va;
    size_t remaining;
    int consumed;
    char *end;

    if (*fmt == 0) {
        return;
    }
    /*
     * Heuristic. Also, on M2libc, vsnprintf violates the standard and reports
     * only how many characters were written, not how many need to be written.
     * So if zero bytes are available in remining capacity, the code would
     * attempt to allocate space for 0 further characters.
     */
    tacc_dynstring_ensure_further_cap(string, strlen(fmt));
    remaining = string->cap - string->len;
    while (1) {
#ifdef __M2__
        /* HACK: M2 va_copy is completely broken. Hope this works. */
        consumed = vsnprintf(string->string + string->len, remaining, fmt, arg);
#else
        va_copy(va, arg);
        consumed = vsnprintf(string->string + string->len, remaining, fmt, va);
#endif

        tacc_assert(ASSERT_ICE, consumed >= 0, "invalid printf");
        if (((size_t) consumed + 1) >= remaining) {
            /* Always allocate at least one more character. */
            tacc_dynstring_ensure_further_cap(string,
                                              ((size_t) consumed) * 2 + 1);
            remaining = string->cap - string->len;
        } else {
#ifndef __M2__
            va_end(va);
#endif
            break;
        }
#ifndef __M2__
        va_end(va);
#endif
    }

    string->len = string->len + (size_t) consumed;
    end = string->string + string->len;
    *end = 0;
}

void tacc_dynstring_printf(tacc_string_p string, char *fmt, ...) {
    va_list va;
    va_start(va, fmt);
    tacc_dynstring_vprintf(string, fmt, va);
    va_end(va);
}
