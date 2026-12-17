#ifndef TACC_ATTRIBUTE_H
#define TACC_ATTRIBUTE_H

#include "dynarray.h"

/* Type of attribute that can be applied to a declaration, function or type. */
enum tacc_attribute_kind {
    /* __attribute__((aligned(...))) */
    ATTR_ALIGNED,
    /* __attribute__((format(...))) */
    ATTR_FORMAT,
    /* __attribute__((noreturn)) */
    ATTR_NORETURN
};

/* Parameters to __attribute__((format(...))) */
struct tacc_attribute_format {
    /*
     * Name of format string archetype. This is the first parameter of the
     * attribute. Usually, it is `printf`.
     */
    struct tacc_string *archetype;

    /*
     * Constant integer expression indicating the 1-based index at which the
     * format string is located in the parameter list of the function qualified
     * by this attribute.
     */
    struct tacc_expr *format_str_place;

    /*
     * Constant integer expression indicating the 1-based index at which the
     * the format string parameter is located in the parameter list of the
     * function qualified by this attribute.
     */
    struct tacc_expr *args_at;
};

/* Attribute that can be applied to a declaration, function or type. */
struct tacc_attribute {
    /* The kind of attribute. */
    enum tacc_attribute_kind kind;

    union {
        /* For ATTR_FORMAT, its parameters. */
        struct tacc_attribute_format *format;

        /* For ATTR_ALIGNED, the constant integer expression evaluating to the
         * desired alignment. */
        struct tacc_expr *expr;
    } extra;
};

DECL_DYNARRAY_OVER(tacc_attribute_list,
                   tacc_attribute_list_entry,
                   struct tacc_attribute *,
                   tacc_attribute_list_new,
                   tacc_attribute_list_init,
                   tacc_attribute_list_get,
                   tacc_attribute_list_push,
                   tacc_attribute_list_pop,
                   tacc_attribute_list_len,
                   tacc_attribute_list_free)

struct tacc_attribute *tacc_attribute_new(void);
struct tacc_attribute_format *tacc_attribute_format_new(void);
void tacc_attribute_format_free(struct tacc_attribute_format *attr);
void tacc_attribute_free(struct tacc_attribute *attr);

#endif
