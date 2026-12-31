#ifndef TACC_TYPE_H
#define TACC_TYPE_H

#include "dynarray.h"
#include "dynstring.h"
#include "target/target.h"
#include "util.h"

/* Kind of C type. */
enum tacc_type_kind {
    /* char */
    TYK_CHAR,
    /* unsigned char */
    TYK_UCHAR,
    /* signed char */
    TYK_SCHAR,
    /* unsigned short */
    TYK_USHORT,
    /* (signed) short */
    TYK_SSHORT,
    /* unsigned int */
    TYK_UINT,
    /* (signed) int */
    TYK_SINT,
    /* unsigned long */
    TYK_ULONG,
    /* (signed) long */
    TYK_SLONG,
    /* unsigned long long */
    TYK_ULONGLONG,
    /* (signed) long long */
    TYK_SLONGLONG,
    /* float */
    TYK_FLOAT,
    /* double */
    TYK_DOUBLE,
    /* long double */
    TYK_LONGDOUBLE,

    /* _Bool */
    TYK_BOOL,
    /* void */
    TYK_VOID,

    /* A pointer to another type. */
    TYK_PTR,
    /* A structure type. */
    TYK_STRUCT,
    /* A union type. */
    TYK_UNION,
    /* An enumeration type. */
    TYK_ENUM,
    /* An array type. */
    TYK_ARRAY,
    /* An incomplete array type such as `int[]`. */
    TYK_INCOMPLETE_ARRAY,
    /* An VLA type such as `int[a + b]`. */
    TYK_VLA,
    /* A decaying VLA type, such as `int[*]`. */
    TYK_DECAYING_VLA,
    /* A function type. */
    TYK_FN,

    /*
     * A virtual type that represents an lvalue, potentially including bitfield
     * information.
     */
    TYK_LVALUE
};

/* Integer rank, per C conversion rules. */
enum tacc_int_rank {
    /* _Bool */
    IRANK_BOOL,
    /* signed/unsigned/char */
    IRANK_CHAR,
    /* signed/unsigned short */
    IRANK_SHORT,
    /* signed/unsigned int */
    IRANK_INT,
    /* signed/unsigned long */
    IRANK_LONG,
    /* signed/unsigned long long */
    IRANK_LLONG
};

/* Further details of a function type. */
struct tacc_function_type {
    /* If true, this function takes has a variadic parameter list. */
    tacc_bool is_vararg;

    /* Types of the parameters. Each element is borrowed. */
    struct tacc_type_list *param_types;

    /* Return type of the function. Borrowed. */
    struct tacc_type *return_type;
};

/* Further details of an array type. */
struct tacc_array_type {
    /* The element type. Borrowed. */
    struct tacc_type *element_type;

    /* The dimension of array, or NULL if no constant dimension is specified. */
    struct tacc_u64 *dimension;
};

/* Further details of an enumeration type. */
struct tacc_enumeration_type {
    /*
     * The underlying integer type compatible with the enumeration type.
     * Borrowed.
     *
     * For strictly conforming C99, in practice this should be either TYK_SINT
     * or TYK_UINT, for GCC compatibility. As a GNU extension, GCC also permits
     * larger-sized standard integer types, with a warning on -Wpedantic.
     *
     * Expressions of enumerators can have a different type than the
     * enumeration's representation type. This gives the type used for storing
     * and passing values declared with the type of the enumeration (the
     * representation type).
     */
    struct tacc_type *underlying_type;

    /* TODO: should we define enumerators here? */
};

/* Type information for a field of a structure or union. */
struct tacc_field {
    /*
     * Offset, in bytes, from the start of the object to the start of this
     * field. For anonymous fields, this is the offset as calculated from the
     * innermost anonymous struct/union.
     */
    size_t offset;
    /* If true, the field is stored as a bit-field. */
    tacc_bool is_bitfield;

    /* Annoying hack, for non-interned field names. */
    tacc_bool owned_name;

    /*
     * Offset, in bits, from the start of the field's storage unit, to the start
     * of this field. 0 means the least-significant bit.
     */
    size_t bit_offset;
    /* The width of the bit-field value, in bits. */
    size_t bit_width;

    /* The type of the field. Borrowed. */
    struct tacc_type *type;

    /* The name of the field. If owned_name is false, this is borrowed. */
    struct tacc_string *name;
};

DECL_DYNARRAY_OVER(tacc_field_list,
                   tacc_field_list_entry,
                   struct tacc_field *,
                   tacc_field_list_new,
                   tacc_field_list_init,
                   tacc_field_list_get,
                   tacc_field_list_push,
                   tacc_field_list_pop,
                   tacc_field_list_len,
                   tacc_field_list_free)

/* Structure type. */
struct tacc_struct_union_type {
    /* log2(the required alignment of the type). */
    size_t alignment_p2;
    /* The size of the type, in bytes. */
    size_t size;

    /* Information about the fields of the type. */
    struct tacc_field_list *fields;
};

/* Virtual lvalue type. */
struct tacc_lvalue_type {
    /* The underlying concrete type. */
    struct tacc_type *underlying;

    /*
     * If the lvalue refers to a bitfield, the width of that bitfield;
     * otherwise, zero.
     */
    int bitfield_size;

    /*
     * If the lvalue refers to a bitfield, the offset of that bitfield, in bits
     * with 0 representing the least-significant bit of the storage unit.
     * Otherwise, 0.
     */
    int bitfield_offset;

    /* The representation on the target machine. */
    struct tacc_ptr_type *repr;
};

/* Description of a C type. */
struct tacc_type {
    /* The kind of type. */
    enum tacc_type_kind kind;

    union {
        /* For TYK_FN, further information about the function type. */
        struct tacc_function_type *function;

        /*
         * For TYK_ARRAY, TYK_DECAYING_VLA, TYK_VLA and TYK_INCOMPLETE_ARRAY,
         * further information about the array type.
         */
        struct tacc_array_type *array;

        /* For TYK_ENUM, further information about the enumeration type. */
        struct tacc_enumeration_type *enumeration;

        /* For TYK_STRUCT and TYK_UNION, further information about the type. */
        struct tacc_struct_union_type *structure;

        /* For TYK_UNION, further information about the union type. */

        struct {
            /* For TYK_PTR, the type pointed at. */
            struct tacc_type *pointee;
            /*
             * For TYK_PTR, the representation of the pointer on the target
             * machine.
             */
            struct tacc_ptr_type *repr;
        } pointer;

        /*
         * For the integer types, the representation of the integer on the
         * target machine.
         */
        struct tacc_int_type *int_repr;

        /*
         * For the floating-point types, the representation of the
         * floating-point number on the target machine.
         */
        struct tacc_float_type *float_repr;

        /* For TYK_VLA, an expression giving the size of the VLA. */
        struct tacc_expr *vla_size_expr;

        /* For TYK_LVALUE, further information about the lvalue. */
        struct tacc_lvalue_type *lvalue;
    } extra;

    /* For TYK_STRUCT, TYK_UNION, TYK_ENUM, the tag identifier. */
    uint32_t name_ref;

    /*
     * The pointer type pointing at this type, or NULL if that type has not been
     * constructed yet.
     */
    struct tacc_type *derived_ptr;

    /*
     * The canonical lvalue type wrapping this type, or NULL if that type has
     * not been constructed yet.
     */
    struct tacc_type *derived_lvalue;

    /*
     * Various derived types: array types for which this is the element type,
     * function types where this is the return type, and lvalue types wrapping
     * this type within a bitfield.
     */
    struct tacc_type_list *derived_types;
};

/* Kind of conversion required in the usual arithmetic conversion rules. */
enum tacc_conversion_kind {
    /* No conversion needed. */
    CONV_NONE,
    /* The left operand must be converted. */
    CONV_LEFT,
    /* The right operand must be converted. */
    CONV_RIGHT,
    /* Both operands must be converted. */
    CONV_BOTH,
};

DECL_DYNARRAY_OVER(tacc_type_list,
                   tacc_type_list_entry,
                   struct tacc_type *,
                   tacc_type_list_new,
                   tacc_type_list_init,
                   tacc_type_list_get,
                   tacc_type_list_push,
                   tacc_type_list_pop,
                   tacc_type_list_len,
                   tacc_type_list_free)

struct tacc_type *tacc_type_new(void);
struct tacc_array_type *tacc_array_type_new(void);
struct tacc_function_type *tacc_function_type_new(void);
struct tacc_enumeration_type *tacc_enumeration_type_new(void);
struct tacc_struct_union_type *tacc_struct_union_type_new(void);
struct tacc_field *tacc_field_new(void);

/*
 * Find a named field in a field list. Returns NULL if the field cannot be
 * found.
 */
struct tacc_field *tacc_field_list_find(struct tacc_field_list *list,
                                        char *name);
/*
 * Find a named field in a field list and return its offset from the start of
 * the object. This is equivalent to tacc_field_list_find(list, name)->offset,
 * except if we need to dig through anonymous fields.
 *
 * If the field cannot be found, returns -1.
 */
int tacc_field_list_find_offset(struct tacc_field_list *list, char *name);

/* Get information about a primitive type. */
struct tacc_type *tacc_get_basic_type(struct tacc_type_list *basic_types,
                                      enum tacc_type_kind kind);
/*
 * Construct a pointer type pointing at the given type, or reuse an already
 * constructed pointer. indirection_level gives the count of nested pointer
 * levels.
 */
struct tacc_type *tacc_type_to_pointer(struct tacc_ptr_type *repr,
                                       struct tacc_type *base_type,
                                       size_t indirection_level);

/*
 * Construct an lvalue virtual type pointing at the given type, or reuse an
 * already constructed lvalue type.
 */
struct tacc_type *tacc_type_to_lvalue(struct tacc_ptr_type *repr,
                                      struct tacc_type *base_type);

/*
 * Construct an lvalue virtual type pointing at the given type, with a given
 * bitfield size and bitfield offset.
 */
struct tacc_type *tacc_type_to_lvalue_bitfield(struct tacc_ptr_type *repr,
                                               struct tacc_type *base_type,
                                               int bitfield_size,
                                               int bitfield_offset);
/*
 * Construct a new array type with base_type as the element type, given a
 * constant array dimension.
 */
struct tacc_type *tacc_type_to_array(struct tacc_type *base_type,
                                     uint32_t length);
/*
 * Get a type suitable for use as a function parameter, converting array and
 * function types pointer types accordingly.
 */
struct tacc_type *tacc_type_normalize_function_param(struct tacc_ptr_type *repr,
                                                     struct tacc_type *ty);
/* If the type is a signed integer type, return true. */
tacc_bool tacc_type_is_signed(struct tacc_type *type);
/* If the type is a character type, return true. */
tacc_bool tacc_type_is_character(struct tacc_type *type);
/* If the type is an integer type, return true. */
tacc_bool tacc_type_kind_is_integral(enum tacc_type_kind type_kind);
/* If the type is a floating-point type, return true. */
tacc_bool tacc_type_kind_is_floating(enum tacc_type_kind kind);
/* If the type is an arithmetic type, return true. */
tacc_bool tacc_type_kind_is_arithmetic(enum tacc_type_kind kind);
/* If the type is a scalar type, return true. */
tacc_bool tacc_type_kind_is_scalar(enum tacc_type_kind type_kind);
/* If the type is an array type, return true. */
tacc_bool tacc_type_kind_is_array(enum tacc_type_kind type_kind);
/* If the two types are compatible, return true. */
tacc_bool tacc_type_is_compatible(struct tacc_type *a, struct tacc_type *b);
/* If the type is scalar, return true. */
tacc_bool tacc_type_is_scalar(struct tacc_type *type);
/*
 * If the first integer type's domain is a subset of the second integer type's,
 * return true.
 */
tacc_bool tacc_type_is_subset(struct tacc_type *subset,
                              struct tacc_type *superset);
/*
 * If the two integer types have the same representation on the target machine,
 * return true.
 */
tacc_bool tacc_int_type_has_compatible_repr(struct tacc_type *a,
                                            struct tacc_type *b);
/* If the type is a floating-point type, return true. */
tacc_bool tacc_type_is_floating(struct tacc_type *type);
/* If the type is an arithmetic type, return true. */
tacc_bool tacc_type_is_arithmetic(struct tacc_type *type);
/* If the type is an integer type, return true. */
tacc_bool tacc_type_is_integral(struct tacc_type *type);
/* If the type is an array type, return true. */
tacc_bool tacc_type_is_array(struct tacc_type *type);
/*
 * If the type is an pointer type pointing to the specified target type, return
 * true.
 */
tacc_bool tacc_type_is_ptr_to(struct tacc_type *ty, enum tacc_type_kind kind);
/* Get the width of a type in bits, if applicable. */
size_t tacc_type_bit_width(struct tacc_type *type);
/* Get log2(the alignment of the type). */
size_t tacc_type_alignment_p2(struct tacc_type *type);
/* Get the size of the type in bytes. */
size_t tacc_type_size(struct tacc_type *type);
/*
 * Evaluate how to perform the usual arithmetic conversions given the types of
 * two operands. Returns the kind of the common type.
 */
enum tacc_type_kind
tacc_type_usual_arithmetic_conversions(enum tacc_conversion_kind *kind_out,
                                       struct tacc_type *left,
                                       struct tacc_type *right,
                                       struct tacc_type_list *basic_types);
/* If the type has lower rank than int, return true. */
tacc_bool tacc_type_kind_needs_promotions(enum tacc_type_kind kind);
/* Get the rank of the type. */
enum tacc_int_rank tacc_type_rank(enum tacc_type_kind kind);
/* Get the equivalent unsigned integer type. */
enum tacc_type_kind tacc_type_to_unsigned(enum tacc_type_kind kind);
/* Create a list of the primitive types. */
void tacc_gen_basic_types(struct tacc_target *target,
                          struct tacc_type_list *into);
void tacc_type_free(struct tacc_type *type);
void tacc_array_type_free(struct tacc_array_type *type);
void tacc_function_type_free(struct tacc_function_type *type);
void tacc_enumeration_type_free(struct tacc_enumeration_type *type);
void tacc_struct_union_type_free(struct tacc_struct_union_type *type);
void tacc_field_free(struct tacc_field *field);

#endif
