#ifndef TACC_DECL_H
#define TACC_DECL_H

#include "dynarray.h"
#include "dynstring.h"
#include "expr.h"
#include "statement.h"
#include "string_list.h"

/* Kind of an external declaration. */
enum tacc_decl_kind {
    /* Function definition. */
    DECL_FUNCTION_DEF,
    /* Declaration. */
    DECL_DECLARATORS
};
/* Kind of a declarator. */
enum tacc_declarator_kind {
    /* Ordinary declarator, e.g. the `x` in `int x;`. */
    DECLARATOR_PLAIN,
    /*
     * Empty declarator. For instance, the declarator qualified by `*` in the
     * type name `int (*)(int)`.
     */
    DECLARATOR_ABSTRACT,
    /* Parenthesized declarator. */
    DECLARATOR_SUB,
    /* Array declarator, such as `x[3]`. */
    DECLARATOR_ARRAY,
    /* Function declarator, such as `x(void)`. */
    DECLARATOR_FUNC
};
/* C storage class. */
enum tacc_storage_class {
    /* Unspecified storage class, whose meaning varies by context. */
    STORAGE_UNSPECIFIED,
    /* Register storage class. */
    STORAGE_REGISTER,
    /* Automatic storage class. */
    STORAGE_AUTO,
    /* Extern storage class. */
    STORAGE_EXTERN,
    /* Static storage class. */
    STORAGE_STATIC,
    /* The pseudo-storage class `typedef`. */
    STORAGE_TYPEDEF
};

/* Further information about a declarator. */
union tacc_declarator_extra {
    /* For DECLARATOR_PLAIN, the identifier naming the declarator. */
    uint32_t name_ref;
    /* For DECLARATOR_SUB, the declarator within the parantheses. */
    struct tacc_declarator *sub_declarator;
    /* For DECLARATOR_ARRAY, further information about the declarator. */
    struct tacc_array_declarator *arr_decl;
    /* For DECLARATOR_FUNC, further information about the declarator. */
    struct tacc_function_declarator *func_decl;
};

enum {
    /* `unsigned` */
    TYPESPEC_UNSIGNED = 0x1,
    /* `signed` */
    TYPESPEC_SIGNED = 0x2,
    /* `_Bool` */
    TYPESPEC_BOOL = 0x4,
    /* `char` */
    TYPESPEC_CHAR = 0x8,
    /* `short` */
    TYPESPEC_SHORT = 0x10,
    /* `int` */
    TYPESPEC_INT = 0x20,
    /* One `long` specifier. */
    TYPESPEC_LONG = 0x40,
    /* Two `long` specifiers. */
    TYPESPEC_LONG_2 = 0x80,
    /* `float` */
    TYPESPEC_FLOAT = 0x100,
    /* `double` */
    TYPESPEC_DOUBLE = 0x200,
    /* `_Complex` */
    TYPESPEC_COMPLEX = 0x400,
    /* `_Imaginary` */
    TYPESPEC_IMAGINARY = 0x800,
    /* `void` */
    TYPESPEC_VOID = 0x1000,

    /* `enum ...` */
    TYPESPEC_ENUM = 0x2000,
    /* `struct ...` */
    TYPESPEC_STRUCT = 0x4000,
    /* `union ...` */
    TYPESPEC_UNION = 0x8000,
    /* A name of a typedef. */
    TYPESPEC_TYPEDEF = 0x10000,
    /* `__builtin_...` */
    TYPESPEC_BUILTIN = 0x20000,
    /* `__typeof__((...))` */
    TYPESPEC_TYPEOF = 0x40000,

    /* `inline` */
    TYPESPEC_INLINE = 0x80000,

    /* `volatile` */
    TYPEQUAL_VOLATILE = 0x100000,
    /* `restrict` */
    TYPEQUAL_RESTRICT = 0x200000,
    /* `const` */
    TYPEQUAL_CONST = 0x400000
};

/* Name of a builtin type. */
enum tacc_builtin_type_name {
    /* `__builtin_va_list` */
    BUILTINTY_VA_LIST,
};

/* An enumerator entry in the AST. */
struct tacc_enumerator {
    /* The name of the enumerator. */
    uint32_t name_ref;

    /* The constant expression assigned to the enumerator, or NULL. */
    struct tacc_expr *value;
};

/* A declarator within a `struct` or `union` definition. */
struct tacc_struct_declarator {
    /* The actual declarator. If this is a bitfield, this can be NULL. */
    struct tacc_declarator *underlying;

    /*
     * If this is not a bitfield, NULL. Otherwise, a constant expression
     * evaluating to the size of the bitfield.
     */
    struct tacc_expr *bitfield_size;
};

/* A declaration within a `struct` and `union` definition. */
struct tacc_struct_decl {
    /*
     * The base type of the declaration. That is, the type specifiers and
     * qualifiers.
     */
    struct tacc_decl_type *base_type;

    /*
     * The declarators: the part between the type specifiers and qualifiers, and
     * the following semicolon. The list may be empty.
     */
    struct tacc_struct_declarator_list *declarators;
};

/* Type specifiers and qualifiers. */
struct tacc_decl_type {
    /*
     * Bitset describing the type specifiers and qualifiers. See `TYPESPEC_*`
     * and `TYPEQUAL_*`.
     */
    uint32_t spec_qual_flags;

    /*
     * For TYPESPEC_TYPEDEF, TYPESPEC_STRUCT, TYPESPEC_UNION and TYPESPEC_ENUM,
     * the identifier. For anonymous structs and unions, this is 0.
     */
    uint32_t name_ref;

    /* Attributes, as given by `__attribute__`. */
    struct tacc_attribute_list *attributes;

    union {
        /*
         * For TYPESPEC_STRUCT and TYPESPEC_UNION, the fields. Can be NULL if
         * the type is not defined at this point in the AST.
         */
        struct tacc_struct_decl_list *struct_fields;
        /*
         * FOR TYPESPEC_ENUM, the enumerators. Can be NULL if the type is not
         * defined at this point in the AST.
         */
        struct tacc_enumerator_list *enumerators;

        /* For TYPESPEC_TYPEOF, the expression whose type is computed. */
        struct tacc_expr *expr;

        /* For TYPESPEC_BUILTIN, the specific builtin type. */
        enum tacc_builtin_type_name builtin_type;
    } extra;
};

/*
 * Function parameter list entry, in a parameter list with types. Not used for
 * old-style parameter lists.
 */
struct tacc_function_param {
    /* The type specifiers and qualifiers of the parameter. */
    struct tacc_decl_type *base_type;

    /* The function parameter declarator, including possible type modifiers. */
    struct tacc_declarator *decl;
};

/* Kind of function parameter list. */
enum tacc_function_param_list_kind {
    /* Empty parameter list, such as in `int x();`. */
    FUNCPARAM_EMPTY_LIST,
    /*
     * Parameter list for function taking no arguments, such as in
     * `int x(void);`.
     */
    FUNCPARAM_VOID,
    /* Parameter list for function taking a definite number of arguments. */
    FUNCPARAM_LIST,
    /* Parameter list for function taking a variable number of arguments. */
    FUNCPARAM_LIST_VARARG,
    /*
     * Parameter list for function whose parameters are only named, but without
     * the types given. This can only appear on function definitions.
     */
    FUNCPARAM_OLD_STYLE_LIST
};

/* Function declarator AST node. */
struct tacc_function_declarator {
    /* The inner declaration, such as `x` in `int x(void);`. */
    struct tacc_declarator *sub_declarator;

    /* Kind of parameter list on this function declarator. */
    enum tacc_function_param_list_kind param_list_kind;
    union {
        /*
         * For FUNCPARAM_LIST and FUNCPARAM_LIST_VARARG, the list of parameters
         * and their types.
         */
        struct tacc_function_param_list *modern_params;
        /* For FUNCPARAM_OLD_STYLE_LIST, the list of parameter names. */
        struct tacc_string_list *old_style_params;
    } param_list;
};

/* Kind of array dimension in an array declarator. */
enum tacc_array_dim_kind {
    ARRAYDIM_UNSPECIFIED,     /* Indeterminate size, as in `a[]`. */
    ARRAYDIM_UNSPECIFIED_VLA, /* Unspecified VLA size, as in `a[*]`. */
    ARRAYDIM_EXPR /* Specific size given by an expression, which is not
                     necessarily constant, as in `a[1]` or `a[n + y]`. */
};

/* Array declarator AST node. */
struct tacc_array_declarator {
    /* The inner declarator, such as `x` in `int x[];`. */
    struct tacc_declarator *sub_declarator;
    /* The kind of the array dimension. */
    enum tacc_array_dim_kind array_dim_kind;
    /* For ARRAYDIM_EXPR, the dimension expression. */
    struct tacc_expr *dim_expr;
};

/* Declarator AST node. */
struct tacc_declarator {
    /* Number of levels of pointers qualifying this declarator. */
    size_t indirection_level;
    /* The kind of this declarator. */
    enum tacc_declarator_kind kind;

    /* Attributes given to this declarator, by `__attribute__`. */
    struct tacc_attribute_list *attributes;

    /* Further data relating to this declarator. */
    union tacc_declarator_extra extra;
};

/* Function definition AST node. */
struct tacc_funcdef {
    /* The function declarator, containing the signature of this function. */
    struct tacc_declarator *func_declaration;

    /* The innermost declarator, giving the name of the function. Borrowed. */
    struct tacc_declarator *innermost_declarator;

    /*
     * Old-style parameter declarations. If the function definition is not
     * old-style, this is NULL.
     */
    struct tacc_decl_list *old_style_param_list;

    /* The statements in this function's body. */
    struct tacc_compound_member_list *statements;
};

/* Kind of designator in an initializer. */
enum tacc_init_designator_kind {
    /* Field designator, such as in `.x = 1`. */
    DESIGNATOR_NAMED,
    /* Expression designator, such as in `[2] = 1`. */
    DESIGNATOR_EXPR
};

/* A designator in an initializer. */
struct tacc_designator {
    /* The kind of the designator. */
    enum tacc_init_designator_kind designator_kind;
    union {
        /* For a field designator, the name of the field. */
        struct tacc_string *name;

        /*
         * For an expression designator, the constant expression giving the
         * index.
         */
        struct tacc_expr *expr;
    } designator;
};

/* A part of a braced initializer. */
struct tacc_sub_initializer {
    /*
     * The chain of designators for this part of the initialization, or NULL if
     * there are no designators.
     */
    struct tacc_designator_list *designator_chain;

    /*
     * The initializer assigned to the designated part of the object, which may
     * be another braced initializer.
     */
    struct tacc_initializer *value;
};

/* An initializer for one object. */
struct tacc_initializer {
    /*
     * If true, the initializer is one expression. If false, it is a braced
     * initializer.
     */
    tacc_bool plain_expr;

    union {
        /* The expression used as the initializer. */
        struct tacc_expr *expr;

        /* The parts of the braced initializer. */
        struct tacc_sub_initializer_list *list;
    } value;
};

/* A declarator that may also come with an initializer. */
struct tacc_init_declarator {
    /* The declarator. */
    struct tacc_declarator *declarator;

    /*
     * An assembly name for the object, given by __asm__((...)). If no asm name
     * is given, NULL.
     */
    struct tacc_string *asm_name;

    /* An initializer for the object, or NULL if no initializer is given. */
    struct tacc_initializer *initializer;
};

/* A declaration, containing 0 or more declarators, or a function definition. */
struct tacc_decl {
    /*
     * The base type of the declaration: type specifiers and qualifiers.
     */
    struct tacc_decl_type *base_type;
    /*
     * The kind of the declaration: whether it represents an object declaration,
     * or a function definition.
     */
    enum tacc_decl_kind kind;
    /* The storage class associated with this declaration. */
    enum tacc_storage_class storage_class;

    union {
        /* For DECL_FUNCTION_DEF, the function definition. */
        struct tacc_funcdef *func_def;
        /* For DECL_DECLARATORS, the declarators and their initializers. */
        struct tacc_init_declarator_list *declarators;
    } extra;
};

DECL_DYNARRAY_OVER(tacc_decl_list,
                   tacc_decl_list_entry,
                   struct tacc_decl *,
                   tacc_decl_list_new,
                   tacc_decl_list_init,
                   tacc_decl_list_get,
                   tacc_decl_list_push,
                   tacc_decl_list_pop,
                   tacc_decl_list_len,
                   tacc_decl_list_free)

DECL_DYNARRAY_OVER(tacc_declarator_list,
                   tacc_declarator_list_entry,
                   struct tacc_declarator *,
                   tacc_declarator_list_new,
                   tacc_declarator_list_init,
                   tacc_declarator_list_get,
                   tacc_declarator_list_push,
                   tacc_declarator_list_pop,
                   tacc_declarator_list_len,
                   tacc_declarator_list_free)

DECL_DYNARRAY_OVER(tacc_init_declarator_list,
                   tacc_init_declarator_list_entry,
                   struct tacc_init_declarator *,
                   tacc_init_declarator_list_new,
                   tacc_init_declarator_list_init,
                   tacc_init_declarator_list_get,
                   tacc_init_declarator_list_push,
                   tacc_init_declarator_list_pop,
                   tacc_init_declarator_list_len,
                   tacc_init_declarator_list_free)

DECL_DYNARRAY_OVER(tacc_designator_list,
                   tacc_designator_list_entry,
                   struct tacc_designator *,
                   tacc_designator_list_new,
                   tacc_designator_list_init,
                   tacc_designator_list_get,
                   tacc_designator_list_push,
                   tacc_designator_list_pop,
                   tacc_designator_list_len,
                   tacc_designator_list_free)

DECL_DYNARRAY_OVER(tacc_sub_initializer_list,
                   tacc_sub_initializer_list_entry,
                   struct tacc_sub_initializer *,
                   tacc_sub_initializer_list_new,
                   tacc_sub_initializer_list_init,
                   tacc_sub_initializer_list_get,
                   tacc_sub_initializer_list_push,
                   tacc_sub_initializer_list_pop,
                   tacc_sub_initializer_list_len,
                   tacc_sub_initializer_list_free)

DECL_DYNARRAY_OVER(tacc_function_param_list,
                   tacc_function_param_list_entry,
                   struct tacc_function_param *,
                   tacc_function_param_list_new,
                   tacc_function_param_list_init,
                   tacc_function_param_list_get,
                   tacc_function_param_list_push,
                   tacc_function_param_list_pop,
                   tacc_function_param_list_len,
                   tacc_function_param_list_free)

DECL_DYNARRAY_OVER(tacc_enumerator_list,
                   tacc_enumerator_list_entry,
                   struct tacc_enumerator *,
                   tacc_enumerator_list_new,
                   tacc_enumerator_list_init,
                   tacc_enumerator_list_get,
                   tacc_enumerator_list_push,
                   tacc_enumerator_list_pop,
                   tacc_enumerator_list_len,
                   tacc_enumerator_list_free)

DECL_DYNARRAY_OVER(tacc_struct_declarator_list,
                   tacc_struct_declarator_list_entry,
                   struct tacc_struct_declarator *,
                   tacc_struct_declarator_list_new,
                   tacc_struct_declarator_list_init,
                   tacc_struct_declarator_list_get,
                   tacc_struct_declarator_list_push,
                   tacc_struct_declarator_list_pop,
                   tacc_struct_declarator_list_len,
                   tacc_struct_declarator_list_free)

DECL_DYNARRAY_OVER(tacc_struct_decl_list,
                   tacc_struct_decl_list_entry,
                   struct tacc_struct_decl *,
                   tacc_struct_decl_list_new,
                   tacc_struct_decl_list_init,
                   tacc_struct_decl_list_get,
                   tacc_struct_decl_list_push,
                   tacc_struct_decl_list_pop,
                   tacc_struct_decl_list_len,
                   tacc_struct_decl_list_free)

/*
 * The numeric identifier for the name declared by the declarator. For an
 * abstract declarator without a name, 0.
 */
uint32_t tacc_declarator_name(struct tacc_declarator *decl);

/*
 * The innermost declarator that is a function declarator. If no such declarator
 * is contained, NULL.
 */
struct tacc_declarator *
tacc_declarator_base_function(struct tacc_declarator *full_decl);

void tacc_function_param_free(struct tacc_function_param *param);
void tacc_funcdef_free(struct tacc_funcdef *func_def);
void tacc_enumerator_free(struct tacc_enumerator *enumerator);
void tacc_array_declarator_free(struct tacc_array_declarator *declarator);
void tacc_function_declarator_free(struct tacc_function_declarator *declarator);
void tacc_struct_declarator_free(
    struct tacc_struct_declarator *struct_declarator);
void tacc_initializer_free(struct tacc_initializer *initializer);
void tacc_sub_initializer_free(struct tacc_sub_initializer *sub_initializer);
void tacc_init_declarator_free(struct tacc_init_declarator *init_declarator);
void tacc_declarator_free(struct tacc_declarator *declarator);
void tacc_designator_free(struct tacc_designator *designator);
void tacc_decl_type_free(struct tacc_decl_type *ty);
void tacc_struct_decl_free(struct tacc_struct_decl *decl);
void tacc_decl_free(struct tacc_decl *decl);

struct tacc_enumerator *tacc_enumerator_new(void);
struct tacc_declarator *tacc_declarator_new(void);
struct tacc_init_declarator *tacc_init_declarator_new(void);
struct tacc_initializer *tacc_initializer_new(void);
struct tacc_designator *tacc_designator_new(void);
struct tacc_sub_initializer *tacc_sub_initializer_new(void);
struct tacc_function_param *tacc_function_param_new(void);
struct tacc_array_declarator *tacc_array_declarator_new(void);
struct tacc_function_declarator *tacc_function_declarator_new(void);
struct tacc_struct_declarator *tacc_struct_declarator_new(void);
struct tacc_struct_decl *tacc_struct_decl_new(void);
struct tacc_funcdef *tacc_funcdef_new(void);
struct tacc_decl *tacc_decl_new(void);

#endif
