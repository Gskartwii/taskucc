#include "codegen.h"
#include "call_itf.h"
#include "compile.h"
#include "decl.h"
#include "dynstring.h"
#include "expr.h"
#include "global_object.h"
#include "initializer.h"
#include "machine.h"
#include "namespaces.h"
#include "soft_u64.h"
#include "statement.h"
#include "target/call_itf.h"
#include "target/codegen.h"
#include "type.h"
#include "util.h"

MK_DYNARRAY_OVER(tacc_slot_list,
                 tacc_slot_list_entry,
                 struct tacc_slot *,
                 tacc_slot_list_new,
                 tacc_slot_list_init,
                 tacc_slot_list_get,
                 tacc_slot_list_push,
                 tacc_slot_list_pop,
                 tacc_slot_list_len,
                 tacc_slot_free,
                 tacc_slot_list_free)

MK_DYNHASH_OVER_U32(tacc_local_var_map,
                    name_ref,
                    tacc_local_var_map_entry,
                    struct tacc_local_var *,
                    tacc_local_var_map_new,
                    tacc_local_var_map_init,
                    tacc_local_var_map_get,
                    tacc_local_var_map_insert,
                    tacc_local_var_map_fill_count,
                    tacc_local_var_free,
                    tacc_local_var_map_free)

static void tacc_label_free(int label) { TACC_UNUSED(label); }

MK_DYNARRAY_OVER(tacc_label_list,
                 tacc_label_list_entry,
                 int,
                 tacc_label_list_new,
                 tacc_label_list_init,
                 tacc_label_list_get,
                 tacc_label_list_push,
                 tacc_label_list_pop,
                 tacc_label_list_len,
                 tacc_label_free,
                 tacc_label_list_free)

static void tacc_cg_switch_case_free(struct tacc_cg_switch_case *sw_case) {
    tacc_val_free(sw_case->discriminator);
    tacc_free(sw_case);
}

MK_DYNARRAY_OVER(tacc_cg_switch_case_list,
                 tacc_cg_switch_case_list_entry,
                 struct tacc_cg_switch_case *,
                 tacc_cg_switch_case_list_new,
                 tacc_cg_switch_case_list_init,
                 tacc_cg_switch_case_list_get,
                 tacc_cg_switch_case_list_push,
                 tacc_cg_switch_case_list_pop,
                 tacc_cg_switch_case_list_len,
                 tacc_cg_switch_case_free,
                 tacc_cg_switch_case_list_free)

static void tacc_cg_switch_free(struct tacc_cg_switch *cg_switch) {
    tacc_cg_switch_case_list_free(cg_switch->cases);
    tacc_free(cg_switch->cases);
    tacc_free(cg_switch);
}

MK_DYNARRAY_OVER(tacc_cg_switch_list,
                 tacc_cg_switch_list_entry,
                 struct tacc_cg_switch *,
                 tacc_cg_switch_list_new,
                 tacc_cg_switch_list_init,
                 tacc_cg_switch_list_get,
                 tacc_cg_switch_list_push,
                 tacc_cg_switch_list_pop,
                 tacc_cg_switch_list_len,
                 tacc_cg_switch_free,
                 tacc_cg_switch_list_free)

void tacc_cg_output(struct tacc_cg_state *state, char *fmt, ...) {
    va_list va;

    va_start(va, fmt);
    if (state->in_prelude) {
        tacc_dynstring_vprintf(state->prelude_buffer, fmt, va);
    } else {
        tacc_dynstring_vprintf(state->code_buffer, fmt, va);
    }
    va_end(va);
}

void tacc_cg_enter_prelude(struct tacc_cg_state *state) {
    state->in_prelude = 1;
}

void tacc_cg_leave_prelude(struct tacc_cg_state *state) {
    state->in_prelude = 0;
}

struct tacc_cg_state *tacc_cg_state_new(struct tacc_compiler *compiler) {
    struct tacc_cg_state *state;

    state = tacc_malloc(sizeof(struct tacc_cg_state));
    state->target_state = tacc_target_cg_state_new();
    state->compiler = compiler;
    state->code_buffer = tacc_dynstring_new();
    state->prelude_buffer = tacc_dynstring_new();
    state->stack = tacc_slot_list_new();
    state->param_names = tacc_ident_list_new();
    state->continue_stack = tacc_label_list_new();
    state->break_stack = tacc_label_list_new();
    state->switch_stack = tacc_cg_switch_list_new();
    state->locals = tacc_local_var_map_new(0x100);
    state->stack_alloc_high_water_mark = 0;
    state->scratch_allocation_size = 0;
    state->persistent_alloc_size = 0;
    state->func_type = NULL;
    state->label_counter = 0;
    state->in_prelude = 0;

    state->eval_ctx = tacc_malloc(sizeof(struct tacc_eval_context));
    state->eval_ctx->basic_types = state->compiler->namespaces->basic_types;
    state->eval_ctx->namespaces = state->compiler->namespaces;
    state->eval_ctx->target = state->compiler->target;
    state->eval_ctx->local_objects = tacc_global_object_map_new(0x100);

    return state;
}

static struct tacc_local_var *tacc_cg_add_variable(struct tacc_cg_state *state,
                                                   struct tacc_type *ty,
                                                   uint32_t name_ref,
                                                   int stack_offset) {
    struct tacc_local_var *var;
    struct tacc_global_object *local_obj;

    var = tacc_local_var_new();
    var->name_ref = name_ref;
    var->offset = stack_offset;
    var->ty = ty;
    tacc_local_var_map_insert(state->locals, var);

    local_obj = tacc_global_object_new();
    local_obj->name_ref = name_ref;
    local_obj->is_enumerator = 0;
    local_obj->seen_definition = 1;
    local_obj->extra.obj_type = ty;
    tacc_global_object_map_insert(state->eval_ctx->local_objects, local_obj);

    return var;
}

static struct tacc_local_var *tacc_cg_resolve_local(struct tacc_cg_state *state,
                                                    uint32_t name_ref) {
    struct tacc_local_var_map_entry *entry;

    entry = tacc_local_var_map_get(state->locals, name_ref);
    if (entry == NULL) {
        return NULL;
    }
    return entry->content;
}

void tacc_cg_deref(struct tacc_cg_state *state) {
    struct tacc_slot *slot;
    struct tacc_type *pointed_ty;

    slot = tacc_cg_get_top(state);
    tacc_assert(ASSERT_DIAG,
                slot->ty->kind == TYK_PTR,
                "attempt to dereference non-pointer");
    pointed_ty = slot->ty->extra.pointer.pointee;
    if (tacc_type_is_integral(pointed_ty) || pointed_ty->kind == TYK_PTR) {
        tacc_target_cg_deref_int(state, pointed_ty);
    } else if (tacc_type_is_floating(pointed_ty)) {
        tacc_target_cg_deref_float(state, pointed_ty);
    } else {
        tacc_target_cg_deref_into_scratch(state, pointed_ty);
    }
}

struct tacc_type *tacc_cg_basic_type(struct tacc_cg_state *state,
                                     enum tacc_type_kind kind) {
    return tacc_get_basic_type(state->compiler->namespaces->basic_types, kind);
}

struct tacc_string *tacc_cg_get_name(struct tacc_cg_state *state,
                                     uint32_t name_ref) {
    return tacc_get_name(state->compiler->namespaces, name_ref);
}

static struct tacc_type *
tacc_cg_usual_arithmetic_conversions(struct tacc_cg_state *state) {
    struct tacc_type *top_type;
    struct tacc_type *over_type;
    struct tacc_type *output_type;
    enum tacc_type_kind output_type_kind;
    enum tacc_conversion_kind conversion_kind;

    top_type = tacc_cg_top_type(state);
    over_type = tacc_cg_over_type(state);
    output_type_kind = tacc_type_usual_arithmetic_conversions(
        &conversion_kind,
        over_type,
        top_type,
        state->compiler->namespaces->basic_types);
    output_type = tacc_cg_basic_type(state, output_type_kind);
    if (conversion_kind == CONV_BOTH || conversion_kind == CONV_LEFT) {
        tacc_cg_swap(state);
        tacc_cg_convert_top(state, output_type);
        tacc_cg_swap(state);
    }
    if (conversion_kind == CONV_BOTH || conversion_kind == CONV_RIGHT) {
        tacc_cg_convert_top(state, output_type);
    }
    return output_type;
}

void tacc_cg_const_sint(struct tacc_cg_state *state, int32_t val) {
    struct tacc_val *v_val;

    v_val = tacc_val_new();
    v_val->type = tacc_cg_basic_type(state, TYK_SINT);
    v_val->value.int_value = tacc_u64_new();
    tacc_u64_from_i32(v_val->value.int_value, val);

    tacc_target_cg_int(state, v_val);
    tacc_val_free(v_val);
}

static void tacc_cg_sizeof(struct tacc_cg_state *state, struct tacc_type *ty) {
    tacc_cg_const_sint(state, (int) tacc_type_size(ty));
    tacc_cg_convert_top(state, tacc_get_size_type(state->compiler->namespaces));
}

static struct tacc_type *tacc_cg_int_promote(struct tacc_cg_state *state) {
    struct tacc_type *type;

    type = tacc_cg_top_type(state);
    if (tacc_type_kind_needs_promotions(type->kind)) {
        type = tacc_cg_basic_type(state, TYK_SINT);
        tacc_cg_convert_top(state, type);
    }
    return type;
}

static enum tacc_expr_kind
tacc_cg_normalize_binop(enum tacc_expr_kind assi_binop) {
    switch (assi_binop) {
    case EX_ADD:
    case EX_SUB:
    case EX_MUL:
    case EX_DIV:
    case EX_REM:
    case EX_SHL:
    case EX_SHR:
    case EX_BAND:
    case EX_BOR:
    case EX_BXOR:
    case EX_EQ:
    case EX_NE:
    case EX_LT:
    case EX_LE:
    case EX_GT:
    case EX_GE:
        return assi_binop;
    case EX_ADD_ASSI:
    case EX_INCR_POST:
    case EX_INCR_PRE:
    case EX_SUBSCRIPT:
        return EX_ADD;
    case EX_SUB_ASSI:
    case EX_DECR_POST:
    case EX_DECR_PRE:
        return EX_SUB;
    case EX_MUL_ASSI:
        return EX_MUL;
    case EX_DIV_ASSI:
        return EX_DIV;
    case EX_REM_ASSI:
        return EX_REM;
    case EX_BAND_ASSI:
        return EX_BAND;
    case EX_BOR_ASSI:
        return EX_BOR;
    case EX_BXOR_ASSI:
        return EX_BXOR;
    case EX_LSH_ASSI:
        return EX_SHL;
    case EX_RSH_ASSI:
        return EX_SHR;
    default:
        tacc_assert(ASSERT_ICE, 0, "this is not an assignment binop");
    }
}

static void tacc_cg_binop(struct tacc_cg_state *state,
                          enum tacc_expr_kind in_kind,
                          struct tacc_type *output_type) {
    struct tacc_type *top_type;
    struct tacc_type *over_type;
    enum tacc_expr_kind kind;
    tacc_bool needs_size_fixup;

    top_type = tacc_cg_top_type(state);
    over_type = tacc_cg_over_type(state);

    kind = tacc_cg_normalize_binop(in_kind);
    needs_size_fixup = 0;

    switch (kind) {
    case EX_ADD:
        if (tacc_type_is_arithmetic(over_type) &&
            tacc_type_is_arithmetic(top_type)) {
            tacc_cg_usual_arithmetic_conversions(state);
        } else if (top_type->kind == TYK_PTR &&
                   tacc_type_is_integral(over_type)) {
            tacc_cg_swap(state);
            tacc_cg_sizeof(state, top_type->extra.pointer.pointee);
            tacc_cg_usual_arithmetic_conversions(state);
            tacc_target_cg_binop(
                state, EX_MUL, tacc_get_size_type(state->compiler->namespaces));
        } else {
            tacc_cg_sizeof(state, over_type->extra.pointer.pointee);
            tacc_cg_usual_arithmetic_conversions(state);
            tacc_target_cg_binop(
                state, EX_MUL, tacc_get_size_type(state->compiler->namespaces));
        }
        break;
    case EX_SUB:
        if (over_type->kind == TYK_PTR && top_type->kind == TYK_PTR) {
            needs_size_fixup = 1;
        } else if (over_type->kind == TYK_PTR && top_type->kind != TYK_PTR) {
            tacc_cg_sizeof(state, over_type->extra.pointer.pointee);
            tacc_cg_usual_arithmetic_conversions(state);
            tacc_target_cg_binop(
                state, EX_MUL, tacc_get_size_type(state->compiler->namespaces));
            tacc_cg_convert_top(
                state, tacc_get_ptrdiff_type(state->compiler->namespaces));
        } else if (tacc_type_is_arithmetic(over_type) &&
                   tacc_type_is_arithmetic(top_type)) {
            tacc_cg_usual_arithmetic_conversions(state);
        }
        break;
    case EX_MUL:
    case EX_DIV:
    case EX_REM:
    case EX_BAND:
    case EX_BOR:
    case EX_BXOR:
        tacc_cg_usual_arithmetic_conversions(state);
        break;
    case EX_SHL:
    case EX_SHR:
        tacc_cg_swap(state);
        tacc_cg_int_promote(state);
        tacc_cg_swap(state);
        tacc_cg_int_promote(state);
        break;
    case EX_EQ:
    case EX_NE:
        /*
         * more lenient than C99: permit comparison with any integer
         * constant and not just a null pointer constant.
         * TODO: actually check for null pointer constant, but that's
         * hard...
         */
        if (tacc_type_is_arithmetic(top_type) &&
            tacc_type_is_arithmetic(over_type)) {
            tacc_cg_usual_arithmetic_conversions(state);
        } else if (tacc_type_is_integral(top_type) &&
                   over_type->kind == TYK_PTR) {
            tacc_cg_convert_top(
                state, tacc_get_uintptr_type(state->compiler->namespaces));
        } else if (tacc_type_is_integral(over_type) &&
                   top_type->kind == TYK_PTR) {
            tacc_cg_swap(state);
            tacc_cg_convert_top(
                state, tacc_get_uintptr_type(state->compiler->namespaces));
            tacc_cg_swap(state);
        }
        break;
    case EX_LE:
    case EX_LT:
    case EX_GE:
    case EX_GT:
        output_type = tacc_cg_basic_type(state, TYK_SINT);
        if (tacc_type_is_arithmetic(top_type) &&
            tacc_type_is_arithmetic(over_type)) {
            tacc_cg_usual_arithmetic_conversions(state);
        } else {
            tacc_assert(
                ASSERT_DIAG,
                top_type->kind == TYK_PTR && over_type->kind == TYK_PTR &&
                    tacc_type_is_compatible(top_type->extra.pointer.pointee,
                                            over_type->extra.pointer.pointee),
                "invalid types for relational operators");
        }
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "invalid binop");
        return;
    }

    if (tacc_type_is_floating(over_type) || tacc_type_is_floating(top_type)) {
        tacc_target_cg_float_binop(state, kind, output_type);
        return;
    }
    tacc_target_cg_binop(state, kind, output_type);

    if (needs_size_fixup) {
        tacc_cg_sizeof(state, top_type->extra.pointer.pointee);
        tacc_cg_convert_top(state,
                            tacc_get_ptrdiff_type(state->eval_ctx->namespaces));
        tacc_target_cg_binop(state, EX_DIV, output_type);
    }
}

static void tacc_cg_compile_expr(struct tacc_cg_state *state,
                                 struct tacc_expr *expr,
                                 tacc_bool implicit_conversions);

static void tacc_cg_compile_assign(struct tacc_cg_state *state) {
    struct tacc_slot *slot_rval;
    struct tacc_slot *slot_lval;
    struct tacc_type *pointed_ty;

    slot_rval = tacc_cg_get_top(state);
    slot_lval = tacc_cg_get_over(state);
    tacc_assert(ASSERT_DIAG,
                slot_lval->ty->kind == TYK_LVALUE,
                "attempt to dereference non-pointer");
    pointed_ty = slot_rval->ty;
    tacc_assert(ASSERT_ICE,
                tacc_type_is_compatible(slot_lval->ty->extra.lvalue->underlying,
                                        pointed_ty),
                "trying to store to incompatible pointer");
    if (tacc_type_is_integral(pointed_ty) || pointed_ty->kind == TYK_PTR) {
        tacc_target_cg_store_int(state, pointed_ty);
    } else if (tacc_type_is_floating(pointed_ty)) {
        tacc_target_cg_store_float(state, pointed_ty);
    } else {
        tacc_assert(
            ASSERT_ICE,
            pointed_ty->kind == TYK_UNION || pointed_ty->kind == TYK_STRUCT,
            "assigned type is not arithmetic, pointer, struct or union");
        tacc_target_cg_store_aggregate(state, pointed_ty);
    }
}

static void tacc_cg_arg_promote_top(struct tacc_cg_state *state) {
    struct tacc_type *ty;

    ty = tacc_cg_top_type(state);
    switch (ty->kind) {
    case TYK_FLOAT:
        tacc_cg_convert_top(state, tacc_cg_basic_type(state, TYK_DOUBLE));
        break;
    case TYK_BOOL:
    case TYK_SCHAR:
    case TYK_SSHORT:
        tacc_cg_convert_top(state, tacc_cg_basic_type(state, TYK_SINT));
        break;
    case TYK_UCHAR:
    case TYK_USHORT:
        tacc_cg_convert_top(state, tacc_cg_basic_type(state, TYK_UINT));
        break;
    case TYK_CHAR:
        if (ty->extra.int_repr->is_signed) {
            tacc_cg_convert_top(state, tacc_cg_basic_type(state, TYK_SINT));
        } else {
            tacc_cg_convert_top(state, tacc_cg_basic_type(state, TYK_UINT));
        }
        break;
    default:
        break;
    }
}

static void tacc_cg_extract_bitfield(struct tacc_cg_state *state,
                                     int offset,
                                     int width) {
    struct tacc_type *ty;
    struct tacc_slot *top;

    top = tacc_cg_get_top(state);
    ty = top->ty;

    tacc_assert(
        ASSERT_ICE, tacc_type_is_integral(ty), "need integral type for bfx");

    if (width == (int) tacc_type_bit_width(ty)) {
        return;
    }

    tacc_cg_const_sint(state, (int) tacc_type_bit_width(ty) - (width + offset));
    tacc_cg_binop(state, EX_SHL, ty);
    tacc_cg_const_sint(state, offset);
    tacc_cg_binop(state, EX_SHR, ty);
}

static void tacc_cg_rval_implicit_conversions(struct tacc_cg_state *state) {
    struct tacc_slot *slot;
    struct tacc_type *pointee;
    struct tacc_type *orig_type;

    slot = tacc_cg_get_top(state);
    if (slot->ty->kind == TYK_LVALUE) {
        orig_type = slot->ty;
        pointee = orig_type->extra.lvalue->underlying;

        if (tacc_type_is_array(pointee)) {
            slot->ty = tacc_type_to_pointer(state->compiler->target->pointer_ty,
                                            pointee->extra.array->element_type,
                                            1);
        } else {
            slot->ty = tacc_type_to_pointer(
                state->compiler->target->pointer_ty, pointee, 1);
            if (pointee->kind != TYK_FN) {
                /*
                 * a function designator needs to stay in pointer form.
                 * otherwise, dereference the pointer to read what is behind the
                 * lvalue.
                 */
                tacc_cg_deref(state);
                if (orig_type->extra.lvalue->bitfield_size != 0) {
                    tacc_cg_extract_bitfield(
                        state,
                        orig_type->extra.lvalue->bitfield_offset,
                        orig_type->extra.lvalue->bitfield_size);
                }
            }
        }
    } else if (tacc_type_is_array(slot->ty)) {
        slot->ty = tacc_type_to_pointer(state->compiler->target->pointer_ty,
                                        slot->ty->extra.array->element_type,
                                        1);
    } else if (slot->ty->kind == TYK_FN) {
        slot->ty = tacc_type_to_pointer(
            state->compiler->target->pointer_ty, slot->ty, 1);
    }
}

static void tacc_cg_function_params(struct tacc_cg_state *state,
                                    struct tacc_type *fn_type,
                                    struct tacc_expr_list *list) {
    struct tacc_function_type *fn;
    struct tacc_expr_list_entry *expr_entry;
    struct tacc_type_list_entry *type_entry;
    size_t i;

    fn = fn_type->extra.function;
    if (list == NULL) {
        if (fn->param_types != NULL) {
            tacc_assert(ASSERT_DIAG,
                        tacc_type_list_len(fn->param_types) == 0,
                        "need arguments to call this function");
        }
        return;
    }
    if (fn->param_types == NULL) {
        /* no prototype. perform default argument promotions */
        for (i = 0; i < tacc_expr_list_len(list); i = i + 1) {
            expr_entry = tacc_expr_list_get(list, i);
            tacc_cg_compile_expr(state, expr_entry->content, 1);
            tacc_cg_arg_promote_top(state);
        }
        return;
    }
    if (fn->is_vararg) {
        tacc_assert(ASSERT_DIAG,
                    tacc_type_list_len(fn->param_types) <=
                        tacc_expr_list_len(list),
                    "insufficient number of arguments for variadic function");
    } else {
        tacc_assert(ASSERT_DIAG,
                    tacc_type_list_len(fn->param_types) ==
                        tacc_expr_list_len(list),
                    "wrong number of arguments for function");
    }
    for (i = 0; i < tacc_type_list_len(fn->param_types); i = i + 1) {
        type_entry = tacc_type_list_get(fn->param_types, i);
        expr_entry = tacc_expr_list_get(list, i);
        tacc_cg_compile_expr(state, expr_entry->content, 1);
        tacc_cg_convert_top(state, type_entry->content);
    }
    for (TACC_UNUSED(0); i < tacc_expr_list_len(list); i = i + 1) {
        /* process any varargs */
        expr_entry = tacc_expr_list_get(list, i);
        tacc_cg_compile_expr(state, expr_entry->content, 1);
        tacc_cg_arg_promote_top(state);
    }
}

void tacc_cg_flush_stack(struct tacc_cg_state *state) {
    size_t i;
    struct tacc_slot_list_entry *slot_entry;

    for (i = 0; i < tacc_slot_list_len(state->stack); i = i + 1) {
        slot_entry = tacc_slot_list_get(state->stack, i);
        tacc_cg_slot_spill(state, slot_entry->content);
    }
}

void tacc_cg_call(struct tacc_cg_state *state,
                  struct tacc_type *fn_type,
                  size_t num_args) {
    size_t i;
    size_t vararg_start;
    size_t needed_stack_space;
    size_t part_end;
    size_t current_param_idx;
    struct tacc_callitf *itf;
    struct tacc_callitf_part_list_entry *itf_part_entry;
    struct tacc_callitf_part *itf_part;
    struct tacc_slot *current_param;
    struct tacc_slot_list_entry *arg_entry;
    struct tacc_type_list *vararg_types;

    vararg_types = NULL;

    if (fn_type->extra.function->is_vararg ||
        (fn_type->extra.function->param_types == NULL)) {
        vararg_types = tacc_type_list_new();
        if (fn_type->extra.function->param_types == NULL) {
            /* no prototype; all parameters are passed analogously to vararg */
            vararg_start = 0;
        } else {
            /* prototype with ellipsis */
            vararg_start =
                tacc_type_list_len(fn_type->extra.function->param_types);
        }
        for (i = vararg_start; i < num_args; i = i + 1) {
            arg_entry = tacc_slot_list_get(
                state->stack, tacc_slot_list_len(state->stack) - num_args + i);
            tacc_type_list_push(vararg_types, arg_entry->content->ty);
        }
    }

    itf = tacc_target_callitf_at_call_site(
        state->compiler->namespaces->basic_types,
        fn_type->extra.function,
        vararg_types);

    if (vararg_types != NULL) {
        /* do not type_list_free; the list does not own the types */
        tacc_dynarray_free(vararg_types->list);
        tacc_free(vararg_types);
        vararg_types = NULL;
    }

    /*
     * spill everything to stack to make it easier to handle calling convention;
     * not only the current args but everything else as well
     */
    tacc_cg_flush_stack(state);

    needed_stack_space = 0;
    for (i = 0; i < tacc_callitf_part_list_len(itf->param_parts); i = i + 1) {
        itf_part_entry = tacc_callitf_part_list_get(itf->param_parts, i);
        itf_part = itf_part_entry->content;
        if (itf_part->place.kind == CALLITF_PLACE_STACK) {
            part_end =
                tacc_align_up(itf_part->place.extra.stack.size +
                                  (size_t) (itf_part->place.extra.stack.offset),
                              itf_part->place.extra.stack.align_p2) -
                itf->implicit_stack_use;
            if (part_end > needed_stack_space) {
                needed_stack_space = part_end;
            }
        }
    }
    tacc_target_cg_alloc_stack(state, tacc_align_up(needed_stack_space, 4));

    current_param = NULL;
    current_param_idx = num_args;
    for (i = tacc_callitf_part_list_len(itf->param_parts); i > 0; i = i - 1) {
        itf_part_entry = tacc_callitf_part_list_get(itf->param_parts, i - 1);
        itf_part = itf_part_entry->content;

        if (itf_part->param_idx == current_param_idx - 1) {
            if (current_param != NULL) {
                tacc_slot_free(current_param);
            }
            current_param = tacc_slot_list_pop(state->stack);
            current_param_idx = itf_part->param_idx;
            tacc_assert(ASSERT_ICE,
                        current_param->place_kind == PLACE_SCRATCH,
                        "argument not flushed to scratch?");
        } else {
            tacc_assert(ASSERT_ICE,
                        current_param != NULL,
                        "callitf mismatch, last param not found");
            tacc_assert(ASSERT_ICE,
                        current_param_idx == itf_part->param_idx,
                        "callitf mismatch, params unordered or skipped");
        }

        if (itf_part->place.kind == CALLITF_PLACE_REGISTER ||
            itf_part->place.kind == CALLITF_PLACE_FLOAT_REGISTER) {
            tacc_assert(ASSERT_TODO,
                        tacc_type_is_scalar(current_param->ty),
                        "non-scalar spill loads");
            tacc_target_cg_load_scratch_part(
                state,
                current_param->place.offset +
                    (int) (itf_part->offset_from_param_start),
                itf_part->place.extra.reg.reg,
                itf_part->access_as_type);
        } else if (itf_part->place.kind == CALLITF_PLACE_STACK) {
            tacc_target_cg_move_scratch_to_stack(
                state,
                current_param->place.offset,
                itf_part->place.extra.stack.offset -
                    (int) (itf->implicit_stack_use),
                itf_part->place.extra.stack.size);
        } else if (itf_part->place.kind == CALLITF_PLACE_BYREF_REGISTER) {
            /* already spilled */
            tacc_target_cg_addrof_scratch(
                state,
                itf_part->place.extra.reg.reg,
                current_param->place.offset +
                    (int) (itf_part->offset_from_param_start));
        } else {
            tacc_target_cg_prepare_arg(state, current_param, itf_part);
        }
    }
    if (current_param != NULL) {
        tacc_slot_free(current_param);
    }

    tacc_target_cg_call_top(state, itf);
    switch (itf->retval_kind) {
    case CALLITF_RETVAL_NONE:
        tacc_cg_push_void(state);
        break;
    case CALLITF_RETVAL_REGISTER:
        tacc_cg_push_reg(
            state, itf->retval_reg, fn_type->extra.function->return_type);
        break;
    case CALLITF_RETVAL_FLOAT_REGISTER:
        tacc_cg_push_freg(
            state, itf->retval_reg, fn_type->extra.function->return_type);
        break;
    case CALLITF_RETVAL_REGISTER_PAIR:
        tacc_cg_push_reg_pair(state,
                              itf->retval_reg,
                              itf->retval_reg_2,
                              fn_type->extra.function->return_type);
        break;
    case CALLITF_RETVAL_OUTPARAM:
        tacc_assert(ASSERT_TODO, 0, "consume return of outparam");
        break;
    default:
        tacc_target_cg_normalize_retval(
            state, itf, fn_type->extra.function->return_type);
        break;
    }

    tacc_target_cg_dealloc_stack(state, tacc_align_up(needed_stack_space, 4));

    tacc_callitf_free(itf);
}

struct tacc_type *tacc_cg_push_func(struct tacc_cg_state *state,
                                    enum tacc_predef_func_id predef_func_id) {
    struct tacc_global_object *object;
    uint32_t adjusted_id;

    adjusted_id = -predef_func_id;
    object = tacc_ns_resolve_global(state->compiler->namespaces, adjusted_id);
    tacc_assert(ASSERT_ICE,
                object != NULL,
                "no declaration visible: %d",
                predef_func_id);
    tacc_assert(ASSERT_DIAG,
                !object->is_enumerator,
                "cannot take address of enumerator");
    tacc_target_cg_addrof_obj(state, object);
    return object->extra.obj_type;
}

static void tacc_cg_slot_scratchify(struct tacc_cg_state *state,
                                    struct tacc_slot *slot,
                                    int offset);

static void tacc_cg_conditional_expr(struct tacc_cg_state *state,
                                     struct tacc_expr *expr) {
    int label_right;
    int label_fixup_left;
    int label_fixup_right;
    int label_end;
    int scratch_alloc;
    struct tacc_slot *left_slot;
    struct tacc_slot *right_slot;
    struct tacc_type *target_type;

    tacc_cg_compile_expr(state, expr->op1, 1);
    tacc_cg_const_sint(state, 0);
    tacc_cg_binop(state, EX_NE, tacc_cg_basic_type(state, TYK_SINT));
    label_right = tacc_target_cg_branch_if_false(state, 0);

    /* compile left op */
    tacc_cg_compile_expr(state, expr->op2, 1);
    left_slot = tacc_slot_list_pop(state->stack);
    label_fixup_left = tacc_target_cg_branch(state, 0);

    /* compile right op */
    tacc_target_cg_emit_label(state, label_right);
    tacc_cg_compile_expr(state, expr->op3, 1);
    right_slot = tacc_slot_list_pop(state->stack);
    label_fixup_right = tacc_target_cg_branch(state, 0);

    label_end = tacc_cg_new_label(state);

    target_type = tacc_eval_result_type(expr,
                                        tacc_cg_basic_type(state, TYK_SINT),
                                        left_slot->ty,
                                        right_slot->ty,
                                        state->eval_ctx);
    if (target_type->kind == TYK_VOID) {
        tacc_target_cg_emit_label(state, label_fixup_left);
        tacc_target_cg_emit_label(state, label_fixup_right);
        tacc_target_cg_emit_label(state, label_end);
        tacc_slot_free(left_slot);
        tacc_slot_free(right_slot);
        tacc_cg_push_void(state);
        return;
    }

    /* create a common area in which the left or right operand can be stored */
    scratch_alloc = tacc_cg_alloc_scratch(state,
                                          tacc_type_size(target_type),
                                          tacc_type_alignment_p2(target_type));

    /* fixup left op */
    tacc_target_cg_emit_label(state, label_fixup_left);
    tacc_slot_list_push(state->stack, left_slot);
    tacc_cg_convert_top(state, target_type);
    tacc_cg_slot_scratchify(state, tacc_cg_get_top(state), scratch_alloc);
    tacc_cg_pop(state);
    tacc_target_cg_branch(state, label_end);

    /* fixup right op */
    tacc_target_cg_emit_label(state, label_fixup_right);
    tacc_slot_list_push(state->stack, right_slot);
    tacc_cg_convert_top(state, target_type);
    tacc_cg_slot_scratchify(state, tacc_cg_get_top(state), scratch_alloc);
    tacc_cg_pop(state);

    /* reconcile. a "phi" of sorts. */
    tacc_target_cg_emit_label(state, label_end);
    tacc_cg_push_scratch(state, scratch_alloc, target_type);
}

static void tacc_cg_lvalize_top(struct tacc_cg_state *state) {
    struct tacc_slot *top;

    top = tacc_cg_get_top(state);
    tacc_assert(ASSERT_ICE, top->ty->kind == TYK_PTR, "lvalizing non-pointer");
    top->ty = tacc_type_to_lvalue(state->eval_ctx->target->pointer_ty,
                                  top->ty->extra.pointer.pointee);
}

static void tacc_cg_pointerize_top(struct tacc_cg_state *state) {
    struct tacc_slot *top;

    top = tacc_cg_get_top(state);
    tacc_assert(
        ASSERT_ICE, top->ty->kind == TYK_LVALUE, "pointerizing non-lvalue");
    top->ty = tacc_type_to_pointer(state->eval_ctx->target->pointer_ty,
                                   top->ty->extra.lvalue->underlying,
                                   1);
}

static void tacc_cg_compile_expr(struct tacc_cg_state *state,
                                 struct tacc_expr *expr,
                                 tacc_bool implicit_conversions) {
    struct tacc_val *val;
    struct tacc_f128 *float_val;
    struct tacc_global_object *global_object;
    struct tacc_slot *slot;
    struct tacc_type *ty;
    struct tacc_type *base_ty;
    struct tacc_field *field;
    struct tacc_local_var *var;
    struct tacc_global_object *object;
    struct tacc_string *string_lit;
    int index;
    uint32_t saved_reg;
    int label_end;
    tacc_bool output_is_lvalue;

    switch (expr->kind) {
    case EX_INT_LIT:
        val = tacc_expr_const_eval(expr, state->eval_ctx, 1);
        tacc_target_cg_int(state, val);
        slot = tacc_cg_get_top(state);
        slot->ty = val->type;
        tacc_val_free(val);
        break;

    case EX_CHAR_LIT:
        tacc_cg_const_sint(state,
                           (int32_t) (expr->extra.char_literal->number->low));
        break;

    case EX_FLOAT_LIT:
        float_val = expr->extra.float_literal->number;
        index = tacc_compile_emit_local_float(state->compiler, float_val);
        tacc_target_cg_float(state, index); /* emits ldouble */
        if (expr->extra.float_literal->suffix_f) {
            tacc_cg_convert_top(state, tacc_cg_basic_type(state, TYK_FLOAT));
        } else if (!expr->extra.float_literal->suffix_l) {
            tacc_cg_convert_top(state, tacc_cg_basic_type(state, TYK_DOUBLE));
        }
        break;

    case EX_IDENT:
        /* if this is an enumerator, do not try to take its address */
        if (tacc_cg_resolve_local(state, expr->extra.name_ref) == NULL) {
            global_object = tacc_ns_resolve_global(state->compiler->namespaces,
                                                   expr->extra.name_ref);
            if (global_object != NULL) {
                if (global_object->is_enumerator) {
                    val = tacc_val_new();
                    val->type = tacc_cg_basic_type(state, TYK_SINT);
                    val->value.int_value = tacc_u64_new();
                    tacc_u64_copy(val->value.int_value,
                                  global_object->extra.enumerator_value);
                    tacc_target_cg_int(state, val);
                    tacc_val_free(val);
                    break;
                }
            }
        }
        var = tacc_cg_resolve_local(state, expr->extra.name_ref);
        if (var != NULL) {
            tacc_target_cg_addrof_var(state, var->offset, var->ty);
        } else {
            object = tacc_ns_resolve_global(state->compiler->namespaces,
                                            expr->extra.name_ref);
            tacc_assert(ASSERT_DIAG,
                        object != NULL,
                        "no declaration visible: %s",
                        tacc_dynstring_as_str(
                            tacc_cg_get_name(state, expr->extra.name_ref)));
            tacc_assert(ASSERT_DIAG,
                        !object->is_enumerator,
                        "cannot take address of enumerator");
            tacc_target_cg_addrof_obj(state, object);
        }
        tacc_cg_lvalize_top(state);
        break;

    case EX_ASSI:
        tacc_cg_compile_expr(state, expr->op1, 0);
        slot = tacc_cg_get_top(state);
        tacc_assert(ASSERT_DIAG,
                    slot->ty->kind == TYK_LVALUE,
                    "assigning to non-lvalue");
        tacc_cg_compile_expr(state, expr->op2, 1);
        tacc_cg_convert_top(state, slot->ty->extra.lvalue->underlying);
        tacc_cg_dup(state);
        tacc_cg_rot(state);
        tacc_cg_swap(state);
        tacc_cg_compile_assign(state);
        break;

    case EX_CALL:
        tacc_cg_compile_expr(state, expr->op1, 1);
        slot = tacc_cg_get_top(state);
        tacc_assert(
            ASSERT_ICE, slot->ty->kind == TYK_PTR, "not calling a pointer");
        tacc_assert(ASSERT_DIAG,
                    slot->ty->extra.pointer.pointee->kind == TYK_FN,
                    "cannot call what is not a function pointer");
        tacc_cg_function_params(
            state, slot->ty->extra.pointer.pointee, expr->extra.op_list);
        if (expr->extra.op_list == NULL) {
            tacc_cg_call(state, slot->ty->extra.pointer.pointee, 0);
        } else {
            tacc_cg_call(state,
                         slot->ty->extra.pointer.pointee,
                         tacc_expr_list_len(expr->extra.op_list));
        }
        break;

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
    case EX_EQ:
    case EX_NE:
    case EX_LE:
    case EX_LT:
    case EX_GE:
    case EX_GT:
        tacc_cg_compile_expr(state, expr->op1, 1);
        tacc_cg_compile_expr(state, expr->op2, 1);
        tacc_cg_binop(state,
                      expr->kind,
                      tacc_eval_result_type(expr,
                                            tacc_cg_over_type(state),
                                            tacc_cg_top_type(state),
                                            NULL,
                                            state->eval_ctx));
        break;

    case EX_ADDROF:
        tacc_cg_compile_expr(state, expr->op1, 0);
        slot = tacc_cg_get_top(state);
        if (slot->ty->kind == TYK_LVALUE) {
            tacc_assert(ASSERT_DIAG,
                        slot->ty->extra.lvalue->bitfield_size == 0,
                        "cannot take address of bitfield");
            tacc_cg_pointerize_top(state);
            break;
        }
        tacc_assert(
            ASSERT_ICE,
            slot->ty->kind == TYK_FN,
            "addr-of taken of type that is not lvalue and not function designator");
        /* no conversion in repr needed */
        slot->ty = tacc_type_to_pointer(
            state->eval_ctx->target->pointer_ty, slot->ty, 1);
        break;

    case EX_NAME_OF_FUNC:
    case EX_STRING_LIT:
        if (expr->kind == EX_STRING_LIT) {
            string_lit = expr->extra.string_literal;
        } else {
            string_lit =
                tacc_get_name(state->eval_ctx->namespaces, state->func_name);
        }
        index = tacc_compile_emit_string_lit(state->compiler, string_lit);

        base_ty = tacc_cg_basic_type(state, TYK_CHAR);
        ty = tacc_type_new();
        ty->kind = TYK_ARRAY;
        tacc_type_list_push(base_ty->derived_types, ty);
        ty->extra.array = tacc_array_type_new();
        ty->extra.array->element_type = base_ty;
        ty->extra.array->dimension = tacc_u64_new();

        tacc_u64_from_u32(ty->extra.array->dimension,
                          ((uint32_t) tacc_dynstring_len(string_lit)) + 1);
        tacc_target_cg_string(
            state,
            index,
            tacc_type_to_lvalue(state->eval_ctx->target->pointer_ty, ty));
        break;

    case EX_DEREF:
        tacc_cg_compile_expr(state, expr->op1, 1);
        ty = tacc_cg_top_type(state);
        tacc_assert(
            ASSERT_DIAG, ty->kind == TYK_PTR, "* operand is not pointer");
        if (ty->extra.pointer.pointee->kind == TYK_FN) {
            /* deref leads to function itself */
            break;
        }
        tacc_cg_lvalize_top(state);
        break;
    case EX_SUBSCRIPT:
        tacc_cg_compile_expr(state, expr->op1, 1);
        tacc_cg_compile_expr(state, expr->op2, 1);
        tacc_cg_binop(state,
                      expr->kind,
                      tacc_eval_result_type(expr,
                                            tacc_cg_over_type(state),
                                            tacc_cg_top_type(state),
                                            NULL,
                                            state->eval_ctx));
        break;

    case EX_MEMBER:
    case EX_PTR_MEMBER:
        if (expr->kind == EX_PTR_MEMBER) {
            tacc_cg_compile_expr(state, expr->op1, 1);
            ty = tacc_cg_top_type(state);
            tacc_assert(ASSERT_DIAG,
                        ty->kind == TYK_PTR,
                        "taking member of invalid type");
            ty = ty->extra.pointer.pointee;
            output_is_lvalue = 1;
        } else {
            tacc_cg_compile_expr(state, expr->op1, 0);
            ty = tacc_cg_top_type(state);
            if (ty->kind == TYK_LVALUE) {
                ty = ty->extra.lvalue->underlying;
                output_is_lvalue = 1;
            } else {
                tacc_assert(
                    ASSERT_TODO, 0, "taking member of structure as rval");
            }
        }

        tacc_assert(ASSERT_DIAG,
                    ty->kind == TYK_STRUCT || ty->kind == TYK_UNION,
                    "taking member of non-struct/non-union");
        field =
            tacc_field_list_find(ty->extra.structure->fields,
                                 tacc_dynstring_as_str(expr->extra.field_name));
        tacc_assert(ASSERT_DIAG,
                    field != NULL,
                    "no such field: %s",
                    tacc_dynstring_as_str(expr->extra.field_name));
        tacc_cg_const_sint(state,
                           tacc_field_list_find_offset(
                               ty->extra.structure->fields,
                               tacc_dynstring_as_str(expr->extra.field_name)));
        tacc_target_cg_binop(
            state,
            EX_ADD,
            tacc_type_to_pointer(
                state->compiler->target->pointer_ty, field->type, 1));
        if (output_is_lvalue) {
            if (field->is_bitfield) {
                slot = tacc_cg_get_top(state);
                slot->ty = tacc_type_to_lvalue_bitfield(
                    state->compiler->target->pointer_ty,
                    field->type,
                    (int) (field->bit_width),
                    (int) (field->bit_offset));
            } else {
                tacc_cg_lvalize_top(state);
            }
        } else {
            tacc_assert(ASSERT_TODO,
                        !field->is_bitfield,
                        "bitfield as immediate rvalue");
            tacc_cg_deref(state);
        }
        break;

    case EX_CAST:
        tacc_cg_compile_expr(state, expr->op1, 1);
        tacc_cg_convert_top(
            state,
            tacc_eval_result_type(
                expr, tacc_cg_top_type(state), NULL, NULL, state->eval_ctx));
        break;

    case EX_POS:
        tacc_cg_compile_expr(state, expr->op1, 1);
        ty = tacc_cg_top_type(state);
        if (tacc_type_is_floating(ty)) {
            break;
        }
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_arithmetic(ty),
                    "unary + has non-arithmetic operand");
        tacc_cg_int_promote(state);
        /* no other mutations */
        break;

    case EX_NEG:
        tacc_cg_const_sint(state, 0);
        tacc_cg_compile_expr(state, expr->op1, 1);
        tacc_cg_binop(
            state,
            EX_SUB,
            tacc_eval_result_type(
                expr, tacc_cg_top_type(state), NULL, NULL, state->eval_ctx));
        break;

    case EX_NOT:
        tacc_cg_compile_expr(state, expr->op1, 1);
        tacc_cg_const_sint(state, 0);
        tacc_cg_binop(
            state,
            EX_EQ,
            tacc_eval_result_type(
                expr, tacc_cg_top_type(state), NULL, NULL, state->eval_ctx));
        break;

    case EX_BNOT:
        tacc_cg_compile_expr(state, expr->op1, 1);
        tacc_cg_const_sint(state, -1);
        tacc_cg_binop(
            state,
            EX_BXOR,
            tacc_eval_result_type(
                expr, tacc_cg_top_type(state), NULL, NULL, state->eval_ctx));
        break;

    case EX_COMMA:
        tacc_cg_compile_expr(state, expr->op1, 1);
        tacc_cg_pop(state);
        tacc_cg_compile_expr(state, expr->op2, 1);
        break;

    case EX_SIZEOF_TY:
        tacc_cg_sizeof(
            state,
            tacc_eval_declarator(
                state->eval_ctx,
                tacc_eval_type(state->eval_ctx, expr->extra.type->base_type),
                expr->extra.type->type_extension));
        break;

    case EX_AND:
        tacc_cg_compile_expr(state, expr->op1, 1);
        tacc_cg_const_sint(state, 0);
        tacc_cg_binop(state, EX_NE, tacc_cg_basic_type(state, TYK_SINT));
        label_end = tacc_cg_new_label(state);
        saved_reg = tacc_target_cg_branch_if_false_saving_reg(state, label_end);

        tacc_cg_compile_expr(state, expr->op2, 1);
        tacc_cg_const_sint(state, 0);
        tacc_cg_binop(state, EX_NE, tacc_cg_basic_type(state, TYK_SINT));
        tacc_cg_ensure_top_is_single(state, saved_reg);
        tacc_target_cg_emit_label(state, label_end);
        break;

    case EX_OR:
        tacc_cg_compile_expr(state, expr->op1, 1);
        tacc_cg_const_sint(state, 0);
        tacc_cg_binop(state, EX_NE, tacc_cg_basic_type(state, TYK_SINT));
        label_end = tacc_cg_new_label(state);
        saved_reg = tacc_target_cg_branch_if_true_saving_reg(state, label_end);

        tacc_cg_compile_expr(state, expr->op2, 1);
        tacc_cg_const_sint(state, 0);
        tacc_cg_binop(state, EX_NE, tacc_cg_basic_type(state, TYK_SINT));
        tacc_cg_ensure_top_is_single(state, saved_reg);
        tacc_target_cg_emit_label(state, label_end);
        break;

    case EX_BUILTIN_VA_START:
        tacc_cg_compile_expr(state, expr->op1, 0);
        tacc_cg_pointerize_top(state);
        tacc_target_cg_va_start(state);
        tacc_cg_push_void(state);
        break;
    case EX_BUILTIN_VA_END:
        tacc_cg_compile_expr(state, expr->op1, 0);
        tacc_cg_pop(state);
        /* nothing to do */
        tacc_cg_push_void(state);
        break;
    case EX_BUILTIN_VA_COPY:
        tacc_cg_compile_expr(state, expr->op1, 0);
        tacc_cg_pointerize_top(state);

        /*
         * TODO: This is a little hacky... It only barely works on x86_64 for
         * instance, where we have an array type as va_list.
         */
        tacc_cg_compile_expr(state, expr->op2, 1);

        tacc_target_cg_va_copy(state);
        tacc_cg_push_void(state);
        break;
    case EX_BUILTIN_VA_ARG:
        tacc_cg_compile_expr(state, expr->op1, 0);
        ty = tacc_eval_result_type(
            expr, tacc_cg_top_type(state), NULL, NULL, state->eval_ctx);
        tacc_cg_pointerize_top(state);
        tacc_target_cg_va_arg(state, ty);
        break;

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
        tacc_cg_compile_expr(state, expr->op1, 0);
        ty = tacc_cg_top_type(state);
        tacc_cg_dup(state);
        tacc_cg_rval_implicit_conversions(state);
        tacc_cg_compile_expr(state, expr->op2, 1);
        tacc_cg_binop(
            state,
            expr->kind,
            tacc_eval_result_type(
                expr, ty, tacc_cg_top_type(state), NULL, state->eval_ctx));
        tacc_cg_dup(state);
        tacc_cg_rot(state);
        tacc_cg_swap(state);
        tacc_cg_compile_assign(state);
        break;

    case EX_INCR_PRE:
    case EX_DECR_PRE:
        tacc_cg_compile_expr(state, expr->op1, 0);
        ty = tacc_eval_result_type(
            expr, tacc_cg_top_type(state), NULL, NULL, state->eval_ctx);
        tacc_cg_dup(state);
        tacc_cg_rval_implicit_conversions(state);
        tacc_cg_const_sint(state, 1);
        tacc_cg_binop(state, expr->kind, ty);
        tacc_cg_dup(state);
        tacc_cg_rot(state);
        tacc_cg_swap(state);
        tacc_cg_compile_assign(state);
        break;

    case EX_INCR_POST:
    case EX_DECR_POST:
        tacc_cg_compile_expr(state, expr->op1, 0);
        ty = tacc_eval_result_type(
            expr, tacc_cg_top_type(state), NULL, NULL, state->eval_ctx);
        tacc_cg_dup(state);
        tacc_cg_rval_implicit_conversions(state);
        tacc_cg_dup(state);
        tacc_cg_const_sint(state, 1);
        tacc_cg_binop(state, expr->kind, ty);
        tacc_cg_rot(state);
        tacc_cg_swap(state);
        tacc_cg_compile_assign(state);
        break;

    case EX_SELECT:
        tacc_cg_conditional_expr(state, expr);
        break;

    case EX_SIZEOF:
        ty = tacc_expr_eval_ty(expr->op1, state->eval_ctx);
        tacc_assert(
            ASSERT_ICE, ty != NULL, "failed to eval type of expression");
        if (ty->kind == TYK_LVALUE) {
            ty = ty->extra.lvalue->underlying;
        }
        tacc_cg_sizeof(state, ty);
        break;

    case EX_UNINIT:
    case EX_COMPOUND_LIT:
        tacc_assert(ASSERT_TODO, 0, "unsupported expression in codegen");
        break;
    }

    if (implicit_conversions) {
        tacc_cg_rval_implicit_conversions(state);
    }
}

struct tacc_type *tacc_cg_top_type(struct tacc_cg_state *state) {
    struct tacc_slot *slot;

    slot = tacc_cg_get_top(state);

    return slot->ty;
}

struct tacc_type *tacc_cg_over_type(struct tacc_cg_state *state) {
    struct tacc_slot *slot;

    slot = tacc_cg_get_over(state);

    return slot->ty;
}

void tacc_cg_convert_top(struct tacc_cg_state *state,
                         struct tacc_type *to_type) {
    struct tacc_slot *slot;
    struct tacc_type *from_type;
    struct tacc_type *func_ty;

    slot = tacc_cg_get_top(state);
    from_type = slot->ty;
    if (tacc_type_is_compatible(from_type, to_type)) {
        return;
    }

    if (from_type->kind == TYK_PTR && to_type->kind == TYK_PTR) {
        /*
         * caller should validate whether the standard permits this conversion
         */
        slot->ty = to_type;
        return;
    }
    if (from_type->kind == TYK_PTR && tacc_type_is_integral(to_type)) {
        from_type = tacc_get_uintptr_type(state->compiler->namespaces);
        slot->ty = from_type;
    } else if (tacc_type_is_integral(from_type) && to_type->kind == TYK_PTR) {
        tacc_cg_convert_top(state,
                            tacc_get_uintptr_type(state->compiler->namespaces));
        slot->ty = to_type;
        return;
    }

    if (to_type->kind == TYK_BOOL) {
        if (from_type->kind == TYK_BOOL) {
            return;
        }
        /* ((_Bool) x) === (x != 0) */
        tacc_cg_const_sint(state, 0);
        tacc_cg_binop(state, EX_NE, to_type);
        return;
    }

    if (tacc_type_is_integral(from_type) && tacc_type_is_integral(to_type)) {
        if (tacc_int_type_has_compatible_repr(to_type, from_type)) {
            slot->ty = to_type;
            return;
        }
        if (tacc_type_bit_width(from_type) > tacc_type_bit_width(to_type)) {
            tacc_target_cg_narrow_top(
                state, to_type, tacc_type_is_signed(to_type));
            slot = tacc_cg_get_top(state);
            slot->ty = to_type;
            return;
        }
        tacc_target_cg_ext_top(state, to_type, tacc_type_is_signed(from_type));
    } else if (tacc_type_is_floating(from_type) &&
               tacc_type_is_floating(to_type)) {
        if (tacc_type_is_compatible(to_type, from_type)) {
            return;
        }
        tacc_target_cg_convert_float(state, to_type);
    } else if (tacc_type_is_floating(from_type) &&
               tacc_type_is_integral(to_type)) {
        tacc_target_cg_convert_float(state,
                                     tacc_cg_basic_type(state, TYK_LONGDOUBLE));
        /* TODO: maybe xfdi would be more accurate for x86 */
        if (tacc_type_is_signed(to_type)) {
            func_ty = tacc_cg_push_func(state, PREDEF__TACCRT_FIXTFDI);
        } else {
            func_ty = tacc_cg_push_func(state, PREDEF__TACCRT_FIXUNSTFDI);
        }
        tacc_cg_swap(state);
        tacc_cg_call(state, func_ty, 1);
        tacc_cg_convert_top(state, to_type);
    } else if (tacc_type_is_integral(from_type) &&
               tacc_type_is_floating(to_type)) {
        if (tacc_type_is_signed(from_type)) {
            tacc_cg_convert_top(state,
                                tacc_cg_basic_type(state, TYK_SLONGLONG));
            func_ty = tacc_cg_push_func(state, PREDEF__TACCRT_FLOATDITF);
        } else {
            tacc_cg_convert_top(state,
                                tacc_cg_basic_type(state, TYK_ULONGLONG));
            func_ty = tacc_cg_push_func(state, PREDEF__TACCRT_FLOATUNSDITF);
        }

        tacc_cg_swap(state);
        tacc_cg_call(state, func_ty, 1);
        tacc_target_cg_convert_float(state, to_type);
    } else {
        tacc_assert(
            ASSERT_DIAG, to_type->kind == TYK_VOID, "invalid conversion");
        /* conversion to void is no-op, other than changing the slot type */
    }
    slot = tacc_cg_get_top(state);
    slot->ty = to_type;
}

static void tacc_cg_apply_initializer(struct tacc_cg_state *state,
                                      struct tacc_local_var *allocated_var,
                                      struct tacc_init_command_list *cmd_list) {
    size_t i;
    struct tacc_init_command_list_entry *entry;

    for (i = 0; i < tacc_init_command_list_len(cmd_list); i = i + 1) {
        entry = tacc_init_command_list_get(cmd_list, i);
        if (entry->content->kind == INITCMD_CLEAR) {
            /* request to zero out region */
            tacc_target_cg_clear(
                state,
                allocated_var->offset + entry->content->offset,
                tacc_type_size(entry->content->as_type),
                tacc_type_alignment_p2(entry->content->as_type));
            continue;
        }
        if (entry->content->kind == INITCMD_INT) {
            tacc_cg_const_sint(state, entry->content->stored.stored_int);
            tacc_assert(
                ASSERT_TODO, 0, "initialize with const int from stringlit");
            continue;
        }
        tacc_target_cg_addrof_var(state,
                                  allocated_var->offset +
                                      entry->content->offset,
                                  entry->content->as_type);
        tacc_cg_lvalize_top(state);
        tacc_cg_compile_expr(state, entry->content->stored.stored_expr, 1);
        tacc_cg_convert_top(state, entry->content->as_type);
        tacc_cg_compile_assign(state);
    }
}

static void tacc_cg_decl(struct tacc_cg_state *state, struct tacc_decl *decl) {
    struct tacc_init_declarator_list_entry *entry;
    struct tacc_type *base_ty;
    struct tacc_type *derived_ty;
    struct tacc_local_var *allocated_var;
    struct tacc_init_command_list *cmd_list;
    size_t i;

    tacc_assert(ASSERT_DIAG,
                decl->kind != DECL_FUNCTION_DEF,
                "function definition within function body");
    if (decl->storage_class == STORAGE_TYPEDEF ||
        decl->storage_class == STORAGE_EXTERN ||
        decl->storage_class == STORAGE_STATIC) {
        tacc_compile_top_decl(state->compiler, decl, state->eval_ctx);
        return;
    }

    base_ty = tacc_eval_type(state->eval_ctx, decl->base_type);
    for (i = 0; i < tacc_init_declarator_list_len(decl->extra.declarators);
         i = i + 1) {
        entry = tacc_init_declarator_list_get(decl->extra.declarators, i);
        derived_ty = tacc_eval_declarator(
            state->eval_ctx, base_ty, entry->content->declarator);

        if (derived_ty->kind == TYK_FN) {
            tacc_assert(ASSERT_DIAG,
                        decl->storage_class == STORAGE_UNSPECIFIED,
                        "bad storage class given for function declaration");
            tacc_assert(ASSERT_DIAG,
                        entry->content->initializer == NULL,
                        "attempt to initialize a plain function");
            tacc_compile_declare(
                state->compiler,
                derived_ty,
                tacc_declarator_name(entry->content->declarator),
                decl->storage_class);
            continue;
        }

        /* TODO: evaluate remaining VLA sizes */
        if (entry->content->initializer == NULL) {
            allocated_var = tacc_cg_alloc_variable(
                state,
                derived_ty,
                tacc_declarator_name(entry->content->declarator));
            continue;
        }

        cmd_list = tacc_init_evaluate_initializer(
            entry->content->initializer, derived_ty, state->eval_ctx);
        allocated_var = tacc_cg_alloc_variable(
            state,
            derived_ty,
            tacc_declarator_name(entry->content->declarator));
        tacc_cg_apply_initializer(state, allocated_var, cmd_list);
        tacc_init_command_list_free(cmd_list);
        tacc_free(cmd_list);
    }
}

static void tacc_cg_return(struct tacc_cg_state *state) {
    uint32_t lo;
    uint32_t hi;

    switch (state->interface->retval_kind) {
    case CALLITF_RETVAL_NONE:
        tacc_cg_push_void(state);
        break;
    case CALLITF_RETVAL_REGISTER:
        tacc_cg_ensure_top_is_single(state, state->interface->retval_reg);
        break;
    case CALLITF_RETVAL_FLOAT_REGISTER:
        tacc_cg_ensure_top_is_single_f(state, state->interface->retval_reg);
        break;
    case CALLITF_RETVAL_REGISTER_PAIR:
        lo = state->interface->retval_reg;
        hi = state->interface->retval_reg_2;
        tacc_cg_ensure_top_is_pair(state, &lo, &hi);
        break;
    case CALLITF_RETVAL_OUTPARAM:
        tacc_assert(ASSERT_TODO, 0, "outparam return");
        break;
    default:
        tacc_target_cg_adjust_top_for_return(state, state->interface);
        break;
    }
    tacc_target_cg_jump_to_return(state);
    tacc_cg_pop(state);
}

static void tacc_cg_compile_compound_member_list(
    struct tacc_cg_state *state, struct tacc_compound_member_list *list);

static void tacc_cg_end_switch(struct tacc_cg_state *state,
                               int discriminator_offset,
                               struct tacc_type *ty) {
    struct tacc_cg_switch_list_entry *pending_switch_entry;
    struct tacc_cg_switch_case_list_entry *case_entry;
    size_t i;

    pending_switch_entry = tacc_cg_switch_list_get(
        state->switch_stack, tacc_cg_switch_list_len(state->switch_stack) - 1);
    tacc_cg_push_scratch(state, discriminator_offset, ty);
    for (i = 0;
         i < tacc_cg_switch_case_list_len(pending_switch_entry->content->cases);
         i = i + 1) {
        case_entry = tacc_cg_switch_case_list_get(
            pending_switch_entry->content->cases, i);
        tacc_cg_dup(state);
        tacc_target_cg_int(state, case_entry->content->discriminator);
        tacc_cg_binop(state, EX_NE, tacc_cg_basic_type(state, TYK_SINT));
        tacc_target_cg_branch_if_false(state, case_entry->content->label);
    }
    tacc_cg_pop(state);
    if (pending_switch_entry->content->default_label != 0) {
        tacc_target_cg_branch(state,
                              pending_switch_entry->content->default_label);
    }
}

static struct tacc_cg_switch *tacc_cg_switch_new(void) {
    struct tacc_cg_switch *switcher;

    switcher = tacc_malloc(sizeof(struct tacc_cg_switch));
    switcher->cases = tacc_cg_switch_case_list_new();
    switcher->default_label = 0;

    return switcher;
}

static struct tacc_cg_switch_case *tacc_cg_switch_case_new(void) {
    struct tacc_cg_switch_case *sw_case;

    sw_case = tacc_malloc(sizeof(struct tacc_cg_switch_case));
    sw_case->discriminator = NULL;
    sw_case->label = 0;

    return sw_case;
}

static void tacc_cg_compile_stmt(struct tacc_cg_state *state,
                                 struct tacc_statement *statement) {
    struct tacc_label_list_entry *lbl_entry;
    struct tacc_cg_switch_list_entry *curr_switch_entry;
    struct tacc_cg_switch_case *switch_case;
    struct tacc_val *val;
    struct tacc_slot *top;
    struct tacc_type *ty;
    int label_start;
    int label_continue;
    int label_else;
    int label_end;
    int controlling_expr_scratch_offset;

    switch (statement->kind) {
    case STMT_NULL:
        break;

    case STMT_RETURN:
        if (state->interface->retval_kind == CALLITF_RETVAL_NONE) {
            tacc_assert(ASSERT_DIAG,
                        statement->extra.expr == NULL,
                        "cannot return value as void");
        } else {
            tacc_cg_compile_expr(state, statement->extra.expr, 1);
            tacc_cg_convert_top(state, state->func_type->return_type);
        }
        tacc_cg_return(state);
        break;

    case STMT_EXPRESSION:
        tacc_cg_compile_expr(state, statement->extra.expr, 1);
        tacc_cg_pop(state);
        break;

    case STMT_IF:
        tacc_cg_compile_expr(state, statement->extra.if_stmt->controlling, 1);
        tacc_cg_const_sint(state, 0);
        tacc_cg_binop(state, EX_NE, tacc_cg_basic_type(state, TYK_SINT));
        label_else = tacc_target_cg_branch_if_false(state, 0);
        tacc_assert(ASSERT_ICE,
                    tacc_cg_stack_is_empty(state),
                    "stack not fully consumed by branch_if_false");
        tacc_cg_compile_stmt(state, statement->extra.if_stmt->then);
        label_end = tacc_target_cg_branch(state, 0);
        tacc_target_cg_emit_label(state, label_else);
        if (statement->extra.if_stmt->otherwise != NULL) {
            tacc_cg_compile_stmt(state, statement->extra.if_stmt->otherwise);
        }
        tacc_target_cg_emit_label(state, label_end);
        break;

    case STMT_COMPOUND:
        tacc_cg_compile_compound_member_list(state,
                                             statement->extra.sub_statements);
        break;

    case STMT_WHILE:
        label_start = tacc_target_cg_emit_label(state, 0);
        tacc_cg_compile_expr(state, statement->extra.details->controlling, 1);
        tacc_cg_const_sint(state, 0);
        tacc_cg_binop(state, EX_NE, tacc_cg_basic_type(state, TYK_SINT));
        label_end = tacc_target_cg_branch_if_false(state, 0);
        tacc_assert(ASSERT_ICE,
                    tacc_cg_stack_is_empty(state),
                    "stack not fully consumed by branch_if_false");

        tacc_label_list_push(state->continue_stack, label_start);
        tacc_label_list_push(state->break_stack, label_end);
        tacc_cg_compile_stmt(state, statement->extra.details->body);
        tacc_label_list_pop(state->continue_stack);
        tacc_label_list_pop(state->break_stack);

        tacc_target_cg_branch(state, label_start);
        tacc_target_cg_emit_label(state, label_end);
        break;

    case STMT_DO_WHILE:
        label_start = tacc_target_cg_emit_label(state, 0);
        label_continue = tacc_cg_new_label(state);
        label_end = tacc_cg_new_label(state);
        tacc_assert(ASSERT_ICE,
                    tacc_cg_stack_is_empty(state),
                    "stack not fully consumed by branch_if_false");

        tacc_label_list_push(state->continue_stack, label_continue);
        tacc_label_list_push(state->break_stack, label_end);
        tacc_cg_compile_stmt(state, statement->extra.details->body);
        tacc_label_list_pop(state->continue_stack);
        tacc_label_list_pop(state->break_stack);

        tacc_target_cg_emit_label(state, label_continue);
        tacc_cg_compile_expr(state, statement->extra.details->controlling, 1);

        tacc_cg_const_sint(state, 0);
        tacc_cg_binop(state, EX_EQ, tacc_cg_basic_type(state, TYK_SINT));
        tacc_target_cg_branch_if_false(state, label_start);
        tacc_target_cg_emit_label(state, label_end);
        break;

    case STMT_CONTINUE:
        tacc_assert(ASSERT_DIAG,
                    tacc_label_list_len(state->continue_stack) > 0,
                    "continue used outside loop");
        lbl_entry =
            tacc_label_list_get(state->continue_stack,
                                tacc_label_list_len(state->continue_stack) - 1);
        tacc_target_cg_branch(state, lbl_entry->content);
        break;

    case STMT_BREAK:
        tacc_assert(ASSERT_DIAG,
                    tacc_label_list_len(state->break_stack) > 0,
                    "break used outside loop / switch");
        lbl_entry = tacc_label_list_get(
            state->break_stack, tacc_label_list_len(state->break_stack) - 1);
        tacc_target_cg_branch(state, lbl_entry->content);
        break;

    case STMT_FOR:
        if (statement->extra.for_statement->init_is_declaration) {
            tacc_cg_decl(
                state, statement->extra.for_statement->initializer.declaration);
        } else if (statement->extra.for_statement->initializer.expr != NULL) {
            tacc_cg_compile_expr(
                state, statement->extra.for_statement->initializer.expr, 1);
            tacc_cg_pop(state);
        }
        tacc_assert(ASSERT_ICE,
                    tacc_cg_stack_is_empty(state),
                    "stack not fully consumed by end of for initializer");
        label_start = tacc_target_cg_emit_label(state, 0);
        if (statement->extra.for_statement->controlling != NULL) {
            tacc_cg_compile_expr(
                state, statement->extra.for_statement->controlling, 1);
            tacc_cg_const_sint(state, 0);
            tacc_cg_binop(state, EX_NE, tacc_cg_basic_type(state, TYK_SINT));
            label_end = tacc_target_cg_branch_if_false(state, 0);
        } else {
            label_end = tacc_cg_new_label(state);
        }
        label_continue = tacc_cg_new_label(state);

        tacc_label_list_push(state->continue_stack, label_continue);
        tacc_label_list_push(state->break_stack, label_end);
        tacc_cg_compile_stmt(state, statement->extra.for_statement->body);
        tacc_label_list_pop(state->continue_stack);
        tacc_label_list_pop(state->break_stack);

        tacc_target_cg_emit_label(state, label_continue);
        if (statement->extra.for_statement->after) {
            tacc_cg_compile_expr(
                state, statement->extra.for_statement->after, 1);
            tacc_cg_pop(state);
            tacc_assert(
                ASSERT_ICE,
                tacc_cg_stack_is_empty(state),
                "stack not fully consumed by end of for after-expression");
        }
        tacc_target_cg_branch(state, label_start);
        tacc_target_cg_emit_label(state, label_end);
        break;

    case STMT_LABEL_NAMED:
        tacc_target_cg_emit_named_label(state, statement->extra.label.label);
        tacc_cg_compile_stmt(state, statement->extra.label.inner);
        break;

    case STMT_GOTO:
        tacc_target_cg_branch_named_label(state, statement->extra.goto_label);
        break;

    case STMT_CASE:
        tacc_assert(ASSERT_DIAG,
                    tacc_cg_switch_list_len(state->switch_stack) > 0,
                    "case <n>: outside a switch");
        curr_switch_entry = tacc_cg_switch_list_get(
            state->switch_stack,
            tacc_cg_switch_list_len(state->switch_stack) - 1);
        switch_case = tacc_cg_switch_case_new();
        val = tacc_expr_const_eval(
            statement->extra.switch_case.expr, state->eval_ctx, 1);
        tacc_assert(ASSERT_DIAG,
                    val != NULL,
                    "case discriminator is not an integer constant");
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_integral(val->type),
                    "case discriminator is not an integer constant");
        switch_case->label = tacc_target_cg_emit_label(state, 0);
        switch_case->discriminator = val;
        tacc_cg_switch_case_list_push(curr_switch_entry->content->cases,
                                      switch_case);
        tacc_cg_compile_stmt(state, statement->extra.switch_case.inner);

        break;
    case STMT_DEFAULT:
        tacc_assert(ASSERT_DIAG,
                    tacc_cg_switch_list_len(state->switch_stack) > 0,
                    "default: outside a switch");
        curr_switch_entry = tacc_cg_switch_list_get(
            state->switch_stack,
            tacc_cg_switch_list_len(state->switch_stack) - 1);
        curr_switch_entry->content->default_label =
            tacc_target_cg_emit_label(state, 0);
        break;

    case STMT_SWITCH:
        /* label for break; */
        label_end = tacc_cg_new_label(state);

        tacc_cg_compile_expr(state, statement->extra.details->controlling, 1);
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_integral(tacc_cg_top_type(state)),
                    "switch controlling expression must have integral type");

        /*
         * Ensure nothing can be in scratch at this time; otherwise
         * alloc_persistent could overflow into that scratch allocation.
         */
        top = tacc_cg_get_top(state);
        tacc_assert(
            ASSERT_ICE,
            tacc_slot_list_len(state->stack) == 1,
            "too many values in flight when compiling switch discriminator");
        ty = top->ty;
        controlling_expr_scratch_offset = tacc_cg_alloc_persistent(state, ty);
        tacc_cg_slot_scratchify(state, top, controlling_expr_scratch_offset);
        top = NULL;
        tacc_cg_pop(state);

        /* label to switch decision */
        label_continue = tacc_target_cg_branch(state, 0);

        tacc_label_list_push(state->break_stack, label_end);
        tacc_cg_switch_list_push(state->switch_stack, tacc_cg_switch_new());
        tacc_cg_compile_stmt(state, statement->extra.details->body);
        tacc_label_list_pop(state->break_stack);
        tacc_target_cg_branch(state, label_end);

        tacc_target_cg_emit_label(state, label_continue);
        tacc_cg_end_switch(state, controlling_expr_scratch_offset, ty);
        tacc_cg_switch_free(tacc_cg_switch_list_pop(state->switch_stack));

        tacc_target_cg_emit_label(state, label_end);
        break;
    }
    tacc_assert(ASSERT_ICE,
                tacc_cg_stack_is_empty(state),
                "stack not fully consumed by end of body member");

    /*
     * safe to reset scratch allocations
     * TODO: reset/reduce stack frame usage even if switches are in flight
     */
    state->scratch_allocation_size = 0;
}

static void tacc_cg_compile_body_member(struct tacc_cg_state *state,
                                        struct tacc_compound_member *member) {
    if (member->kind == COMPOUND_MEMBER_DECL) {
        tacc_cg_decl(state, member->member.declaration);
        return;
    }
    tacc_cg_compile_stmt(state, member->member.statement);
}

static void tacc_cg_compile_compound_member_list(
    struct tacc_cg_state *state, struct tacc_compound_member_list *list) {
    size_t i;
    struct tacc_compound_member_list_entry *entry;

    for (i = 0; i < tacc_compound_member_list_len(list); i = i + 1) {
        entry = tacc_compound_member_list_get(list, i);
        tacc_cg_compile_body_member(state, entry->content);
    }
}

void tacc_cg_compile_function(struct tacc_cg_state *state,
                              struct tacc_funcdef *func_def,
                              struct tacc_function_type *func_type) {
    size_t i;
    uint32_t param_name;
    struct tacc_declarator *declarator;
    struct tacc_function_param_list *param_list;
    struct tacc_function_param_list_entry *param_entry;
    struct tacc_type_list_entry *param_type_entry;
    struct tacc_callitf_part_list_entry *itf_part_entry;

    state->func_type = func_type;
    state->interface = tacc_target_callitf_from_params(
        state->compiler->namespaces->basic_types, func_type);
    state->func_name = tacc_declarator_name(func_def->func_declaration);
    state->persistent_alloc_size = (size_t) (state->interface->frame_offset);
    state->stack_alloc_high_water_mark =
        (size_t) (state->interface->frame_offset);

    declarator = func_def->innermost_declarator;
    if (declarator->extra.func_decl->param_list_kind == FUNCPARAM_LIST ||
        declarator->extra.func_decl->param_list_kind == FUNCPARAM_LIST_VARARG) {
        param_list = declarator->extra.func_decl->param_list.modern_params;
        for (i = 0;
             i < tacc_callitf_part_list_len(state->interface->param_parts);
             i = i + 1) {
            itf_part_entry =
                tacc_callitf_part_list_get(state->interface->param_parts, i);
            if (itf_part_entry->content->offset_from_param_start != 0) {
                /* this stack variable allocated earlier */
                continue;
            }

            param_entry = tacc_function_param_list_get(
                param_list, itf_part_entry->content->param_idx);
            param_type_entry = tacc_type_list_get(
                func_type->param_types, itf_part_entry->content->param_idx);
            param_name = tacc_declarator_name(param_entry->content->decl);

            if (itf_part_entry->content->place.kind == CALLITF_PLACE_STACK) {
                tacc_cg_add_variable(
                    state,
                    param_type_entry->content,
                    param_name,
                    itf_part_entry->content->place.extra.stack.offset);
            } else {
                tacc_cg_alloc_variable(
                    state, param_type_entry->content, param_name);
            }

            tacc_ident_list_push(state->param_names, param_name);
        }
    }
    tacc_cg_compile_compound_member_list(state, func_def->statements);
}

static void tacc_cg_slot_scratchify(struct tacc_cg_state *state,
                                    struct tacc_slot *slot,
                                    int offset) {
    switch (slot->place_kind) {
    case PLACE_NONE:
        tacc_assert(ASSERT_ICE, 0, "cannot scratchify a void value");
        break;
    case PLACE_REGISTER:
        tacc_target_cg_store_reg_to_scratch(
            state, offset, slot->place.reg, slot->ty);
        break;
    case PLACE_REGISTER_PAIR:
        tacc_target_cg_store_reg_pair_to_scratch(
            state, offset, slot->place.pair.reg, slot->place.pair.reg_2);
        break;
    case PLACE_SCRATCH:
        if (slot->place.offset == offset) {
            break;
        }
        tacc_target_cg_memcpy(state,
                              MEMBASE_FP,
                              (uint32_t) (slot->place.offset),
                              MEMBASE_FP,
                              (uint32_t) (offset),
                              tacc_type_size(slot->ty),
                              tacc_type_alignment_p2(slot->ty));
        break;
    case PLACE_FLOAT_REGISTER:
        tacc_target_cg_store_f_reg_to_scratch(
            state, offset, slot->place.reg, slot->ty);
        break;
    }
}

void tacc_cg_slot_spill(struct tacc_cg_state *state, struct tacc_slot *slot) {
    int offset;

    if (slot->place_kind == PLACE_SCRATCH || slot->place_kind == PLACE_NONE) {
        return;
    }
    offset = tacc_cg_alloc_scratch(
        state, tacc_type_size(slot->ty), tacc_type_alignment_p2(slot->ty));
    tacc_cg_slot_scratchify(state, slot, offset);
    slot->place_kind = PLACE_SCRATCH;
    slot->place.offset = offset;
}

struct tacc_slot *tacc_cg_get_top(struct tacc_cg_state *state) {
    struct tacc_slot_list_entry *entry;

    entry =
        tacc_slot_list_get(state->stack, tacc_slot_list_len(state->stack) - 1);

    return entry->content;
}

struct tacc_slot *tacc_cg_get_over(struct tacc_cg_state *state) {
    struct tacc_slot_list_entry *entry;

    entry =
        tacc_slot_list_get(state->stack, tacc_slot_list_len(state->stack) - 2);

    return entry->content;
}

void tacc_cg_pop(struct tacc_cg_state *state) {
    tacc_slot_free(tacc_slot_list_pop(state->stack));
}

void tacc_cg_dup(struct tacc_cg_state *state) { tacc_target_cg_dup(state); }

void tacc_cg_swap(struct tacc_cg_state *state) {
    struct tacc_slot *top;
    struct tacc_slot *over;

    top = tacc_slot_list_pop(state->stack);
    over = tacc_slot_list_pop(state->stack);

    tacc_slot_list_push(state->stack, top);
    tacc_slot_list_push(state->stack, over);
}

void tacc_cg_rot(struct tacc_cg_state *state) {
    struct tacc_slot *top;
    struct tacc_slot *over;
    struct tacc_slot *third;

    top = tacc_slot_list_pop(state->stack);
    over = tacc_slot_list_pop(state->stack);
    third = tacc_slot_list_pop(state->stack);

    tacc_slot_list_push(state->stack, over);
    tacc_slot_list_push(state->stack, top);
    tacc_slot_list_push(state->stack, third);
}

tacc_bool tacc_cg_stack_is_empty(struct tacc_cg_state *state) {
    return tacc_slot_list_len(state->stack) == 0;
}

void tacc_slot_free(struct tacc_slot *slot) { tacc_free(slot); }

static struct tacc_slot *tacc_slot_new(void) {
    struct tacc_slot *slot;

    slot = tacc_malloc(sizeof(struct tacc_slot));
    slot->place_kind = PLACE_REGISTER;
    slot->place.reg = 0;
    slot->ty = NULL;

    return slot;
}

void tacc_cg_push_reg(struct tacc_cg_state *state,
                      uint32_t reg,
                      struct tacc_type *ty) {
    struct tacc_slot *slot;

    slot = tacc_slot_new();
    slot->place_kind = PLACE_REGISTER;
    slot->place.reg = reg;
    slot->ty = ty;

    tacc_slot_list_push(state->stack, slot);
}
void tacc_cg_push_freg(struct tacc_cg_state *state,
                       uint32_t reg,
                       struct tacc_type *ty) {
    struct tacc_slot *slot;

    slot = tacc_slot_new();
    slot->place_kind = PLACE_FLOAT_REGISTER;
    slot->place.reg = reg;
    slot->ty = ty;

    tacc_slot_list_push(state->stack, slot);
}
void tacc_cg_push_scratch(struct tacc_cg_state *state,
                          int offset,
                          struct tacc_type *ty) {
    struct tacc_slot *slot;

    slot = tacc_slot_new();
    slot->place_kind = PLACE_SCRATCH;
    slot->place.offset = offset;
    slot->ty = ty;

    tacc_slot_list_push(state->stack, slot);
}
void tacc_cg_push_reg_pair(struct tacc_cg_state *state,
                           uint32_t reg,
                           uint32_t reg_2,
                           struct tacc_type *ty) {
    struct tacc_slot *slot;

    slot = tacc_slot_new();
    slot->place_kind = PLACE_REGISTER_PAIR;
    slot->place.pair.reg = reg;
    slot->place.pair.reg_2 = reg_2;
    slot->ty = ty;

    tacc_slot_list_push(state->stack, slot);
}
void tacc_cg_push_void(struct tacc_cg_state *state) {
    struct tacc_slot *slot;

    slot = tacc_slot_new();
    slot->place_kind = PLACE_NONE;
    slot->ty = tacc_cg_basic_type(state, TYK_VOID);

    tacc_slot_list_push(state->stack, slot);
}

uint32_t tacc_target_cg_alloc_reg(struct tacc_cg_state *state,
                                  uint32_t desired_registers) {
    size_t i;
    size_t oldest_matching;
    tacc_bool found_matching;
    uint32_t occupied_registers;
    uint32_t available;
    struct tacc_slot_list_entry *slot_entry;
    uint32_t reg_chosen;

    /* steal slot from oldest stack entry that uses a desirable register */
    found_matching = 0;
    occupied_registers = 0;
    oldest_matching = 0;
    for (i = 0; i < tacc_slot_list_len(state->stack); i = i + 1) {
        slot_entry = tacc_slot_list_get(state->stack, i);
        if (slot_entry->content->place_kind == PLACE_REGISTER) {
            if ((slot_entry->content->place.reg & desired_registers) != 0) {
                if (!found_matching) {
                    found_matching = 1;
                    oldest_matching = i;
                }
            }
            occupied_registers =
                occupied_registers | slot_entry->content->place.reg;
        } else if (slot_entry->content->place_kind == PLACE_REGISTER_PAIR) {
            if (((slot_entry->content->place.pair.reg |
                  slot_entry->content->place.pair.reg_2) &
                 desired_registers) != 0) {
                if (!found_matching) {
                    found_matching = 1;
                    oldest_matching = i;
                }
            }
            occupied_registers = occupied_registers |
                                 slot_entry->content->place.pair.reg |
                                 slot_entry->content->place.pair.reg_2;
        }
    }
    if ((occupied_registers & desired_registers) == desired_registers) {
        /* every desired register is already taken. spill and steal */
        slot_entry = tacc_slot_list_get(state->stack, oldest_matching);
        reg_chosen = slot_entry->content->place.reg;
        tacc_cg_slot_spill(state, slot_entry->content);
    } else {
        available = desired_registers & ~(occupied_registers);
        reg_chosen = available & (-available);
    }
    return reg_chosen;
}

uint32_t tacc_target_cg_alloc_freg(struct tacc_cg_state *state,
                                   uint32_t desired_registers) {
    size_t i;
    size_t oldest_matching;
    tacc_bool found_matching;
    uint32_t occupied_registers;
    uint32_t available;
    struct tacc_slot_list_entry *slot_entry;
    uint32_t reg_chosen;

    /* steal slot from oldest stack entry that uses a desirable register */
    found_matching = 0;
    occupied_registers = 0;
    oldest_matching = 0;
    for (i = 0; i < tacc_slot_list_len(state->stack); i = i + 1) {
        slot_entry = tacc_slot_list_get(state->stack, i);
        if (slot_entry->content->place_kind == PLACE_FLOAT_REGISTER) {
            if ((slot_entry->content->place.reg & desired_registers) != 0) {
                if (!found_matching) {
                    found_matching = 1;
                    oldest_matching = i;
                }
                occupied_registers =
                    occupied_registers | slot_entry->content->place.reg;
            }
        }
    }
    if ((occupied_registers & desired_registers) == desired_registers) {
        /* every desired register is already taken. spill and steal */
        slot_entry = tacc_slot_list_get(state->stack, oldest_matching);
        reg_chosen = slot_entry->content->place.reg;
        tacc_cg_slot_spill(state, slot_entry->content);
    } else {
        available = desired_registers & ~(occupied_registers);
        reg_chosen = available & (-available);
    }
    return reg_chosen;
}

void tacc_cg_state_free(struct tacc_cg_state *state) {
    tacc_target_cg_state_free(state->target_state);
    tacc_dynstring_free(state->code_buffer);
    tacc_dynstring_free(state->prelude_buffer);
    tacc_ident_list_free(state->param_names);
    tacc_free(state->param_names);
    tacc_local_var_map_free(state->locals);
    tacc_free(state->locals);
    tacc_slot_list_free(state->stack);
    tacc_free(state->stack);
    tacc_callitf_free(state->interface);
    tacc_label_list_free(state->break_stack);
    tacc_free(state->break_stack);
    tacc_label_list_free(state->continue_stack);
    tacc_free(state->continue_stack);
    tacc_cg_switch_list_free(state->switch_stack);
    tacc_free(state->switch_stack);
    tacc_global_object_map_free(state->eval_ctx->local_objects);
    tacc_free(state->eval_ctx->local_objects);
    tacc_free(state->eval_ctx);

    tacc_free(state);
}

static void tacc_cg_ensure_slot_is_pair(struct tacc_cg_state *state,
                                        struct tacc_slot *slot,
                                        uint32_t *lo_reg,
                                        uint32_t *hi_reg) {
    int offset;
    tacc_bool lo_is_ok;
    tacc_bool hi_is_ok;
    tacc_bool swap_makes_low_ok;
    tacc_bool swap_makes_high_ok;

    if (slot->place_kind == PLACE_SCRATCH) {
        offset = slot->place.offset;
        *lo_reg = tacc_target_cg_alloc_reg(state, *lo_reg);
        *hi_reg = tacc_target_cg_alloc_reg(state, *hi_reg & ~(*lo_reg));

        tacc_target_cg_load_scratch_pair(
            state, offset, *lo_reg, *hi_reg, slot->ty);

        slot->place.pair.reg = *lo_reg;
        slot->place.pair.reg_2 = *hi_reg;
        slot->place_kind = PLACE_REGISTER_PAIR;
        return;
    }

    tacc_assert(ASSERT_ICE,
                slot->place_kind == PLACE_REGISTER_PAIR,
                "expected register pair at stack top");

    lo_is_ok = (slot->place.pair.reg & *lo_reg) != 0;
    hi_is_ok = (slot->place.pair.reg_2 & *hi_reg) != 0;
    swap_makes_low_ok = (slot->place.pair.reg_2 & *lo_reg) != 0;
    swap_makes_high_ok = (slot->place.pair.reg & *hi_reg) != 0;

    if (lo_is_ok && hi_is_ok) {
        /* current register allocation satisfies request */
        *lo_reg = slot->place.pair.reg;
        *hi_reg = slot->place.pair.reg_2;
        return;
    }
    if (swap_makes_low_ok && swap_makes_high_ok) {
        /* swap permits the requested allocation */
        tacc_target_cg_xchg_reg_reg(
            state, slot->place.pair.reg_2, slot->place.pair.reg);
        *lo_reg = slot->place.pair.reg_2;
        *hi_reg = slot->place.pair.reg;
        slot->place.pair.reg = *lo_reg;
        slot->place.pair.reg_2 = *hi_reg;
        return;
    }
    if (lo_is_ok) {
        /*
         * low register has a suitable allocation, but we need to find a new
         * candidate for high register
         */
        *lo_reg = slot->place.pair.reg;
        tacc_assert(ASSERT_ICE,
                    (*hi_reg & ~(*lo_reg)) != 0,
                    "ensure_slot_is_pair: allocation is too hard");
        *hi_reg = tacc_target_cg_alloc_reg(state, *hi_reg & ~(*lo_reg));
        tacc_target_cg_move_reg_reg(state, slot->place.pair.reg_2, *hi_reg);
        slot->place.pair.reg_2 = *hi_reg;
        return;
    }
    if (hi_is_ok) {
        /*
         * high register has a suitable allocation, but we need to find a new
         * candidate for low register
         */
        *hi_reg = slot->place.pair.reg_2;
        tacc_assert(ASSERT_ICE,
                    (*lo_reg & ~(*hi_reg)) != 0,
                    "ensure_slot_is_pair: allocation is too hard");
        *lo_reg = tacc_target_cg_alloc_reg(state, *lo_reg & ~(*hi_reg));
        tacc_target_cg_move_reg_reg(state, slot->place.pair.reg, *lo_reg);
        slot->place.pair.reg = *lo_reg;
        return;
    }
    if (swap_makes_high_ok) {
        /* swap makes progress requested allocation */
        tacc_target_cg_xchg_reg_reg(
            state, slot->place.pair.reg_2, slot->place.pair.reg);
        *hi_reg = slot->place.pair.reg;
        slot->place.pair.reg = slot->place.pair.reg_2;
        slot->place.pair.reg_2 = *hi_reg;
        /*
         * hi_is_ok now holds and hi_reg is fixed; recurse to find a good value
         * for low reg
         */
        tacc_cg_ensure_slot_is_pair(state, slot, lo_reg, hi_reg);
        return;
    }
    if (swap_makes_low_ok) {
        /* swap makes progress requested allocation */
        tacc_target_cg_xchg_reg_reg(
            state, slot->place.pair.reg_2, slot->place.pair.reg);
        *lo_reg = slot->place.pair.reg_2;
        slot->place.pair.reg_2 = slot->place.pair.reg;
        slot->place.pair.reg = *lo_reg;
        /*
         * lo_is_ok now holds and lo_reg is fixed; recurse to find a good value
         * for high reg
         */
        tacc_cg_ensure_slot_is_pair(state, slot, lo_reg, hi_reg);
        return;
    }

    tacc_assert(
        ASSERT_ICE,
        ((*lo_reg | *hi_reg) &
         (slot->place.pair.reg | slot->place.pair.reg_2)) == 0,
        "ensure_slot_is_pair: allocation is too hard (assumption of disjointness violated)");
    *lo_reg = tacc_target_cg_alloc_reg(state, *lo_reg);
    *hi_reg = tacc_target_cg_alloc_reg(state, *hi_reg);
    tacc_target_cg_move_reg_reg(state, slot->place.pair.reg, *lo_reg);
    tacc_target_cg_move_reg_reg(state, slot->place.pair.reg_2, *hi_reg);
    slot->place.pair.reg = *lo_reg;
    slot->place.pair.reg_2 = *hi_reg;
}

void tacc_cg_ensure_top_is_pair(struct tacc_cg_state *state,
                                uint32_t *lo_reg,
                                uint32_t *hi_reg) {
    struct tacc_slot *slot;

    slot = tacc_cg_get_top(state);

    tacc_cg_ensure_slot_is_pair(state, slot, lo_reg, hi_reg);
}

void tacc_cg_ensure_over_is_pair(struct tacc_cg_state *state,
                                 uint32_t *lo_reg,
                                 uint32_t *hi_reg) {
    struct tacc_slot *slot;

    slot = tacc_cg_get_over(state);

    tacc_cg_ensure_slot_is_pair(state, slot, lo_reg, hi_reg);
}

static uint32_t tacc_cg_ensure_reg(struct tacc_cg_state *state,
                                   struct tacc_slot *slot,
                                   uint32_t regs_ok) {
    uint32_t reg;
    uint32_t old_reg;

    if (slot->place_kind == PLACE_SCRATCH) {
        reg = tacc_target_cg_alloc_reg(state, regs_ok);
        tacc_target_cg_load_scratch_part(
            state, slot->place.offset, reg, slot->ty);
        slot->place_kind = PLACE_REGISTER;
        slot->place.reg = reg;
        return reg;
    }

    tacc_assert(ASSERT_TODO,
                slot->place_kind == PLACE_REGISTER,
                "expected register at stack top");
    old_reg = slot->place.reg;
    if ((old_reg & regs_ok) != 0) {
        return old_reg;
    }
    reg = tacc_target_cg_alloc_reg(state, regs_ok);
    tacc_target_cg_move_reg_reg(state, old_reg, reg);
    slot->place.reg = reg;
    return reg;
}

static uint32_t tacc_cg_ensure_freg(struct tacc_cg_state *state,
                                    struct tacc_slot *slot,
                                    uint32_t regs_ok) {
    uint32_t reg;
    uint32_t old_reg;

    if (slot->place_kind == PLACE_SCRATCH) {
        reg = tacc_target_cg_alloc_freg(state, regs_ok);
        tacc_target_cg_load_scratch_part(
            state, slot->place.offset, reg, slot->ty);
        slot->place_kind = PLACE_FLOAT_REGISTER;
        slot->place.reg = reg;
        return reg;
    }

    tacc_assert(ASSERT_TODO,
                slot->place_kind == PLACE_FLOAT_REGISTER,
                "expected register at stack top");
    old_reg = slot->place.reg;
    if ((old_reg & regs_ok) != 0) {
        return old_reg;
    }
    reg = tacc_target_cg_alloc_freg(state, regs_ok);
    tacc_target_cg_move_f_reg_reg(state, old_reg, reg, slot->ty);
    slot->place.reg = reg;
    return reg;
}

uint32_t tacc_cg_ensure_top_is_single(struct tacc_cg_state *state,
                                      uint32_t regs_ok) {
    struct tacc_slot *slot;

    slot = tacc_cg_get_top(state);

    return tacc_cg_ensure_reg(state, slot, regs_ok);
}

uint32_t tacc_cg_ensure_over_is_single(struct tacc_cg_state *state,
                                       uint32_t regs_ok) {
    struct tacc_slot *slot;

    slot = tacc_cg_get_over(state);

    return tacc_cg_ensure_reg(state, slot, regs_ok);
}

int tacc_cg_ensure_top_is_scratch(struct tacc_cg_state *state) {
    struct tacc_slot *slot;

    slot = tacc_cg_get_top(state);

    tacc_assert(ASSERT_ICE,
                slot->place_kind == PLACE_SCRATCH,
                "expected scratch at stack top");
    return slot->place.offset;
}

uint32_t tacc_cg_ensure_top_is_single_f(struct tacc_cg_state *state,
                                        uint32_t regs_ok) {
    struct tacc_slot *slot;

    slot = tacc_cg_get_top(state);

    return tacc_cg_ensure_freg(state, slot, regs_ok);
}

uint32_t tacc_cg_ensure_over_is_single_f(struct tacc_cg_state *state,
                                         uint32_t regs_ok) {
    struct tacc_slot *slot;

    slot = tacc_cg_get_over(state);

    return tacc_cg_ensure_freg(state, slot, regs_ok);
}

void tacc_cg_finalize(struct tacc_cg_state *state) {
    tacc_cg_output(state, "\n.L%u_epilog:", state->func_name);
    tacc_target_cg_finalize(state);
}

static void tacc_cg_update_stack_alloc_high_w_m(struct tacc_cg_state *state) {
    size_t new_alloc_size;

    new_alloc_size =
        state->persistent_alloc_size + state->scratch_allocation_size;
    if (new_alloc_size > state->stack_alloc_high_water_mark) {
        state->stack_alloc_high_water_mark = new_alloc_size;
    }
}

int tacc_cg_alloc_persistent(struct tacc_cg_state *state,
                             struct tacc_type *ty) {
    size_t size;
    size_t align;
    int offset;

    size = tacc_type_size(ty);
    align = tacc_type_alignment_p2(ty);
    state->persistent_alloc_size =
        tacc_align_up(state->persistent_alloc_size, align);
    state->scratch_allocation_size =
        tacc_align_up(state->scratch_allocation_size, align);
    state->persistent_alloc_size = state->persistent_alloc_size + size;
    if (state->interface->frame_grows_upward) {
        offset = ((int) (state->persistent_alloc_size - size));
    } else {
        offset = -((int) (state->persistent_alloc_size));
    }
    tacc_cg_update_stack_alloc_high_w_m(state);

    return offset;
}

struct tacc_local_var *tacc_cg_alloc_variable(struct tacc_cg_state *state,
                                              struct tacc_type *ty,
                                              uint32_t name_ref) {
    return tacc_cg_add_variable(
        state, ty, name_ref, tacc_cg_alloc_persistent(state, ty));
}

int tacc_cg_alloc_scratch(struct tacc_cg_state *state,
                          size_t size,
                          size_t alignment_p2) {
    size_t actual_size;
    int offset;

    if (size < 8) {
        /* ensure at least register sized unit is always stored */
        actual_size = 8;
    } else {
        actual_size = size;
    }

    tacc_assert(ASSERT_DIAG,
                alignment_p2 <= 4,
                "scratch alignment %d exceeds stack alignment of 16",
                alignment_p2);
    state->persistent_alloc_size =
        tacc_align_up(state->persistent_alloc_size, alignment_p2);
    state->scratch_allocation_size =
        tacc_align_up(state->scratch_allocation_size, alignment_p2);
    if (state->interface->frame_grows_upward) {
        state->scratch_allocation_size =
            state->scratch_allocation_size + actual_size;
        offset = (int) (state->persistent_alloc_size +
                        state->scratch_allocation_size - actual_size);
    } else {
        state->scratch_allocation_size =
            state->scratch_allocation_size + actual_size;
        offset = -((int) (state->scratch_allocation_size +
                          state->persistent_alloc_size));
    }
    tacc_cg_update_stack_alloc_high_w_m(state);

    return offset;
}

struct tacc_local_var *tacc_local_var_new(void) {
    struct tacc_local_var *var;

    var = tacc_malloc(sizeof(struct tacc_local_var));
    var->name_ref = 0;
    var->ty = NULL;
    var->offset = 0;

    return var;
}

void tacc_local_var_free(struct tacc_local_var *var) { tacc_free(var); }

void tacc_cg_copy_param(struct tacc_cg_state *state,
                        struct tacc_callitf_part *param,
                        struct tacc_local_var *locvar) {
    switch (param->place.kind) {
    case CALLITF_PLACE_REGISTER:
        tacc_target_cg_store_reg_to_scratch(
            state,
            (int) (param->offset_from_param_start) + locvar->offset,
            param->place.extra.reg.reg,
            param->access_as_type);
        break;
    case CALLITF_PLACE_FLOAT_REGISTER:
        tacc_target_cg_store_f_reg_to_scratch(
            state,
            (int) (param->offset_from_param_start) + locvar->offset,
            param->place.extra.reg.reg,
            param->access_as_type);
        break;
    case CALLITF_PLACE_STACK:
        /* skip */
        break;
    case CALLITF_PLACE_BYREF_REGISTER:
        tacc_target_cg_memcpy(state,
                              MEMBASE_REG,
                              param->place.extra.reg.reg,
                              MEMBASE_FP,
                              (uint32_t) (param->offset_from_param_start) +
                                  (uint32_t) (locvar->offset),
                              tacc_type_size(param->access_as_type),
                              tacc_type_alignment_p2(param->access_as_type));
        break;
    case CALLITF_PLACE_FIRST_TARGET_SPECIAL:
        tacc_target_cg_copy_param(state, param, locvar);
        break;
    }
}

int tacc_cg_new_label(struct tacc_cg_state *state) {
    state->label_counter = state->label_counter + 1;
    return state->label_counter;
}

char *tacc_cg_func_name_as_str(struct tacc_cg_state *state) {
    return tacc_dynstring_as_str(
        tacc_get_name(state->compiler->namespaces, state->func_name));
}
