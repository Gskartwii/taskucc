#ifndef TACC_MACHINE_H
#define TACC_MACHINE_H

#include "expr.h"
#include "soft_u64.h"
#include "target/target.h"
#include "type.h"

/* Representation of a pointer value for constant evaluation. */
struct tacc_ptr_val {
    /*
     * If true, the pointer points into a string literal. Otherwise, the pointer
     * points into a named object or at a function.
     */
    tacc_bool is_string_literal;
    /*
     * For a string literal, the bytes of the entire string excluding its
     * implicit NULL pointer. Otherwise, the name of the addressed object or
     * function. Borrowed.
     */
    struct tacc_string *str;
    /* Offset, in bytes, from the start of the pointed object. */
    struct tacc_u64 *offset;
};

/* Representation of a value for constant evaluation. */
struct tacc_val {
    /* The type of the value. Borrowed. */
    struct tacc_type *type;

    union {
        /*
         * For integer types, the integer value. Signed values are
         * sign-extended, unsigned values are zero-extended to 64 bits.
         */
        struct tacc_u64 *int_value;
        /* For pointer values, the value. */
        struct tacc_ptr_val *ptr_value;
        /*
         * For values that are arrays whose element type is a character type,
         * the bytes of the originating string literal, excluding the implicit
         * NULL terminator.
         */
        struct tacc_string *string_literal;
    } value;
};

/* Context in which constant evaluation takes place. */
struct tacc_eval_context {
    /* The target machine. Borrowed. */
    struct tacc_target *target;
    /* Primitive types. Borrowed. */
    struct tacc_type_list *basic_types;
    /*
     * Data about names and types which might be referred to, or even created,
     * by the evaluated object. NULL if the expression is being evaluated in a
     * preprocessor context.
     */
    struct tacc_namespaces *namespaces;

    /* Local objects: objects defined within this function. */
    struct tacc_global_object_map *local_objects;
};

struct tacc_val *tacc_val_new(void);
struct tacc_ptr_val *tacc_ptr_val_new(void);
void tacc_ptr_val_free(struct tacc_ptr_val *);
/* Create a deep copy of a value. */
struct tacc_val *tacc_val_clone(struct tacc_val *val);
void tacc_val_free(struct tacc_val *val);
/* Returns true if the value has integer type. */
tacc_bool tacc_val_is_integral(struct tacc_val *val);
/* Returns true if the value has scalar type. */
tacc_bool tacc_val_is_scalar(struct tacc_val *val);
/* Returns true if the value has arithmetic type. */
tacc_bool tacc_val_is_arithmetic(struct tacc_val *val);
/* Returns true if the value has signed integer type. */
tacc_bool tacc_val_is_signed(struct tacc_val *val);
/* Returns true if the value does not equal 0 per C semantics. */
tacc_bool tacc_val_is_truthy(struct tacc_val *val);
/* Returns true if the value is of integer type and less than zero. */
tacc_bool tacc_val_is_negative(struct tacc_val *val);
/* Returns true if the two values are equal. */
tacc_bool tacc_val_is_eq(struct tacc_val *a, struct tacc_val *b);
/*
 * Converts the value to the desired type in-place, asserting that it is
 * permitted by C.
 */
void tacc_val_convert(struct tacc_val *val, struct tacc_type *into);
/*
 * Performs the usual arithmetic conversions on the two values, converting them
 * in-place to a common type.
 */
void tacc_val_usual_arithmetic_conversions(struct tacc_val *a,
                                           struct tacc_val *b,
                                           struct tacc_type_list *basic_types);
/* Constructs an integer value of the desired type. */
struct tacc_val *tacc_val_from_int(int value, struct tacc_type *ty);
/* Constructs a zero integer value of the desired type. */
struct tacc_val *tacc_val_zero(struct tacc_type *ty);
/*
 * Attempts to constant-evaluate the expression, returning NULL if it is not
 * possible.
 */
struct tacc_val *tacc_expr_const_eval(struct tacc_expr *expr,
                                      struct tacc_eval_context *ctx,
                                      tacc_bool implicit_conversions);
/*
 * Check the result type from evaluating an expression with operands of the
 * given types. Operands that don't exist are set to NULL.
 *
 * This function does NOT recurse into the operands of the expression. It may,
 * however, evaluate and spawn the types named in the outermost level of the
 * expression.
 */
struct tacc_type *tacc_eval_result_type(struct tacc_expr *expr,
                                        struct tacc_type *op1_type,
                                        struct tacc_type *op2_type,
                                        struct tacc_type *op3_type,
                                        struct tacc_eval_context *ctx);

/*
 * Compute the result type from evaluating an expression.
 *
 * This function recurses into the operands. The whole expression AST is
 * evaluated for the types it contains, including types that are not strictly
 * necessary to deduce the result type. This is for diagnostic purposes.
 */
struct tacc_type *tacc_expr_eval_ty(struct tacc_expr *expr,
                                    struct tacc_eval_context *ctx);

/* Turn an AST type specifier/qualifier node to an actual type. */
struct tacc_type *tacc_eval_type(struct tacc_eval_context *ctx,
                                 struct tacc_decl_type *type);
/*
 * Adjust a plain type given a declarator, to get a derived type for that
 * declarator.
 */
struct tacc_type *tacc_eval_declarator(struct tacc_eval_context *ctx,
                                       struct tacc_type *base_type,
                                       struct tacc_declarator *declarator);

#endif
