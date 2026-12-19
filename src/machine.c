#include "machine.h"
#include "global_object.h"
#include "soft_u64.h"
#include "type.h"
#include <string.h>

struct tacc_val *tacc_val_new(void) {
    struct tacc_val *val;

    val = tacc_malloc(sizeof(struct tacc_val));
    val->type = NULL;

    return val;
}

struct tacc_val *tacc_val_clone(struct tacc_val *orig_val) {
    struct tacc_val *val;

    val = tacc_malloc(sizeof(struct tacc_val));
    val->type = orig_val->type;

    if (tacc_val_is_integral(orig_val)) {
        val->value.int_value = tacc_u64_clone(orig_val->value.int_value);
    } else {
        tacc_assert(ASSERT_TODO, 0, "non-integral vals");
    }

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
    struct tacc_string *str_literal;

    if (into->kind == TYK_ARRAY) {
        tacc_assert(ASSERT_DIAG,
                    val->type->kind == TYK_ARRAY,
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
                    val->type->kind == TYK_ARRAY,
                    "converting non-array/non-pointer to pointer in consteval");
        tacc_assert(
            ASSERT_ICE,
            tacc_type_is_character(val->type->extra.array->element_type),
            "converting non-string literal array to pointer in consteval");

        str_literal = val->value.string_literal;
        val->value.ptr_value = tacc_ptr_val_new();
        val->value.ptr_value->is_string_literal = 1;
        val->value.ptr_value->str = str_literal;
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
                "non-integral const-eval +");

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
                "non-integral const-eval +");

    result = tacc_val_new();
    result->value.int_value = tacc_u64_new();
    result->type = a->type;

    tacc_u64_mul(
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
    if (ptr_val->str != NULL && !ptr_val->is_string_literal) {
        tacc_dynstring_free(ptr_val->str);
    }
    tacc_free(ptr_val->offset);
    tacc_free(ptr_val);
}

void tacc_val_free(struct tacc_val *val) {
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
    ptr_val->is_string_literal = 0;
    ptr_val->str = NULL;
    ptr_val->offset = tacc_u64_new();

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

struct tacc_val *tacc_expr_const_eval(struct tacc_expr *expr,
                                      struct tacc_eval_context *ctx) {
    struct tacc_val *l_result;
    struct tacc_val *r_result;
    struct tacc_val *result;
    struct tacc_global_object_map_entry *obj_entry;
    struct tacc_type *sint_ty;

    sint_ty = tacc_get_basic_type(ctx->basic_types, TYK_SINT);

    switch (expr->kind) {
    case EX_UNINIT:
        tacc_assert(ASSERT_ICE, 0, "invalid uninitialized expr");
        break;
    case EX_INT_LIT:
        return tacc_int_literal_eval(
            expr->extra.int_literal, ctx->target, ctx->basic_types);
    case EX_CHAR_LIT:
        l_result = tacc_val_new();
        if (expr->extra.char_literal->is_wide &&
            ctx->target->cchar->is_signed) {
            l_result->type = tacc_get_basic_type(ctx->basic_types, TYK_UINT);
        } else {
            l_result->type = sint_ty;
        }
        l_result->value.int_value =
            tacc_u64_clone(expr->extra.char_literal->number);
        return l_result;
    case EX_FLOAT_LIT:
        tacc_assert(ASSERT_TODO, 0, "float-literal consteval");
        break;
    case EX_STRING_LIT:
        l_result = tacc_val_new();
        l_result->type = tacc_type_to_array(
            tacc_get_basic_type(ctx->basic_types, TYK_CHAR),
            (uint32_t) (tacc_dynstring_len(expr->extra.string_literal)));
        l_result->value.string_literal =
            tacc_dynstring_clone(expr->extra.string_literal);

        return l_result;
    case EX_IDENT:
        if (ctx->global_objects == NULL) {
            break;
        }
        obj_entry = tacc_global_object_map_get(ctx->global_objects,
                                               expr->extra.name_ref);
        if (obj_entry == NULL) {
            break;
        }
        if (!obj_entry->content->is_enumerator) {
            break;
        }
        l_result = tacc_val_new();
        l_result->type = sint_ty;
        l_result->value.int_value = tacc_u64_new();
        tacc_u64_copy(l_result->value.int_value,
                      obj_entry->content->extra.enumerator_value);
        return l_result;
    case EX_ADD:
        l_result = tacc_expr_const_eval(expr->op1, ctx);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    ASSERT_TODO,
                    "non-arithmetic eq consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        result = tacc_val_add(l_result, r_result);
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        return result;
    case EX_SUB:
        l_result = tacc_expr_const_eval(expr->op1, ctx);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    ASSERT_TODO,
                    "non-arithmetic eq consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        result = tacc_val_sub(l_result, r_result);
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        return result;
    case EX_MUL:
        l_result = tacc_expr_const_eval(expr->op1, ctx);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    ASSERT_TODO,
                    "non-arithmetic eq consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        result = tacc_val_mul(l_result, r_result);
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        return result;
    case EX_DIV:
        tacc_assert(ASSERT_TODO, 0, "div consteval");
        break;
    case EX_REM:
        tacc_assert(ASSERT_TODO, 0, "rem consteval");
        break;
    case EX_POS:
        tacc_assert(ASSERT_TODO, 0, "pos consteval");
        break;
    case EX_NEG:
        tacc_assert(ASSERT_TODO, 0, "neg consteval");
        break;
    case EX_BAND:
        tacc_assert(ASSERT_TODO, 0, "& consteval");
        break;
    case EX_BOR:
        tacc_assert(ASSERT_TODO, 0, "| consteval");
        break;
    case EX_BXOR:
        tacc_assert(ASSERT_TODO, 0, "^ consteval");
        break;
    case EX_BNOT:
        tacc_assert(ASSERT_TODO, 0, "~ consteval");
        break;
    case EX_SHL:
        tacc_assert(ASSERT_TODO, 0, "<< consteval");
        break;
    case EX_SHR:
        tacc_assert(ASSERT_TODO, 0, ">> consteval");
        break;
    case EX_AND:
        l_result = tacc_expr_const_eval(expr->op1, ctx);
        if (l_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_scalar(l_result),
                    "&& takes a scalar operand");
        if (!tacc_val_is_truthy(l_result)) {
            tacc_val_free(l_result);
            return tacc_val_from_int(0, sint_ty);
        }
        tacc_val_free(l_result);
        l_result = NULL;

        r_result = tacc_expr_const_eval(expr->op2, ctx);
        if (r_result == NULL) {
            return NULL;
        }
        if (!tacc_val_is_truthy(r_result)) {
            tacc_val_free(r_result);
            return tacc_val_from_int(0, sint_ty);
        }
        tacc_val_free(r_result);
        r_result = NULL;

        return tacc_val_from_int(1, sint_ty);
    case EX_OR:
        l_result = tacc_expr_const_eval(expr->op1, ctx);
        if (l_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_scalar(l_result),
                    "|| takes a scalar operand");
        if (tacc_val_is_truthy(l_result)) {
            tacc_val_free(l_result);
            return tacc_val_from_int(1, sint_ty);
        }
        tacc_val_free(l_result);
        l_result = NULL;

        r_result = tacc_expr_const_eval(expr->op2, ctx);
        if (r_result == NULL) {
            return NULL;
        }
        if (tacc_val_is_truthy(r_result)) {
            tacc_val_free(r_result);
            return tacc_val_from_int(1, sint_ty);
        }
        tacc_val_free(r_result);
        r_result = NULL;

        return tacc_val_from_int(0, sint_ty);
    case EX_NOT:
        l_result = tacc_expr_const_eval(expr->op1, ctx);
        if (l_result == NULL) {
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_val_is_scalar(l_result),
                    "! takes a scalar operand");
        if (tacc_val_is_truthy(l_result)) {
            tacc_val_free(l_result);
            return tacc_val_from_int(0, sint_ty);
        }
        tacc_val_free(l_result);
        return tacc_val_from_int(1, sint_ty);
    case EX_EQ:
        l_result = tacc_expr_const_eval(expr->op1, ctx);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    ASSERT_TODO,
                    "non-arithmetic eq consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        if (!tacc_val_is_eq(l_result, r_result)) {
            tacc_val_free(l_result);
            tacc_val_free(r_result);
            return tacc_val_from_int(0, sint_ty);
        }
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        return tacc_val_from_int(1, sint_ty);
    case EX_NE:
        l_result = tacc_expr_const_eval(expr->op1, ctx);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    ASSERT_TODO,
                    "non-arithmetic ne consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        if (tacc_val_is_eq(l_result, r_result)) {
            tacc_val_free(l_result);
            tacc_val_free(r_result);
            return tacc_val_from_int(0, sint_ty);
        }
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        return tacc_val_from_int(1, sint_ty);
    case EX_LE:
        tacc_assert(ASSERT_TODO, 0, "<= consteval");
        break;
    case EX_LT:
        l_result = tacc_expr_const_eval(expr->op1, ctx);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    ASSERT_TODO,
                    "non-arithmetic ne consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        if (tacc_val_is_lt(l_result, r_result)) {
            tacc_val_free(l_result);
            tacc_val_free(r_result);
            return tacc_val_from_int(1, sint_ty);
        }
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        return tacc_val_from_int(0, sint_ty);
    case EX_GE:
        l_result = tacc_expr_const_eval(expr->op1, ctx);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    ASSERT_DIAG,
                    "non-arithmetic >= consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        if (tacc_val_is_ge(l_result, r_result)) {
            tacc_val_free(l_result);
            tacc_val_free(r_result);
            return tacc_val_from_int(1, sint_ty);
        }
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        return tacc_val_from_int(0, sint_ty);
    case EX_GT:
        l_result = tacc_expr_const_eval(expr->op1, ctx);
        if (l_result == NULL) {
            return NULL;
        }
        r_result = tacc_expr_const_eval(expr->op2, ctx);
        if (r_result == NULL) {
            return NULL;
        }
        tacc_assert(tacc_val_is_arithmetic(l_result) &&
                        tacc_val_is_arithmetic(r_result),
                    ASSERT_DIAG,
                    "non-arithmetic > consteval");
        tacc_val_usual_arithmetic_conversions(
            l_result, r_result, ctx->basic_types);
        if (tacc_val_is_gt(l_result, r_result)) {
            tacc_val_free(l_result);
            tacc_val_free(r_result);
            return tacc_val_from_int(1, sint_ty);
        }
        tacc_val_free(l_result);
        tacc_val_free(r_result);
        return tacc_val_from_int(0, sint_ty);
    case EX_ADDROF:
        tacc_assert(ASSERT_TODO, 0, "ampersand consteval");
        break;
    case EX_CAST:
        tacc_assert(ASSERT_TODO, 0, "(_)_ consteval");
        break;
    case EX_SIZEOF:
        tacc_assert(ASSERT_TODO, 0, "sizeof _ consteval");
        break;
    case EX_SIZEOF_TY:
        tacc_assert(ASSERT_TODO, 0, "sizeof(_ty) consteval");
        break;
    case EX_SELECT:
        tacc_assert(ASSERT_TODO, 0, "selection consteval");
        break;
    case EX_NAME_OF_FUNC:
        tacc_assert(ASSERT_TODO, 0, "__FUNCTION__ consteval");
        break;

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
    case EX_SUBSCRIPT:
    case EX_DEREF:
    case EX_MEMBER:
    case EX_PTR_MEMBER:
    case EX_COMPOUND_LIT:
        /* const-eval fail */
        break;
    case EX_BUILTIN_VA_START:
    case EX_BUILTIN_VA_ARG:
    case EX_BUILTIN_VA_END:
    case EX_BUILTIN_VA_COPY:
        tacc_assert(ASSERT_DIAG, 0, "cannot const-eval va_* builtins");
        break;
    }
    return NULL;
}
