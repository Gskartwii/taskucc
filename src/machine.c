#include "machine.h"
#include "decl.h"
#include "expr.h"
#include "global_object.h"
#include "namespaces.h"
#include "soft_u64.h"
#include "type.h"
#include "util.h"
#include <string.h>

struct tacc_val *tacc_val_new(void) {
    struct tacc_val *val;

    val = tacc_malloc(sizeof(struct tacc_val));
    val->type = NULL;
    val->string_literal = NULL;

    return val;
}

tacc_bool tacc_val_is_integral(struct tacc_val *val) {
    return tacc_type_is_integral(val->type);
}

tacc_bool tacc_val_is_signed(struct tacc_val *val) {
    return tacc_type_is_signed(val->type);
}

tacc_bool tacc_val_is_scalar(struct tacc_val *val) {
    return tacc_type_is_scalar(val->type);
}

tacc_bool tacc_val_is_arithmetic(struct tacc_val *val) {
    return tacc_type_is_arithmetic(val->type);
}

tacc_bool tacc_val_is_truthy(struct tacc_val *val) {
    if (tacc_val_is_integral(val)) {
        return !tacc_u64_is_zero(val->value.int_value);
    }
    tacc_assert(ASSERT_TODO, 0, "non-integral values");
    return 0;
}

void tacc_val_convert(struct tacc_val *val, struct tacc_type *into) {
    if (into->kind == TYK_ARRAY) {
        tacc_assert(ASSERT_DIAG,
                    val->type->kind == TYK_ARRAY && val->string_literal != NULL,
                    "can't consteval-convert non-array to array");
        tacc_assert(
            ASSERT_ICE,
            tacc_type_is_character(val->type->extra.array->element_type) &&
                tacc_type_is_character(into->extra.array->element_type),
            "converting between arrays that are not string literals in consteval");
        val->type = into;
        return;
    }

    if (into->kind == TYK_PTR) {
        /* TODO: this type checking is pretty lax */
        if (val->type->kind == TYK_PTR) {
            val->type = into;
            return;
        }

        tacc_assert(ASSERT_DIAG,
                    val->type->kind == TYK_ARRAY && val->string_literal != NULL,
                    "converting non-array/non-pointer to pointer in consteval");
        tacc_assert(
            ASSERT_ICE,
            tacc_type_is_character(val->type->extra.array->element_type),
            "converting non-string literal array to pointer in consteval");

        val->value.ptr_value = tacc_ptr_val_new();
        val->value.ptr_value->str = NULL;
        val->type = into;
        return;
    }

    if (tacc_type_is_subset(val->type, into)) {
        /* already fits into destination type */
        return;
    }
    if (tacc_type_is_signed(into)) {
        tacc_u64_sext(val->value.int_value,
                      val->value.int_value,
                      (int) tacc_type_bit_width(into));
        return;
    }
    tacc_u64_zext(val->value.int_value,
                  val->value.int_value,
                  (int) tacc_type_bit_width(into));
}

void tacc_val_usual_arithmetic_conversions(struct tacc_val *a,
                                           struct tacc_val *b,
                                           struct tacc_type_list *basic_types) {
    enum tacc_conversion_kind conv_kind;
    struct tacc_type *to_type;

    to_type =
        tacc_get_basic_type(basic_types,
                            tacc_type_usual_arithmetic_conversions(
                                &conv_kind, a->type, b->type, basic_types));
    if (conv_kind == CONV_LEFT) {
        tacc_val_convert(a, to_type);
    } else if (conv_kind == CONV_RIGHT) {
        tacc_val_convert(b, to_type);
    } else if (conv_kind == CONV_BOTH) {
        tacc_val_convert(a, to_type);
        tacc_val_convert(b, to_type);
    }
}

tacc_bool tacc_val_is_negative(struct tacc_val *val) {
    if (!tacc_val_is_signed(val)) {
        return 0;
    }
    return (val->value.int_value->high >> ((unsigned) 31)) != 0;
}

tacc_bool tacc_val_is_eq(struct tacc_val *a, struct tacc_val *b) {
    tacc_assert(ASSERT_TODO,
                tacc_val_is_integral(a) && tacc_val_is_integral(b),
                "non-integral eq");
    return tacc_u64_eq(a->value.int_value, b->value.int_value);
}

static struct tacc_val *tacc_val_add(struct tacc_val *a, struct tacc_val *b) {
    struct tacc_val *result;
    tacc_assert(ASSERT_TODO,
                tacc_val_is_integral(a) && tacc_val_is_integral(b),
                "non-integral const-eval +");

    result = tacc_val_new();
    result->value.int_value = tacc_u64_new();
    result->type = a->type;

    tacc_u64_add(
        result->value.int_value, a->value.int_value, b->value.int_value);
    /* TODO: sign-extend/zero-extend */

    return result;
}

static struct tacc_val *tacc_val_sub(struct tacc_val *a, struct tacc_val *b) {
    struct tacc_val *result;
    tacc_assert(ASSERT_TODO,
                tacc_val_is_integral(a) && tacc_val_is_integral(b),
                "non-integral const-eval -");

    result = tacc_val_new();
    result->value.int_value = tacc_u64_new();
    result->type = a->type;

    tacc_u64_sub(
        result->value.int_value, a->value.int_value, b->value.int_value);
    /* TODO: sign-extend/zero-extend */

    return result;
}

static struct tacc_val *tacc_val_mul(struct tacc_val *a, struct tacc_val *b) {
    struct tacc_val *result;
    tacc_assert(ASSERT_TODO,
                tacc_val_is_integral(a) && tacc_val_is_integral(b),
                "non-integral const-eval *");

    result = tacc_val_new();
    result->value.int_value = tacc_u64_new();
    result->type = a->type;

    tacc_u64_mul(
        result->value.int_value, a->value.int_value, b->value.int_value);
    /* TODO: sign-extend/zero-extend */

    return result;
}

static struct tacc_val *tacc_val_div(struct tacc_val *a, struct tacc_val *b) {
    struct tacc_val *result;
    struct tacc_u64 remainder;

    tacc_assert(ASSERT_TODO,
                tacc_val_is_integral(a) && tacc_val_is_integral(b),
                "non-integral const-eval /");

    result = tacc_val_new();
    result->value.int_value = tacc_u64_new();
    result->type = a->type;

    if (tacc_type_is_signed(result->type)) {
        tacc_u64_sdiv(result->value.int_value,
                      &remainder,
                      a->value.int_value,
                      b->value.int_value);
    } else {
        tacc_u64_udiv(result->value.int_value,
                      &remainder,
                      a->value.int_value,
                      b->value.int_value);
    }
    /* TODO: sign-extend/zero-extend */

    return result;
}

static struct tacc_val *tacc_val_bor(struct tacc_val *a, struct tacc_val *b) {
    struct tacc_val *result;

    result = tacc_val_new();
    result->value.int_value = tacc_u64_new();
    result->type = a->type;

    tacc_u64_or(
        result->value.int_value, a->value.int_value, b->value.int_value);
    /* TODO: sign-extend/zero-extend */

    return result;
}

static tacc_bool tacc_val_is_ge(struct tacc_val *a, struct tacc_val *b) {
    tacc_assert(ASSERT_TODO,
                tacc_val_is_integral(a) && tacc_val_is_integral(b),
                "non-integral ge");
    if (tacc_val_is_signed(a)) {
        return tacc_u64_sge(a->value.int_value, b->value.int_value);
    }
    return tacc_u64_uge(a->value.int_value, b->value.int_value);
}
static tacc_bool tacc_val_is_gt(struct tacc_val *a, struct tacc_val *b) {
    tacc_assert(ASSERT_TODO,
                tacc_val_is_integral(a) && tacc_val_is_integral(b),
                "non-integral ge");
    if (tacc_val_is_signed(a)) {
        return tacc_u64_sgt(a->value.int_value, b->value.int_value);
    }
    return tacc_u64_ugt(a->value.int_value, b->value.int_value);
}
static tacc_bool tacc_val_is_lt(struct tacc_val *a, struct tacc_val *b) {
    tacc_assert(ASSERT_TODO,
                tacc_val_is_integral(a) && tacc_val_is_integral(b),
                "non-integral lt");
    if (tacc_val_is_signed(a)) {
        return tacc_u64_slt(a->value.int_value, b->value.int_value);
    }
    return tacc_u64_ult(a->value.int_value, b->value.int_value);
}

struct tacc_val *tacc_val_from_int(int value, struct tacc_type *ty) {
    struct tacc_val *val;

    val = tacc_val_new();
    val->type = ty;
    val->value.int_value = tacc_u64_new_from_u32((uint32_t) value);
    if (tacc_val_is_signed(val) && (value < 0)) {
        val->value.int_value->high = 0xFFFFFFFF;
    }

    return val;
}

void tacc_ptr_val_free(struct tacc_ptr_val *ptr_val) {
    if (ptr_val->is_owned_string) {
        tacc_dynstring_free(ptr_val->str);
    }
    tacc_free(ptr_val->offset);
    tacc_free(ptr_val);
}

void tacc_val_free(struct tacc_val *val) {
    if (val->string_literal != NULL) {
        tacc_dynstring_free(val->string_literal);
    }
    if (val->type->kind == TYK_PTR) {
        if (val->value.ptr_value != NULL) {
            tacc_ptr_val_free(val->value.ptr_value);
        }
    } else if (tacc_val_is_integral(val)) {
        tacc_free(val->value.int_value);
    }
    tacc_free(val);
}

struct tacc_ptr_val *tacc_ptr_val_new(void) {
    struct tacc_ptr_val *ptr_val;

    ptr_val = tacc_malloc(sizeof(struct tacc_ptr_val));
    ptr_val->str = NULL;
    ptr_val->offset = tacc_u64_new();
    ptr_val->is_owned_string = 0;

    return ptr_val;
}

struct tacc_val *tacc_val_zero(struct tacc_type *ty) {
    struct tacc_val *val;

    val = tacc_val_new();
    val->type = ty;

    if (ty->kind == TYK_PTR) {
        val->value.ptr_value = tacc_ptr_val_new();
        return val;
    }
    tacc_assert(ASSERT_TODO,
                tacc_type_is_integral(ty),
                "zero values for non-integral types");
    val->value.int_value = tacc_u64_new();

    return val;
}

static struct tacc_val *
tacc_int_literal_eval(struct tacc_int_literal *literal,
                      struct tacc_target *target,
                      struct tacc_type_list *basic_types) {
    struct tacc_val *val;
    tacc_bool can_be_unsigned;

    can_be_unsigned = literal->suffix_u || (literal->base != 10);

    if (tacc_u64_ugt(literal->number, target->sllong->max)) {
        tacc_assert(ASSERT_DIAG, can_be_unsigned, "integer literal overflow");
    }

    val = tacc_val_new();
    val->value.int_value = tacc_u64_clone(literal->number);

    if (literal->suffix_ll) {
        if (literal->suffix_u) {
            val->type = tacc_get_basic_type(basic_types, TYK_ULONGLONG);
            return val;
        }
        if (tacc_u64_ugt(literal->number, target->sllong->max)) {
            val->type = tacc_get_basic_type(basic_types, TYK_ULONGLONG);
            return val;
        }
        val->type = tacc_get_basic_type(basic_types, TYK_SLONGLONG);
        return val;
    }
    if (literal->suffix_l) {
        if (literal->suffix_u) {
            if (tacc_u64_ule(literal->number, target->ulong->max)) {
                val->type = tacc_get_basic_type(basic_types, TYK_ULONG);
                return val;
            }
            val->type = tacc_get_basic_type(basic_types, TYK_ULONGLONG);
        } else if (tacc_u64_ule(literal->number, target->slong->max)) {
            val->type = tacc_get_basic_type(basic_types, TYK_SLONG);
        } else if (can_be_unsigned &&
                   tacc_u64_ule(literal->number, target->ulong->max)) {
            val->type = tacc_get_basic_type(basic_types, TYK_ULONG);
        } else if (tacc_u64_ule(literal->number, target->sllong->max)) {
            val->type = tacc_get_basic_type(basic_types, TYK_SLONGLONG);
        } else {
            val->type = tacc_get_basic_type(basic_types, TYK_ULONGLONG);
        }
        return val;
    }

    if (literal->suffix_u) {
        if (tacc_u64_ule(literal->number, target->uint->max)) {
            val->type = tacc_get_basic_type(basic_types, TYK_UINT);
        } else if (tacc_u64_ule(literal->number, target->ulong->max)) {
            val->type = tacc_get_basic_type(basic_types, TYK_ULONG);
        } else {
            val->type = tacc_get_basic_type(basic_types, TYK_ULONGLONG);
        }
        return val;
    }

    if (tacc_u64_ule(literal->number, target->sint->max)) {
        val->type = tacc_get_basic_type(basic_types, TYK_SINT);
    } else if (can_be_unsigned &&
               tacc_u64_ule(literal->number, target->uint->max)) {
        val->type = tacc_get_basic_type(basic_types, TYK_UINT);
    } else if (tacc_u64_ule(literal->number, target->slong->max)) {
        val->type = tacc_get_basic_type(basic_types, TYK_SLONG);
    } else if (can_be_unsigned &&
               tacc_u64_ule(literal->number, target->ulong->max)) {
        val->type = tacc_get_basic_type(basic_types, TYK_ULONG);
    } else if (tacc_u64_ule(literal->number, target->sllong->max)) {
        val->type = tacc_get_basic_type(basic_types, TYK_SLONGLONG);
    } else {
        val->type = tacc_get_basic_type(basic_types, TYK_ULONGLONG);
    }
    return val;
}

static void tacc_eval_check_lval_to_va_list(struct tacc_type *ty,
                                            struct tacc_type *va_list_ty) {
    struct tacc_type *sub_ty;
    tacc_assert(ASSERT_DIAG,
                ty->kind == TYK_LVALUE,
                "va_* macro used with non-lvalue operand");
    sub_ty = ty->extra.lvalue->underlying;
    if (tacc_type_is_array(va_list_ty) && sub_ty->kind == TYK_PTR) {
        sub_ty = sub_ty->extra.pointer.pointee;
        tacc_assert(
            ASSERT_DIAG,
            tacc_type_is_compatible(sub_ty,
                                    va_list_ty->extra.array->element_type),
            "va_* macro used without va_list as first operand, even as pointer");
        return;
    }
    tacc_assert(ASSERT_DIAG,
                tacc_type_is_compatible(sub_ty, va_list_ty),
                "va_* macro used without va_list as first operand");
}

static struct tacc_type *tacc_type_to_rval_type(struct tacc_type *in_type) {
    if (in_type == NULL) {
        return NULL;
    }
    if (in_type->kind == TYK_LVALUE) {
        return in_type->extra.lvalue->underlying;
    }
    return in_type;
}

struct tacc_type *tacc_eval_result_type(struct tacc_expr *expr,
                                        struct tacc_type *op1_maybe_lval,
                                        struct tacc_type *op2_maybe_lval,
                                        struct tacc_type *op3_maybe_lval,
                                        struct tacc_eval_context *ctx) {
    enum tacc_conversion_kind conv_kind;
    struct tacc_type *ty;
    struct tacc_type_list_entry *entry;
    struct tacc_field_list *fields;
    struct tacc_field *field;
    struct tacc_type *op1_type;
    struct tacc_type *op2_type;
    struct tacc_type *op3_type;

    op1_type = tacc_type_to_rval_type(op1_maybe_lval);
    op2_type = tacc_type_to_rval_type(op2_maybe_lval);
    op3_type = tacc_type_to_rval_type(op3_maybe_lval);

    switch (expr->kind) {
    case EX_UNINIT:
        tacc_assert(ASSERT_ICE, 0, "invalid uninitialized expr");
        break;
    case EX_INT_LIT:
    case EX_CHAR_LIT:
    case EX_FLOAT_LIT:
    case EX_STRING_LIT:
    case EX_IDENT:
        return tacc_expr_eval_ty(expr, ctx);

    case EX_COMMA:
        tacc_assert(ASSERT_TODO, 0, "eval type of comma expression");
        break;

    case EX_ADD:
        if (op1_type->kind == TYK_PTR) {
            tacc_assert(ASSERT_DIAG,
                        tacc_type_is_integral(op2_type),
                        "cannot add non-integer to pointer");
            return op1_type;
        }
        if (op2_type->kind == TYK_PTR) {
            tacc_assert(ASSERT_DIAG,
                        tacc_type_is_integral(op1_type),
                        "cannot add non-integer to pointer");
            return op2_type;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_arithmetic(op1_type) &&
                        tacc_type_is_arithmetic(op2_type),
                    "cannot add non-arithmetic, non-pointer types");
        return tacc_get_basic_type(
            ctx->basic_types,
            tacc_type_usual_arithmetic_conversions(
                &conv_kind, op1_type, op2_type, ctx->basic_types));
    case EX_SUB:
        if (op2_type->kind == TYK_PTR) {
            tacc_assert(ASSERT_DIAG,
                        op1_type->kind == TYK_PTR,
                        "cannot subtract non-pointer and pointer");
            return tacc_get_ptrdiff_type(ctx->namespaces);
        }
        if (op1_type->kind == TYK_PTR) {
            tacc_assert(ASSERT_DIAG,
                        tacc_type_is_integral(op2_type),
                        "cannot subtract non-integer from pointer");
            return op1_type;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_arithmetic(op1_type) &&
                        tacc_type_is_arithmetic(op2_type),
                    "subtraction of non-pointer, non-integer types");
        return tacc_get_basic_type(
            ctx->basic_types,
            tacc_type_usual_arithmetic_conversions(
                &conv_kind, op1_type, op2_type, ctx->basic_types));
    case EX_MUL:
    case EX_DIV:
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_arithmetic(op1_type) &&
                        tacc_type_is_arithmetic(op2_type),
                    "multiplicative expression with non-arithmetic types");
        return tacc_get_basic_type(
            ctx->basic_types,
            tacc_type_usual_arithmetic_conversions(
                &conv_kind, op1_type, op2_type, ctx->basic_types));
    case EX_REM:
    case EX_BAND:
    case EX_BOR:
    case EX_BXOR:
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_integral(op1_type) &&
                        tacc_type_is_integral(op2_type),
                    "remainder expression with non-arithmetic types");
        return tacc_get_basic_type(
            ctx->basic_types,
            tacc_type_usual_arithmetic_conversions(
                &conv_kind, op1_type, op2_type, ctx->basic_types));

    case EX_POS:
    case EX_NEG:
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_arithmetic(op1_type),
                    "unary arithmetic expression with non-arithmetic type");
        if (tacc_type_kind_needs_promotions(op1_type->kind)) {
            return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
        }
        return op1_type;
    case EX_BNOT:
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_integral(op1_type),
                    "~ expression with non-integral type");
        if (tacc_type_kind_needs_promotions(op1_type->kind)) {
            return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
        }
        return op1_type;
    case EX_SHL:
    case EX_SHR:
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_integral(op1_type) &&
                        tacc_type_is_integral(op2_type),
                    "shift operation on non-integral types");
        if (tacc_type_kind_needs_promotions(op1_type->kind)) {
            return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
        }
        return op1_type;
    case EX_AND:
    case EX_OR:
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_scalar(op1_type) &&
                        tacc_type_is_scalar(op2_type),
                    "logical expression without scalar type");
        return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
    case EX_NOT:
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_scalar(op1_type),
                    "unary ! without scalar type");
        return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
    case EX_EQ:
    case EX_NE:
        if (op1_type->kind == TYK_PTR && tacc_type_is_integral(op2_type)) {
            /* TODO: too lenient, this should only accept nullptrs */
            return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
        }
        if (op2_type->kind == TYK_PTR && tacc_type_is_integral(op1_type)) {
            /* TODO: too lenient, this should only accept nullptrs */
            return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
        }
        if (tacc_type_is_arithmetic(op1_type) &&
            tacc_type_is_arithmetic(op2_type)) {
            return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
        }
        tacc_assert(ASSERT_DIAG,
                    op1_type->kind == TYK_PTR && op2_type->kind == TYK_PTR,
                    "non-arithmetic, non-pointer equality operator");
        if (tacc_type_is_ptr_to(op1_type, TYK_VOID)) {
            return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
        }
        if (tacc_type_is_ptr_to(op2_type, TYK_VOID)) {
            return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_compatible(op1_type->extra.pointer.pointee,
                                            op1_type->extra.pointer.pointee),
                    "incompatible pointers compared");
        return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
    case EX_LE:
    case EX_LT:
    case EX_GE:
    case EX_GT:
        if (tacc_type_is_arithmetic(op1_type) &&
            tacc_type_is_arithmetic(op2_type)) {
            /*
             * TODO: if complex types ever exist, this is too lenient. Only real
             * types should be accepted.
             */
            return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
        }
        tacc_assert(ASSERT_DIAG,
                    op1_type->kind == TYK_PTR && op2_type->kind == TYK_PTR,
                    "non-arithmetic, non-pointer equality operator");
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_compatible(op1_type->extra.pointer.pointee,
                                            op2_type->extra.pointer.pointee),
                    "incompatible pointers compared");
        return tacc_get_basic_type(ctx->basic_types, TYK_SINT);

    case EX_ADDROF:
        tacc_assert(ASSERT_DIAG,
                    op1_maybe_lval->kind == TYK_LVALUE,
                    "taking address of non-lvalue");
        tacc_assert(ASSERT_DIAG,
                    op1_maybe_lval->extra.lvalue->bitfield_size == 0,
                    "taking address of bitfield");
        return tacc_type_to_pointer(ctx->target->pointer_ty, op1_type, 1);

    case EX_CAST:
        ty = tacc_eval_declarator(
            ctx,
            tacc_eval_type(ctx, expr->extra.type->base_type),
            expr->extra.type->type_extension);
        if (ty->kind == TYK_VOID) {
            return ty;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_scalar(ty) && tacc_type_is_scalar(op1_type),
                    "cast into non-void not involving scalar types");
        return ty;

    case EX_SIZEOF:
        return tacc_get_size_type(ctx->namespaces);

    case EX_SIZEOF_TY:
        tacc_eval_declarator(ctx,
                             tacc_eval_type(ctx, expr->extra.type->base_type),
                             expr->extra.type->type_extension);
        return tacc_get_size_type(ctx->namespaces);

    case EX_SELECT:
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_scalar(op1_type),
                    "bad type in conditional expression guard");
        if (tacc_type_is_compatible(op2_type, op3_type)) {
            return op2_type;
        }
        if (tacc_type_is_arithmetic(op2_type) &&
            tacc_type_is_arithmetic(op3_type)) {
            return tacc_get_basic_type(
                ctx->basic_types,
                tacc_type_usual_arithmetic_conversions(
                    &conv_kind, op2_type, op3_type, ctx->basic_types));
        }
        if (op2_type->kind == TYK_PTR) {
            if (tacc_type_is_ptr_to(op3_type, TYK_VOID)) {
                return op3_type;
            }
            if (tacc_type_is_ptr_to(op2_type, TYK_VOID) &&
                op3_type->kind == TYK_PTR) {
                return op2_type;
            }
            tacc_assert(ASSERT_DIAG,
                        tacc_type_is_integral(op2_type),
                        "bad types in conditional expression");
            return op2_type;
        }

        tacc_assert(ASSERT_DIAG,
                    op3_type->kind == TYK_PTR,
                    "bad types in conditional expression");
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_integral(op2_type),
                    "bad types in conditional expression");
        return op3_type;

    case EX_NAME_OF_FUNC:
        tacc_assert(ASSERT_TODO, 0, "__FUNCTION__ type-eval");
        break;

    case EX_ASSI:
        tacc_assert(ASSERT_DIAG,
                    op1_maybe_lval->kind == TYK_LVALUE,
                    "assignment operation not applied to lvalue");
        if (tacc_type_is_arithmetic(op1_type) &&
            tacc_type_is_arithmetic(op2_type)) {
            return op1_type;
        }
        if (op1_type->kind == TYK_STRUCT || op1_type->kind == TYK_UNION) {
            tacc_assert(ASSERT_DIAG,
                        tacc_type_is_compatible(op1_type, op2_type),
                        "incompatible compound types used for assignment");
            return op1_type;
        }
        if (op1_type->kind == TYK_BOOL && op2_type->kind == TYK_PTR) {
            return op1_type;
        }
        if (op1_type->kind == TYK_PTR && tacc_type_is_integral(op2_type)) {
            /*
             * TODO: too lenient, but needed for null pointer constant support
             */
            return op1_type;
        }
        tacc_assert(ASSERT_DIAG,
                    op1_type->kind == TYK_PTR && op2_type->kind == TYK_PTR,
                    "invalid types used for assignment");
        if (tacc_type_is_compatible(op1_type->extra.pointer.pointee,
                                    op2_type->extra.pointer.pointee)) {
            return op1_type;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_ptr_to(op1_type, TYK_VOID) ||
                        tacc_type_is_ptr_to(op2_type, TYK_VOID),
                    "bad pointer types used for assignment");
        return op1_type;
    case EX_ADD_ASSI:
    case EX_SUB_ASSI:
        tacc_assert(ASSERT_DIAG,
                    op1_maybe_lval->kind == TYK_LVALUE,
                    "assignment operation not applied to lvalue");
        if (op1_type->kind == TYK_PTR) {
            tacc_assert(ASSERT_DIAG,
                        tacc_type_is_arithmetic(op2_type),
                        "bad operand type in compound assignment to pointer");
            return op1_type;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_arithmetic(op1_type) &&
                        tacc_type_is_arithmetic(op2_type),
                    "bad operand type in compound assignment");
        return op1_type;
    case EX_MUL_ASSI:
    case EX_DIV_ASSI:
        tacc_assert(ASSERT_DIAG,
                    op1_maybe_lval->kind == TYK_LVALUE,
                    "assignment operation not applied to lvalue");
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_arithmetic(op1_type) &&
                        tacc_type_is_arithmetic(op2_type),
                    "bad operand type in compound assignment");
        return op1_type;
    case EX_REM_ASSI:
    case EX_BAND_ASSI:
    case EX_BOR_ASSI:
    case EX_BXOR_ASSI:
    case EX_LSH_ASSI:
    case EX_RSH_ASSI:
        tacc_assert(ASSERT_DIAG,
                    op1_maybe_lval->kind == TYK_LVALUE,
                    "assignment operation not applied to lvalue");
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_integral(op1_type) &&
                        tacc_type_is_integral(op2_type),
                    "bad operand type in compound assignment");
        return op1_type;
    case EX_INCR_PRE:
    case EX_DECR_PRE:
    case EX_INCR_POST:
    case EX_DECR_POST:
        tacc_assert(ASSERT_DIAG,
                    op1_maybe_lval->kind == TYK_LVALUE,
                    "assignment operation not applied to lvalue");
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_arithmetic(op1_type) ||
                        op1_type->kind == TYK_PTR,
                    "bad operand type in ++ or --");
        return op1_type;

    case EX_CALL:
        tacc_assert(ASSERT_TODO, 0, "call type-eval");
        break;

    case EX_SUBSCRIPT:
        if (op1_type->kind == TYK_PTR) {
            tacc_assert(ASSERT_DIAG,
                        tacc_type_is_integral(op2_type),
                        "cannot subscript with non-integer");
            return tacc_type_to_lvalue(ctx->target->pointer_ty,
                                       op1_type->extra.pointer.pointee);
        }
        tacc_assert(ASSERT_DIAG,
                    op2_type->kind == TYK_PTR,
                    "subscript not involving a pointer");
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_integral(op1_type),
                    "cannot subscript with non-integer");
        return tacc_type_to_lvalue(ctx->target->pointer_ty,
                                   op2_type->extra.pointer.pointee);

    case EX_DEREF:
        tacc_assert(
            ASSERT_DIAG, op1_type->kind == TYK_PTR, "deref of non-pointer");
        return tacc_type_to_lvalue(ctx->target->pointer_ty,
                                   op1_type->extra.pointer.pointee);

    case EX_PTR_MEMBER:
        tacc_assert(ASSERT_DIAG,
                    op1_type->kind == TYK_PTR,
                    "member-deref of non-pointer");
        op1_type = op1_type->extra.pointer.pointee;
        /* fallthrough */
    case EX_MEMBER:
        tacc_assert(ASSERT_DIAG,
                    op1_type->kind == TYK_STRUCT || op1_type->kind == TYK_UNION,
                    "member taken of value that is not an union nor a struct");
        fields = op1_type->extra.structure->fields;
        field = tacc_field_list_find(
            fields, tacc_dynstring_as_str(expr->extra.field_name));
        tacc_assert(ASSERT_DIAG,
                    field != NULL,
                    "field not found: %s",
                    tacc_dynstring_as_str(expr->extra.field_name));
        tacc_assert(
            ASSERT_TODO, !field->is_bitfield, "typeof applied to bitfield");
        if (op1_maybe_lval->kind == TYK_LVALUE || expr->kind == EX_PTR_MEMBER) {
            return tacc_type_to_lvalue(ctx->target->pointer_ty, field->type);
        } else {
            return field->type;
        }

    case EX_COMPOUND_LIT:
        tacc_assert(ASSERT_TODO, 0, "compound-lit type-eval");
        break;

    case EX_BUILTIN_VA_START:
    case EX_BUILTIN_VA_END:
    case EX_BUILTIN_VA_COPY:
        entry = tacc_type_list_get(ctx->namespaces->builtin_types,
                                   BUILTINTY_VA_LIST);
        tacc_eval_check_lval_to_va_list(op1_maybe_lval, entry->content);
        if (expr->kind == EX_BUILTIN_VA_COPY) {
            /* TODO: might be useful to permit non-lvalues here. maybe. */
            tacc_eval_check_lval_to_va_list(op2_maybe_lval, entry->content);
        }
        return tacc_get_basic_type(ctx->basic_types, TYK_VOID);
    case EX_BUILTIN_VA_ARG:
        entry = tacc_type_list_get(ctx->namespaces->builtin_types,
                                   BUILTINTY_VA_LIST);
        tacc_eval_check_lval_to_va_list(op1_maybe_lval, entry->content);
        return tacc_eval_declarator(
            ctx,
            tacc_eval_type(ctx, expr->extra.type->base_type),
            expr->extra.type->type_extension);
    }
    return NULL;
}

struct tacc_type *tacc_expr_eval_ty(struct tacc_expr *expr,
                                    struct tacc_eval_context *ctx) {
    struct tacc_global_object_map_entry *obj_entry;
    struct tacc_val *val;
    struct tacc_type *l_result;
    struct tacc_type *r_result;
    struct tacc_type *result;
    struct tacc_global_object *obj;
    struct tacc_type *sint_ty;

    sint_ty = tacc_get_basic_type(ctx->basic_types, TYK_SINT);

    switch (expr->kind) {
    case EX_UNINIT:
        tacc_assert(ASSERT_ICE, 0, "invalid uninitialized expr");
        break;
    case EX_INT_LIT:
        val = tacc_int_literal_eval(
            expr->extra.int_literal, ctx->target, ctx->basic_types);
        result = val->type;
        tacc_val_free(val);
        return result;
    case EX_CHAR_LIT:
        if (expr->extra.char_literal->is_wide &&
            ctx->target->cchar->is_signed) {
            return tacc_get_basic_type(ctx->basic_types, TYK_UINT);
        }
        return sint_ty;
    case EX_FLOAT_LIT:
        tacc_assert(ASSERT_TODO, 0, "float-literal type-eval");
        break;
    case EX_STRING_LIT:
        return tacc_type_to_lvalue(
            ctx->target->pointer_ty,
            tacc_type_to_array(
                tacc_get_basic_type(ctx->basic_types, TYK_CHAR),
                (uint32_t) (tacc_dynstring_len(expr->extra.string_literal))));
    case EX_IDENT:
        if (ctx->local_objects != NULL) {
            obj_entry = tacc_global_object_map_get(ctx->local_objects,
                                                   expr->extra.name_ref);
            if (obj_entry != NULL) {
                return tacc_type_to_lvalue(ctx->target->pointer_ty,
                                           obj_entry->content->extra.obj_type);
            }
        }
        if (ctx->namespaces == NULL) {
            break;
        }
        obj = tacc_ns_resolve_global(ctx->namespaces, expr->extra.name_ref);
        if (obj == NULL) {
            break;
        }
        if (obj->is_enumerator) {
            return sint_ty;
        }
        l_result = obj->extra.obj_type;
        if (l_result->kind == TYK_FN) {
            return l_result;
        }
        return tacc_type_to_lvalue(ctx->target->pointer_ty,
                                   obj->extra.obj_type);

    case EX_POS:
    case EX_NEG:
    case EX_BNOT:
    case EX_NOT:
    case EX_ADDROF:
    case EX_CAST:
    case EX_INCR_PRE:
    case EX_DECR_PRE:
    case EX_INCR_POST:
    case EX_DECR_POST:
    case EX_DEREF:
    case EX_MEMBER:
    case EX_PTR_MEMBER:
    case EX_BUILTIN_VA_ARG:
    case EX_BUILTIN_VA_END:
    case EX_SIZEOF:
        l_result = tacc_expr_eval_ty(expr->op1, ctx);
        return tacc_eval_result_type(expr, l_result, NULL, NULL, ctx);

    case EX_ADD:
    case EX_SUB:
    case EX_MUL:
    case EX_DIV:
    case EX_REM:
    case EX_BAND:
    case EX_BOR:
    case EX_BXOR:
    case EX_SHL:
    case EX_SHR:
    case EX_AND:
    case EX_OR:
    case EX_EQ:
    case EX_NE:
    case EX_LE:
    case EX_LT:
    case EX_GE:
    case EX_GT:
    case EX_ASSI:
    case EX_ADD_ASSI:
    case EX_SUB_ASSI:
    case EX_MUL_ASSI:
    case EX_DIV_ASSI:
    case EX_REM_ASSI:
    case EX_BAND_ASSI:
    case EX_BOR_ASSI:
    case EX_BXOR_ASSI:
    case EX_LSH_ASSI:
    case EX_RSH_ASSI:
    case EX_SUBSCRIPT:
    case EX_BUILTIN_VA_START:
    case EX_BUILTIN_VA_COPY:
        l_result = tacc_expr_eval_ty(expr->op1, ctx);
        r_result = tacc_expr_eval_ty(expr->op2, ctx);
        return tacc_eval_result_type(expr, l_result, r_result, NULL, ctx);

    case EX_SELECT:
        l_result = tacc_expr_eval_ty(expr->op1, ctx);
        r_result = tacc_expr_eval_ty(expr->op2, ctx);
        return tacc_eval_result_type(
            expr, l_result, r_result, tacc_expr_eval_ty(expr->op3, ctx), ctx);

    case EX_SIZEOF_TY:
    case EX_NAME_OF_FUNC:
        return tacc_eval_result_type(expr, NULL, NULL, NULL, ctx);

    case EX_CALL:
        tacc_assert(ASSERT_TODO, 0, "call type-eval");
        break;

    case EX_COMMA:
        tacc_assert(ASSERT_TODO, 0, "comma type-eval");
        break;

    case EX_COMPOUND_LIT:
        tacc_assert(ASSERT_TODO, 0, "compound-lit type-eval");
        break;
    }
    return NULL;
}

struct tacc_val *tacc_expr_const_eval(struct tacc_expr *expr,
                                      struct tacc_eval_context *ctx,
                                      tacc_bool implicit_conversions) {
    struct tacc_val *l_result;
    struct tacc_val *r_result;
    struct tacc_val *result;
    struct tacc_global_object *obj;
    struct tacc_type *sint_ty;
    struct tacc_type *ty;

    sint_ty = tacc_get_basic_type(ctx->basic_types, TYK_SINT);

    switch (expr->kind) {
    case EX_UNINIT:
        tacc_assert(ASSERT_ICE, 0, "invalid uninitialized expr");
        return NULL;
    case EX_INT_LIT:
        result = tacc_int_literal_eval(
            expr->extra.int_literal, ctx->target, ctx->basic_types);
        break;
    case EX_CHAR_LIT:
        result = tacc_val_new();
        if (expr->extra.char_literal->is_wide &&
            ctx->target->cchar->is_signed) {
            result->type = tacc_get_basic_type(ctx->basic_types, TYK_UINT);
        } else {
            result->type = sint_ty;
        }
        result->value.int_value =
            tacc_u64_clone(expr->extra.char_literal->number);
        break;
    case EX_FLOAT_LIT:
        tacc_assert(ASSERT_TODO, 0, "float-literal consteval");
        return NULL;
    case EX_STRING_LIT:
        result = tacc_val_new();
        result->type = tacc_eval_result_type(expr, NULL, NULL, NULL, ctx);
        result->string_literal =
            tacc_dynstring_clone(expr->extra.string_literal);
        break;
    case EX_IDENT:
        if (ctx->namespaces == NULL) {
            return NULL;
        }
        obj = tacc_ns_resolve_global(ctx->namespaces, expr->extra.name_ref);
        if (obj == NULL) {
            return NULL;
        }
        result = tacc_val_new();
        if (obj->is_enumerator) {
            result->type = sint_ty;
            result->value.int_value = tacc_u64_new();
            tacc_u64_copy(result->value.int_value, obj->extra.enumerator_value);
            break;
        }
        result->type =
            tacc_type_to_lvalue(ctx->target->pointer_ty, obj->extra.obj_type);
        result->value.ptr_value = tacc_ptr_val_new();
        result->value.ptr_value->str =
            tacc_get_name(ctx->namespaces, obj->name_ref);
        break;
    case EX_ADD:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_TODO,
                    tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    "non-arithmetic + consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        result = tacc_val_add(l_result, r_result);
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        break;
    case EX_SUB:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_TODO,
                    tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    "non-arithmetic eq consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        result = tacc_val_sub(l_result, r_result);
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        break;
    case EX_MUL:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    "cannot multiply non-arithmetic types");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        result = tacc_val_mul(l_result, r_result);
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        break;
    case EX_DIV:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    "cannot divide non-arithmetic types");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        result = tacc_val_div(l_result, r_result);
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        break;
    case EX_REM:
        tacc_assert(ASSERT_TODO, 0, "rem consteval");
        return NULL;
    case EX_POS:
        tacc_assert(ASSERT_TODO, 0, "pos consteval");
        return NULL;
    case EX_NEG:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_arithmetic(l_result),
                    "negation of non-arithmetic type");
        tacc_assert(ASSERT_TODO,
                    tacc_val_is_integral(l_result),
                    "negation of non-integer type");
        if (tacc_type_kind_needs_promotions(l_result->type->kind)) {
            tacc_val_convert(l_result,
                             tacc_get_basic_type(ctx->basic_types, TYK_SINT));
        }
        tacc_u64_neg(l_result->value.int_value, l_result->value.int_value);
        result = l_result;
        break;
    case EX_BAND:
        tacc_assert(ASSERT_TODO, 0, "& consteval");
        return NULL;
    case EX_BOR:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_integral(l_result) &&
                        tacc_val_is_integral(r_result),
                    "cannot perform bitwise op on non-integraltypes");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        result = tacc_val_bor(l_result, r_result);
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        break;
    case EX_BXOR:
        tacc_assert(ASSERT_TODO, 0, "^ consteval");
        return NULL;
    case EX_BNOT:
        tacc_assert(ASSERT_TODO, 0, "~ consteval");
        return NULL;
    case EX_SHL:
        tacc_assert(ASSERT_TODO, 0, "<< consteval");
        return NULL;
    case EX_SHR:
        tacc_assert(ASSERT_TODO, 0, ">> consteval");
        return NULL;
    case EX_AND:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_scalar(l_result),
                    "&& takes a scalar operand");
        if (!tacc_val_is_truthy(l_result)) {
            tacc_val_free(l_result);
            result = tacc_val_from_int(0, sint_ty);
            break;
        }
        tacc_val_free(l_result);
        l_result = NULL;

        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        if (!tacc_val_is_truthy(r_result)) {
            tacc_val_free(r_result);
            result = tacc_val_from_int(0, sint_ty);
            break;
        }
        tacc_val_free(r_result);
        r_result = NULL;

        result = tacc_val_from_int(1, sint_ty);
        break;
    case EX_OR:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_scalar(l_result),
                    "|| takes a scalar operand");
        if (tacc_val_is_truthy(l_result)) {
            tacc_val_free(l_result);
            result = tacc_val_from_int(1, sint_ty);
            break;
        }
        tacc_val_free(l_result);
        l_result = NULL;

        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        if (tacc_val_is_truthy(r_result)) {
            tacc_val_free(r_result);
            result = tacc_val_from_int(1, sint_ty);
            break;
        }
        tacc_val_free(r_result);
        r_result = NULL;

        result = tacc_val_from_int(0, sint_ty);
        break;
    case EX_NOT:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_scalar(l_result),
                    "! takes a scalar operand");
        if (tacc_val_is_truthy(l_result)) {
            tacc_val_free(l_result);
            result = tacc_val_from_int(0, sint_ty);
            break;
        }
        tacc_val_free(l_result);
        result = tacc_val_from_int(1, sint_ty);
        break;
    case EX_EQ:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_TODO,
                    tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    "non-arithmetic eq consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        if (!tacc_val_is_eq(l_result, r_result)) {
            tacc_val_free(l_result);
            tacc_val_free(r_result);
            result = tacc_val_from_int(0, sint_ty);
            break;
        }
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        result = tacc_val_from_int(1, sint_ty);
        break;
    case EX_NE:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_TODO,
                    tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    "non-arithmetic ne consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        if (tacc_val_is_eq(l_result, r_result)) {
            tacc_val_free(l_result);
            tacc_val_free(r_result);
            result = tacc_val_from_int(0, sint_ty);
            break;
        }
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        result = tacc_val_from_int(1, sint_ty);
        break;
    case EX_LE:
        tacc_assert(ASSERT_TODO, 0, "<= consteval");
        return NULL;
    case EX_LT:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_TODO,
                    tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    "non-arithmetic ne consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        if (tacc_val_is_lt(l_result, r_result)) {
            tacc_val_free(l_result);
            tacc_val_free(r_result);
            result = tacc_val_from_int(1, sint_ty);
            break;
        }
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        result = tacc_val_from_int(0, sint_ty);
        break;
    case EX_GE:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    "non-arithmetic >= consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        if (tacc_val_is_ge(l_result, r_result)) {
            tacc_val_free(l_result);
            tacc_val_free(r_result);
            result = tacc_val_from_int(1, sint_ty);
            break;
        }
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        result = tacc_val_from_int(0, sint_ty);
        break;
    case EX_GT:
        l_result = tacc_expr_const_eval(expr->op1, ctx, 1);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx, 1);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    "non-arithmetic > consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        if (tacc_val_is_gt(l_result, r_result)) {
            tacc_val_free(l_result);
            tacc_val_free(r_result);
            result = tacc_val_from_int(1, sint_ty);
            break;
        }
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        result = tacc_val_from_int(0, sint_ty);
        break;
    case EX_ADDROF:
        result = tacc_expr_const_eval(expr->op1, ctx, 0);
        if (result == NULL) {
            return NULL;
        }
        result->type =
            tacc_eval_result_type(expr, result->type, NULL, NULL, ctx);
        break;
    case EX_CAST:
        tacc_assert(ASSERT_TODO, 0, "(_)_ consteval");
        return NULL;
    case EX_SIZEOF:
        ty = tacc_expr_eval_ty(expr, ctx);
        result = tacc_val_new();
        result->type = tacc_get_size_type(ctx->namespaces);
        result->value.int_value = tacc_u64_new();
        tacc_u64_from_u32(result->value.int_value,
                          (uint32_t) tacc_type_size(ty));
        break;
    case EX_SIZEOF_TY:
        ty = tacc_eval_declarator(
            ctx,
            tacc_eval_type(ctx, expr->extra.type->base_type),
            expr->extra.type->type_extension);
        result = tacc_val_new();
        result->type = tacc_get_size_type(ctx->namespaces);
        result->value.int_value = tacc_u64_new();
        tacc_u64_from_u32(result->value.int_value,
                          (uint32_t) tacc_type_size(ty));
        break;
    case EX_SELECT:
        tacc_assert(ASSERT_TODO, 0, "selection consteval");
        return NULL;
    case EX_NAME_OF_FUNC:
        tacc_assert(ASSERT_TODO, 0, "__FUNCTION__ consteval");
        return NULL;

    case EX_ASSI:
    case EX_ADD_ASSI:
    case EX_SUB_ASSI:
    case EX_MUL_ASSI:
    case EX_DIV_ASSI:
    case EX_REM_ASSI:
    case EX_BAND_ASSI:
    case EX_BOR_ASSI:
    case EX_BXOR_ASSI:
    case EX_LSH_ASSI:
    case EX_RSH_ASSI:
    case EX_INCR_PRE:
    case EX_DECR_PRE:
    case EX_INCR_POST:
    case EX_DECR_POST:
    case EX_CALL:
    case EX_COMMA:
    case EX_COMPOUND_LIT:
        /* const-eval fail */
        return NULL;

    case EX_SUBSCRIPT:
    case EX_DEREF:
    case EX_MEMBER:
    case EX_PTR_MEMBER:
        tacc_assert(ASSERT_TODO, 0, "complex lvalues in const-eval");
        return NULL;

    case EX_BUILTIN_VA_START:
    case EX_BUILTIN_VA_ARG:
    case EX_BUILTIN_VA_END:
    case EX_BUILTIN_VA_COPY:
        tacc_assert(ASSERT_DIAG, 0, "cannot const-eval va_* builtins");
        return NULL;
    default:
        tacc_assert(ASSERT_ICE, 0, "bad expression in const-eval");
        return NULL;
    }

    if (!implicit_conversions) {
        return result;
    }
    if (result->type->kind == TYK_LVALUE) {
        result->type = result->type->extra.lvalue->underlying;
        if (result->type->kind != TYK_ARRAY && result->type->kind != TYK_FN) {
            /* do not attempt to dereference the lvalue. const-eval fail. */
            tacc_val_free(result);
            return NULL;
        }
    }
    if (result->type->kind == TYK_ARRAY) {
        tacc_val_convert(
            result,
            tacc_type_to_pointer(ctx->target->pointer_ty,
                                 result->type->extra.array->element_type,
                                 1));
        return result;
    }
    if (result->type->kind == TYK_FN) {
        result->type =
            tacc_type_to_pointer(ctx->target->pointer_ty, result->type, 1);
        return result;
    }
    return result;
}
static void tacc_eval_push_field(struct tacc_struct_union_type *ty,
                                 struct tacc_field *field) {
    size_t alignment;

    alignment = tacc_type_alignment_p2(field->type);
    if (alignment > ty->alignment_p2) {
        ty->alignment_p2 = alignment;
    }

    tacc_field_list_push(ty->fields, field);
}

static struct tacc_struct_union_type *
tacc_eval_struct(struct tacc_eval_context *ctx,
                 struct tacc_struct_decl_list *struct_fields) {
    struct tacc_struct_decl_list_entry *entry;
    struct tacc_struct_declarator_list_entry *declarator_entry;
    struct tacc_struct_union_type *ty;
    struct tacc_field *field;
    struct tacc_type *base_ty;
    struct tacc_type *adjusted_ty;
    struct tacc_val *val;
    size_t i;
    size_t j;
    size_t unit_width;
    size_t bit_offset;
    size_t storage_offset;
    tacc_bool seen_flex_array;

    ty = tacc_struct_union_type_new();
    bit_offset = 0;
    seen_flex_array = 0;
    for (i = 0; i < tacc_struct_decl_list_len(struct_fields); i = i + 1) {
        entry = tacc_struct_decl_list_get(struct_fields, i);
        base_ty = tacc_eval_type(ctx, entry->content->base_type);

        if (tacc_struct_declarator_list_len(entry->content->declarators) == 0) {
            if (base_ty->kind != TYK_STRUCT && base_ty->kind != TYK_UNION) {
                tacc_assert(
                    ASSERT_TODO, 0, "assert empty declaration constraints");
                continue;
            }
            if (base_ty->name_ref != 0) {
                /* not an anonymous member */
                continue;
            }

            bit_offset =
                tacc_align_up(bit_offset, 3 + tacc_type_alignment_p2(base_ty));
            /* C11 anonymous struct member */
            field = tacc_field_new();
            field->type = base_ty;
            field->name = NULL;
            field->offset = bit_offset >> ((unsigned) 3);
            tacc_eval_push_field(ty, field);
            bit_offset = bit_offset + (tacc_type_size(base_ty) << 3);
            continue;
        }

        for (j = 0;
             j < tacc_struct_declarator_list_len(entry->content->declarators);
             j = j + 1) {
            tacc_assert(
                ASSERT_DIAG,
                !seen_flex_array,
                "flexible array member followed by further declarators");

            declarator_entry =
                tacc_struct_declarator_list_get(entry->content->declarators, j);

            if (declarator_entry->content->underlying != NULL) {
                field = tacc_field_new();
                adjusted_ty = tacc_eval_declarator(
                    ctx, base_ty, declarator_entry->content->underlying);
                field->type = adjusted_ty;
                field->name =
                    tacc_get_name(ctx->namespaces,
                                  tacc_declarator_name(
                                      declarator_entry->content->underlying));
            } else {
                field = NULL;
                adjusted_ty = base_ty;
            }

            if (declarator_entry->content->bitfield_size == NULL) {
                bit_offset = tacc_align_up(
                    bit_offset, 3 + tacc_type_alignment_p2(adjusted_ty));
                if (field != NULL) {
                    field->offset = bit_offset >> ((unsigned) 3);
                    tacc_eval_push_field(ty, field);
                }

                if (adjusted_ty->kind == TYK_INCOMPLETE_ARRAY) {
                    /* and yes, the field type remains as incomplete array */
                    seen_flex_array = 1;
                } else {
                    bit_offset =
                        bit_offset + (tacc_type_size(adjusted_ty) << 3);
                }
                continue;
            } else {
                tacc_assert(ASSERT_DIAG,
                            tacc_type_is_integral(adjusted_ty),
                            "bitfield applied to non-integer type");
                unit_width = adjusted_ty->extra.int_repr->bit_width;
                val = tacc_expr_const_eval(
                    declarator_entry->content->bitfield_size, ctx, 1);
                tacc_assert(ASSERT_DIAG,
                            tacc_type_is_integral(val->type),
                            "bitfield width must be integer");
                tacc_assert(ASSERT_DIAG,
                            val->value.int_value->high == 0 &&
                                val->value.int_value->low <= unit_width,
                            "bitfield width out of range");

                if (val->value.int_value->low == 0) {
                    tacc_val_free(val);
                    tacc_assert(
                        ASSERT_DIAG,
                        field == NULL,
                        "cannot have a name on a zero-length bit-field");
                    bit_offset = tacc_align_up(
                        bit_offset,
                        3 + adjusted_ty->extra.int_repr->alignment_p2);
                    /* TODO: raise alignment on ARM */
                    continue;
                }

                if ((bit_offset & (unit_width - 1)) +
                        val->value.int_value->low >
                    unit_width) {
                    bit_offset = tacc_align_up(
                        bit_offset,
                        3 + adjusted_ty->extra.int_repr->alignment_p2);
                }

                storage_offset = tacc_align_down(
                    bit_offset, 3 + adjusted_ty->extra.int_repr->alignment_p2);
                if (field != NULL) {
                    field->is_bitfield = 1;
                    field->offset = storage_offset >> 3;
                    field->bit_offset = bit_offset - storage_offset;
                    field->bit_width = val->value.int_value->low;
                    tacc_eval_push_field(ty, field);
                }
                bit_offset = bit_offset + val->value.int_value->low;
                tacc_val_free(val);
            }
        }
    }
    ty->size = tacc_align_up(bit_offset, ty->alignment_p2 + 3) >> 3;

    return ty;
}

static struct tacc_struct_union_type *
tacc_eval_union(struct tacc_eval_context *ctx,
                struct tacc_struct_decl_list *struct_fields) {
    struct tacc_struct_decl_list_entry *entry;
    struct tacc_struct_declarator_list_entry *declarator_entry;
    struct tacc_struct_union_type *ty;
    struct tacc_field *field;
    struct tacc_type *base_ty;
    struct tacc_type *adjusted_ty;
    size_t i;
    size_t j;

    ty = tacc_struct_union_type_new();
    for (i = 0; i < tacc_struct_decl_list_len(struct_fields); i = i + 1) {
        entry = tacc_struct_decl_list_get(struct_fields, i);
        base_ty = tacc_eval_type(ctx, entry->content->base_type);

        if (tacc_struct_declarator_list_len(entry->content->declarators) == 0) {
            if (base_ty->kind != TYK_STRUCT && base_ty->kind != TYK_UNION) {
                tacc_assert(
                    ASSERT_TODO, 0, "assert empty declaration constraints");
                continue;
            }
            if (base_ty->name_ref != 0) {
                /* not an anonymous member */
                continue;
            }

            /* C11 anonymous struct member */
            field = tacc_field_new();
            field->type = base_ty;
            field->name = NULL;
            field->offset = 0;
            tacc_eval_push_field(ty, field);

            if (ty->size < tacc_type_size(base_ty)) {
                ty->size = tacc_type_size(base_ty);
            }

            continue;
        }

        for (j = 0;
             j < tacc_struct_declarator_list_len(entry->content->declarators);
             j = j + 1) {
            declarator_entry =
                tacc_struct_declarator_list_get(entry->content->declarators, j);
            adjusted_ty = tacc_eval_declarator(
                ctx, base_ty, declarator_entry->content->underlying);
            field = tacc_field_new();
            field->type = adjusted_ty;
            field->name = tacc_get_name(
                ctx->namespaces,
                tacc_declarator_name(declarator_entry->content->underlying));
            field->offset = 0;
            if (ty->size < tacc_type_size(adjusted_ty)) {
                ty->size = tacc_type_size(adjusted_ty);
            }
            if (declarator_entry->content->bitfield_size == NULL) {
                tacc_eval_push_field(ty, field);
                continue;
            } else {
                tacc_assert(ASSERT_TODO, 0, "evaluate bitfields in unions");
            }
        }
    }

    return ty;
}

static struct tacc_type *tacc_eval_enumerators(
    struct tacc_eval_context *ctx, struct tacc_enumerator_list *enumerators) {
    struct tacc_u64 counter;
    size_t i;
    struct tacc_enumerator_list_entry *entry;
    struct tacc_val *val;
    struct tacc_global_object *obj;
    tacc_bool use_negative;

    use_negative = 0;
    tacc_u64_zero(&counter);

    for (i = 0; i < tacc_enumerator_list_len(enumerators); i = i + 1) {
        entry = tacc_enumerator_list_get(enumerators, i);
        obj = tacc_global_object_new();
        obj->is_enumerator = 1;
        obj->name_ref = entry->content->name_ref;

        if (entry->content->value != NULL) {
            val = tacc_expr_const_eval(entry->content->value, ctx, 1);
            tacc_assert(ASSERT_DIAG,
                        tacc_val_is_integral(val),
                        "enumerator must be integer constant");
            if (tacc_val_is_negative(val)) {
                use_negative = 1;
            }
            if (tacc_u64_sgt(val->value.int_value, ctx->target->sint->max)) {
                tacc_assert(
                    ASSERT_DIAG,
                    tacc_u64_sle(val->value.int_value, ctx->target->uint->max),
                    "enumerator value too high");
                fprintf(
                    stderr,
                    "warning: enumerator exceeds range of int; accepting as an extension\n");
            } else {
                tacc_assert(
                    ASSERT_DIAG,
                    tacc_u64_sge(val->value.int_value, ctx->target->sint->min),
                    "enumerator value too low");
            }
            obj->extra.enumerator_value = tacc_u64_new();
            tacc_u64_copy(obj->extra.enumerator_value, val->value.int_value);
            tacc_u64_copy(&counter, val->value.int_value);
            tacc_val_free(val);
        } else {
            tacc_assert(ASSERT_DIAG,
                        counter.low != 0xFFFFFFFF || counter.high != 0xFFFFFFFF,
                        "enumerator overflow when implicitly incrementing");
            obj->extra.enumerator_value = tacc_u64_new();
            tacc_u64_copy(obj->extra.enumerator_value, &counter);
        }
        tacc_u64_add_u32(&counter, &counter, 1);
        tacc_ns_add_global_object(ctx->namespaces, obj);
    }

    if (use_negative) {
        return tacc_get_basic_type(ctx->basic_types, TYK_SINT);
    }
    return tacc_get_basic_type(ctx->basic_types, TYK_UINT);
}

struct tacc_type *tacc_eval_type(struct tacc_eval_context *ctx,
                                 struct tacc_decl_type *type) {
    enum tacc_type_kind base_type;
    uint32_t typespec;
    struct tacc_type *ty;
    struct tacc_type_list_entry *entry;
    tacc_bool is_forward_declare;

    typespec = type->spec_qual_flags &
               ~((uint32_t) TYPEQUAL_CONST | TYPEQUAL_RESTRICT |
                 TYPEQUAL_VOLATILE | TYPESPEC_INLINE);

    switch (typespec) {
    case TYPESPEC_BOOL:
        base_type = TYK_BOOL;
        break;
    case TYPESPEC_CHAR:
        base_type = TYK_CHAR;
        break;
    case /* TYPESPEC_UNSIGNED | TYPESPEC_CHAR */ 0x9:
        base_type = TYK_UCHAR;
        break;
    case /* TYPESPEC_SIGNED | TYPESPEC_CHAR */ 0xa:
        base_type = TYK_SCHAR;
        break;
    case TYPESPEC_SHORT:
    case /* TYPESPEC_SHORT | TYPESPEC_INT */ 0x30:
    case /* TYPESPEC_SHORT | TYPESPEC_SIGNED */ 0x12:
    case /* TYPESPEC_SHORT | TYPESPEC_INT | TYPESPEC_SIGNED */ 0x32:
        base_type = TYK_SSHORT;
        break;
    case /* TYPESPEC_SHORT | TYPESPEC_UNSIGNED | TYPESPEC_INT */ 0x31:
    case /* TYPESPEC_SHORT | TYPESPEC_UNSIGNED */ 0x11:
        base_type = TYK_USHORT;
        break;
    case 0:
    case TYPESPEC_INT:
    case TYPESPEC_SIGNED:
    case /* TYPESPEC_INT | TYPESPEC_SIGNED */ 0x22:
        base_type = TYK_SINT;
        break;
    case TYPESPEC_UNSIGNED:
    case /* TYPESPEC_INT | TYPESPEC_UNSIGNED */ 0x21:
        base_type = TYK_UINT;
        break;
    case TYPESPEC_LONG:
    case /* TYPESPEC_LONG | TYPESPEC_SIGNED */ 0x42:
    case /* TYPESPEC_LONG | TYPESPEC_INT */ 0x60:
    case /* TYPESPEC_LONG | TYPESPEC_INT | TYPESPEC_SIGNED */ 0x62:
        base_type = TYK_SLONG;
        break;
    case /* TYPESPEC_LONG | TYPESPEC_UNSIGNED */ 0x41:
    case /* TYPESPEC_LONG | TYPESPEC_UNSIGNED | TYPESPEC_INT */ 0x61:
        base_type = TYK_ULONG;
        break;
    case TYPESPEC_LONG_2:
    case /* TYPESPEC_LONG_2 | TYPESPEC_SIGNED */ 0x82:
    case /* TYPESPEC_LONG_2 | TYPESPEC_INT */ 0xa0:
    case /* TYPESPEC_LONG_2 | TYPESPEC_INT | TYPESPEC_SIGNED */ 0xa2:
        base_type = TYK_SLONGLONG;
        break;
    case /* TYPESPEC_LONG_2 | TYPESPEC_UNSIGNED */ 0x81:
    case /* TYPESPEC_LONG_2 | TYPESPEC_INT | TYPESPEC_UNSIGNED */ 0xa1:
        base_type = TYK_ULONGLONG;
        break;
    case TYPESPEC_DOUBLE:
        base_type = TYK_DOUBLE;
        break;
    case /* TYPESPEC_LONG | TYPESPEC_DOUBLE */ 0x240:
        base_type = TYK_LONGDOUBLE;
        break;
    case TYPESPEC_FLOAT:
        base_type = TYK_FLOAT;
        break;
    case TYPESPEC_VOID:
        base_type = TYK_VOID;
        break;
    case TYPESPEC_ENUM:
        base_type = TYK_ENUM;
        if (type->extra.enumerators == NULL) {
            tacc_assert(ASSERT_DIAG,
                        type->name_ref != 0,
                        "anonymous unspecified enumeration");
            ty = tacc_ns_get_named_type(ctx->namespaces, type->name_ref);
            tacc_assert(ASSERT_DIAG,
                        ty != NULL,
                        "forward declaration of enum %s",
                        tacc_dynstring_as_str(
                            tacc_get_name(ctx->namespaces, type->name_ref)));
        } else {
            ty = tacc_type_new();
            ty->kind = TYK_ENUM;
            ty->extra.enumeration = tacc_enumeration_type_new();
            ty->extra.enumeration->underlying_type =
                tacc_eval_enumerators(ctx, type->extra.enumerators);
            if (type->name_ref != 0) {
                ty->name_ref = type->name_ref;
                ty = tacc_ns_add_new_named_type_or_bind(ctx->namespaces, ty);
            } else {
                tacc_type_list_push(ctx->namespaces->anonymous_types, ty);
            }
        }
        return ty->extra.enumeration->underlying_type;
    case TYPESPEC_STRUCT:
    case TYPESPEC_UNION:
        if (typespec == TYPESPEC_STRUCT) {
            base_type = TYK_STRUCT;
        } else {
            base_type = TYK_UNION;
        }
        if (type->extra.struct_fields == NULL) {
            tacc_assert(ASSERT_DIAG,
                        type->name_ref != 0,
                        "anonymous unspecified struct/union");
            ty = tacc_ns_get_named_type_or_forwdecl(ctx->namespaces,
                                                    type->name_ref,
                                                    base_type,
                                                    &is_forward_declare);
            if (is_forward_declare) {
                ty->extra.structure = NULL;
            }
        } else {
            ty = tacc_type_new();
            ty->kind = base_type;
            if (typespec == TYPESPEC_STRUCT) {
                ty->extra.structure =
                    tacc_eval_struct(ctx, type->extra.struct_fields);
            } else {
                ty->extra.structure =
                    tacc_eval_union(ctx, type->extra.struct_fields);
            }
            if (type->name_ref != 0) {
                ty->name_ref = type->name_ref;
                /*
                 * May result in merge of past forward-declaration,
                 * returning the tacc_type from that forward-declaration.
                 */
                ty = tacc_ns_add_new_named_type_or_bind(ctx->namespaces, ty);
            } else {
                tacc_type_list_push(ctx->namespaces->anonymous_types, ty);
            }
        }
        return ty;
    case TYPESPEC_TYPEDEF:
        ty = tacc_ns_get_typedef(ctx->namespaces, type->name_ref);
        tacc_assert(ASSERT_DIAG,
                    ty != NULL,
                    "non-existent typedef: %s",
                    tacc_dynstring_as_str(
                        tacc_get_name(ctx->namespaces, type->name_ref)));
        return ty;
    case TYPESPEC_BUILTIN:
        ty =
            tacc_ns_get_builtin_type(ctx->namespaces, type->extra.builtin_type);
        return ty;
    default:
        tacc_assert(ASSERT_ICE, 0, "type unsupported as of now");
        return NULL;
    }

    entry = tacc_type_list_get(ctx->basic_types, base_type);
    ty = entry->content;

    return ty;
}

static void
tacc_eval_adjusted_function(struct tacc_eval_context *ctx,
                            struct tacc_function_type *ty,
                            struct tacc_function_declarator *declarator) {
    size_t i;
    struct tacc_function_param_list_entry *entry;
    struct tacc_type *param_type;

    ty->is_vararg = 0;

    switch (declarator->param_list_kind) {
    case FUNCPARAM_LIST_VARARG:
        ty->is_vararg = 1;
        tacc_assert(
            ASSERT_DIAG,
            tacc_function_param_list_len(declarator->param_list.modern_params) >
                0,
            "function with ... in parameter list without other parameters");
        /* fallthrough */
    case FUNCPARAM_LIST:
        ty->param_types = tacc_type_list_new();
        for (i = 0; i < tacc_function_param_list_len(
                            declarator->param_list.modern_params);
             i = i + 1) {
            entry = tacc_function_param_list_get(
                declarator->param_list.modern_params, i);
            param_type = tacc_eval_type(ctx, entry->content->base_type);
            param_type =
                tacc_eval_declarator(ctx, param_type, entry->content->decl);
            param_type = tacc_type_normalize_function_param(
                ctx->target->pointer_ty, param_type);
            tacc_type_list_push(ty->param_types, param_type);
        }
        break;
    case FUNCPARAM_VOID:
        /* function specified to take no parameters */
        ty->param_types = tacc_type_list_new();
        break;
    case FUNCPARAM_EMPTY_LIST:
        /* function type declarator with unspecified parameter types */
        ty->param_types = NULL;
        break;
    case FUNCPARAM_OLD_STYLE_LIST:
        ty->param_types = NULL;
        break;
    }
}

struct tacc_type *tacc_eval_declarator(struct tacc_eval_context *ctx,
                                       struct tacc_type *base_type,
                                       struct tacc_declarator *declarator) {
    struct tacc_declarator *curr_declarator;
    struct tacc_type *curr_type;
    struct tacc_type *sub_type;
    struct tacc_val *dimension;

    curr_declarator = declarator;
    curr_type = base_type;

    while (1) {
        if (curr_declarator->kind == DECLARATOR_PLAIN ||
            curr_declarator->kind == DECLARATOR_ABSTRACT) {
            return tacc_type_to_pointer(ctx->target->pointer_ty,
                                        curr_type,
                                        curr_declarator->indirection_level);
        }
        if (curr_declarator->kind == DECLARATOR_SUB) {
            curr_type =
                tacc_type_to_pointer(ctx->target->pointer_ty,
                                     curr_type,
                                     curr_declarator->indirection_level);
            curr_declarator = curr_declarator->extra.sub_declarator;
            continue;
        }
        if (curr_declarator->kind == DECLARATOR_ARRAY) {
            sub_type = tacc_type_to_pointer(ctx->target->pointer_ty,
                                            curr_type,
                                            curr_declarator->indirection_level);
            curr_type = tacc_type_new();
            curr_type->extra.array = tacc_array_type_new();
            curr_type->extra.array->element_type = sub_type;
            if (curr_declarator->extra.arr_decl->array_dim_kind ==
                ARRAYDIM_UNSPECIFIED) {
                curr_type->kind = TYK_INCOMPLETE_ARRAY;
            } else if (curr_declarator->extra.arr_decl->array_dim_kind ==
                       ARRAYDIM_UNSPECIFIED_VLA) {
                curr_type->kind = TYK_DECAYING_VLA;
            } else {
                dimension = tacc_expr_const_eval(
                    curr_declarator->extra.arr_decl->dim_expr, ctx, 1);
                if (dimension != NULL) {
                    curr_type->kind = TYK_ARRAY;
                    tacc_assert(ASSERT_DIAG,
                                tacc_val_is_integral(dimension),
                                "array dimension must be an integer");
                    tacc_assert(ASSERT_DIAG,
                                !tacc_val_is_negative(dimension),
                                "array dimension must be nonnegative");
                    tacc_val_convert(
                        dimension,
                        tacc_get_basic_type(ctx->basic_types, TYK_UINT));
                    curr_type->extra.array->dimension =
                        tacc_u64_clone(dimension->value.int_value);
                    tacc_val_free(dimension);
                } else {
                    curr_type->kind = TYK_VLA;
                    curr_type->extra.vla_size_expr =
                        curr_declarator->extra.arr_decl->dim_expr;
                }
            }
            tacc_type_list_push(sub_type->derived_types, curr_type);
            curr_declarator = curr_declarator->extra.arr_decl->sub_declarator;
            continue;
        }
        /* function declarator */
        sub_type = tacc_type_to_pointer(ctx->target->pointer_ty,
                                        curr_type,
                                        curr_declarator->indirection_level);
        curr_type = tacc_type_new();
        curr_type->kind = TYK_FN;
        tacc_type_list_push(sub_type->derived_types, curr_type);
        curr_type->extra.function = tacc_function_type_new();
        curr_type->extra.function->return_type = sub_type;
        tacc_eval_adjusted_function(
            ctx, curr_type->extra.function, curr_declarator->extra.func_decl);
        curr_declarator = curr_declarator->extra.func_decl->sub_declarator;
    }
}
