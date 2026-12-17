#ifndef TACC_EXPR_H
#define TACC_EXPR_H

#include "dynarray.h"
#include "dynstring.h"
#include "util.h"

/* Kind of an expression AST node. */
enum tacc_expr_kind {
    /* Uninitialized expression. */
    EX_UNINIT,

    /* Integer constant (123). */
    EX_INT_LIT,
    /* Floating-point constant (123.0). */
    EX_FLOAT_LIT,
    /* Character constant ('a'). */
    EX_CHAR_LIT,
    /* String constant ("abc"). */
    EX_STRING_LIT,
    /* Identifier (e.g. EX_IDENT). */
    EX_IDENT,

    /* Addition (a+b). */
    EX_ADD,
    /* Subtraction (a-b). */
    EX_SUB,
    /* Multiplication (a*b). */
    EX_MUL,
    /* Division (a/b). */
    EX_DIV,
    /* Remainder (a%b). */
    EX_REM,
    /* Unary plus (+a). */
    EX_POS,
    /* Unary minus (-a). */
    EX_NEG,

    /* Bitwise and (a&b). */
    EX_BAND,
    /* Bitwise or (a|b). */
    EX_BOR,
    /* Bitwise xor (a^b). */
    EX_BXOR,
    /* Bitwise not (~a). */
    EX_BNOT,
    /* Shift left (a << b). */
    EX_SHL,
    /* Shift right (a >> b). */
    EX_SHR,

    /* Boolean and (a&&b). */
    EX_AND,
    /* Boolean or (a||b). */
    EX_OR,
    /* Boolean not (!a). */
    EX_NOT,

    /* Equals (a==b). */
    EX_EQ,
    /* Does not equal (a!=b). */
    EX_NE,
    /* Less than or equal (a<=b). */
    EX_LE,
    /* Less than (a<b). */
    EX_LT,
    /* Greater than or equal (a>=b). */
    EX_GE,
    /* Greater than (a>b). */
    EX_GT,

    /* Assignment (a = b). */
    EX_ASSI,
    /* Compound addition and assignment (a += b). */
    EX_ADD_ASSI,
    /* Compound subtraction and assignment (a -= b). */
    EX_SUB_ASSI,
    /* Compound multiplication and assignment (a *= b). */
    EX_MUL_ASSI,
    /* Compound division and assignment (a /= b). */
    EX_DIV_ASSI,
    /* Compound remainder and assignment (a %= b). */
    EX_REM_ASSI,
    /* Compound bitwise and and assignment (a &= b). */
    EX_BAND_ASSI,
    /* Compound bitwise or and assignment (a |= b). */
    EX_BOR_ASSI,
    /* Compound bitwise xor and assignment (a ^= b). */
    EX_BXOR_ASSI,
    /* Compound shift left and assignment (a <<= b). */
    EX_LSH_ASSI,
    /* Compound shift right and assignment (a >>= b). */
    EX_RSH_ASSI,

    /* Pre-increment (++a). */
    EX_INCR_PRE,
    /* Pre-decrement (--a). */
    EX_DECR_PRE,
    /* Post-increment (a++). */
    EX_INCR_POST,
    /* Post-decrement (a--). */
    EX_DECR_POST,

    /* Array subscription (a[b]). */
    EX_SUBSCRIPT,
    /* Pointer dereference (*a). */
    EX_DEREF,
    /* Address of (&a). */
    EX_ADDROF,
    /* Structure member (a.b). */
    EX_MEMBER,
    /* Structure pointer member (a->b). */
    EX_PTR_MEMBER,

    /* Call (a(b, c, d)). */
    EX_CALL,
    /* Comma (a, b, c). */
    EX_COMMA,
    /* Cast ((int) a). */
    EX_CAST,
    /* Size of expression (sizeof x[0]). */
    EX_SIZEOF,
    /* Size of type (sizeof(int)). */
    EX_SIZEOF_TY,
    /* Conditional expression (a ? b : c). */
    EX_SELECT,
    /* Compound literal ((int){a}). */
    EX_COMPOUND_LIT,

    /* Name of the function (__func__). */
    EX_NAME_OF_FUNC,
    /* va_start (__builtin_va_start(va, p)). */
    EX_BUILTIN_VA_START,
    /* va_arg (__builtin_va_arg(va, int)). */
    EX_BUILTIN_VA_ARG,
    /* va_end (__builtin_va_end(va)). */
    EX_BUILTIN_VA_END,
    /* va_copy (__builtin_va_end(va, vb)). */
    EX_BUILTIN_VA_COPY
};

struct tacc_expr;

DECL_DYNARRAY_OVER(tacc_expr_list,
                   tacc_expr_list_entry,
                   struct tacc_expr *,
                   tacc_expr_list_new,
                   tacc_expr_list_init,
                   tacc_expr_list_get,
                   tacc_expr_list_push,
                   tacc_expr_list_pop,
                   tacc_expr_list_len,
                   tacc_expr_list_free)

/* Complete name of a type. */
struct tacc_type_name {
    /* The specifiers and qualifiers of the base type. */
    struct tacc_decl_type *base_type;

    /* The abstract declarator, potentially containing type modifiers. */
    struct tacc_declarator *type_extension;
};

/* Integer constant AST node. */
struct tacc_int_literal {
    /* The number. If signed, sign-extended. If unsigned, zero-extended. */
    struct tacc_u64 *number;
    /*
     * The radix of how the integer was spelled in the source code; either 8, 10
     * or 16.
     */
    size_t base;
    /* Whether the constant had an U suffix. */
    tacc_bool suffix_u;
    /* Whether the constant had a single L suffix. */
    tacc_bool suffix_l;
    /* Whether the constant had an LL suffix. */
    tacc_bool suffix_ll;
};

/* Character constant AST node. */
struct tacc_char_literal {
    /* The number to which the character maps in the execution character set. */
    struct tacc_u64 *number;
    /* If true, the character is a wide character. */
    tacc_bool is_wide;
};

/* Floating-point constant AST node. */
struct tacc_float_literal {
    /* The number, always represented in e15m112 format. */
    struct tacc_f128 *number;
    /* Whether the constant had an F suffix. */
    tacc_bool suffix_f;
    /* Whether the constant had an L suffix. */
    tacc_bool suffix_l;
};

/* Expression AST node. */
struct tacc_expr {
    /* The kind of expression. */
    enum tacc_expr_kind kind;

    /*
     * The first expression operand, or NULL. For EX_CALL, the called function.
     */
    struct tacc_expr *op1;
    /*
     * The second expression operand, or NULL. Present on binary operations such
     * as EX_ADD.
     */
    struct tacc_expr *op2;
    /* The third expression operand, or NULL. Present for EX_SELECT. */
    struct tacc_expr *op3;

    union {
        /* For EX_CALL, the list of argument expressions. */
        struct tacc_expr_list *op_list;
        /* For EX_SIZEOF_TY and EX_BUILTIN_VA_ARG, the named type. */
        struct tacc_type_name *type;
        /* For EX_MEMBER and EX_PTR_MEMBER, the name of the field. */
        struct tacc_string *field_name;

        /*
         * For EX_STRING_LIT, the byte content of the string literal after
         * escape sequences have been evaluated. Its length does not include the
         * NULL terminator.
         */
        struct tacc_string *string_literal;

        /* For EX_IDENT, the identifier. */
        uint32_t name_ref;
        /* For EX_INT_LIT, the integer constant. */
        struct tacc_int_literal *int_literal;
        /* For EX_FLOAT_LIT, the floating-point constant. */
        struct tacc_float_literal *float_literal;
        /* For EX_CHAR_LIT, the character constant. */
        struct tacc_char_literal *char_literal;
    } extra;
};

struct tacc_expr *tacc_expr_new(void);
struct tacc_int_literal *tacc_int_literal_new(void);
struct tacc_char_literal *tacc_char_literal_new(void);
struct tacc_float_literal *tacc_float_literal_new(void);
struct tacc_type_name *tacc_type_name_new(void);
void tacc_expr_init(struct tacc_expr *expr);
void tacc_int_literal_free(struct tacc_int_literal *int_literal);
void tacc_char_literal_free(struct tacc_char_literal *literal);
void tacc_float_literal_free(struct tacc_float_literal *float_literal);
void tacc_expr_free(struct tacc_expr *expr);
void tacc_type_name_free(struct tacc_type_name *type_name);

#endif
