#include "target/call_itf.h"
#include "call_itf.h"
#include "target/aarch64-linux/registers.h"
#include "type.h"
#include "util.h"

struct tacc_callitf_state {
    uint32_t int_regs_used;
    uint32_t float_regs_used;
    uint32_t used_stack;
};

static uint32_t tacc_callitf_areg(uint32_t index) {
    switch (index) {
    case 0:
        return REG_X0;
    case 1:
        return REG_X1;
    case 2:
        return REG_X2;
    case 3:
        return REG_X3;
    case 4:
        return REG_X4;
    case 5:
        return REG_X5;
    case 6:
        return REG_X6;
    case 7:
        return REG_X7;
    default:
        tacc_assert(ASSERT_ICE, 0, "impossible areg %d", index);
        return 0;
    }
}

static uint32_t tacc_callitf_float_areg(uint32_t index) {
    switch (index) {
    case 0:
        return REGF_V0;
    case 1:
        return REGF_V1;
    case 2:
        return REGF_V2;
    case 3:
        return REGF_V3;
    case 4:
        return REGF_V4;
    case 5:
        return REGF_V5;
    case 6:
        return REGF_V6;
    case 7:
        return REGF_V7;
    default:
        tacc_assert(ASSERT_ICE, 0, "impossible areg %d", index);
        return 0;
    }
}
static void tacc_target_callitf_struct_arg(struct tacc_type *arg_type,
                                           struct tacc_callitf_state *state,
                                           struct tacc_callitf_part_list *parts,
                                           size_t param_idx) {
    struct tacc_callitf_part *part;

    tacc_assert(ASSERT_TODO,
                arg_type->extra.structure->size > 16,
                "callitf for structs smaller than 16 bytes");
    part = tacc_callitf_part_new();
    part->param_idx = param_idx;
    part->access_as_type = arg_type;
    part->offset_from_param_start = 0;
    if (state->int_regs_used < 8) {
        part->place.kind = CALLITF_PLACE_BYREF_REGISTER;
        part->place.extra.reg.reg = tacc_callitf_areg(state->int_regs_used);
        state->int_regs_used = state->int_regs_used + 1;
    } else {
        tacc_assert(ASSERT_TODO, 0, "PLACE_BYREF_STACK");
    }
    tacc_callitf_part_list_push(parts, part);
}

static void
tacc_target_callitf_parts_from_arg(struct tacc_type *arg_type,
                                   struct tacc_callitf_state *state,
                                   struct tacc_callitf_part_list *parts,
                                   size_t param_idx) {
    struct tacc_callitf_part *part;

    switch (arg_type->kind) {
    case TYK_BOOL:
    case TYK_CHAR:
    case TYK_UCHAR:
    case TYK_SCHAR:
    case TYK_USHORT:
    case TYK_SSHORT:
    case TYK_UINT:
    case TYK_SINT:
    case TYK_ENUM:
    case TYK_ULONG:
    case TYK_SLONG:
    case TYK_ULONGLONG:
    case TYK_SLONGLONG:
    case TYK_PTR:
        part = tacc_callitf_part_new();
        part->param_idx = param_idx;
        part->access_as_type = arg_type;
        if (state->int_regs_used < 8) {
            part->place.kind = CALLITF_PLACE_REGISTER;
            part->place.extra.reg.reg = tacc_callitf_areg(state->int_regs_used);
            state->int_regs_used = state->int_regs_used + 1;
        } else {
            part->place.kind = CALLITF_PLACE_STACK;
            part->place.extra.stack.offset = (int) (state->used_stack);
            part->place.extra.stack.align_p2 = 3;
            part->place.extra.stack.size = 8;
            state->used_stack = state->used_stack + 8;
        }
        tacc_callitf_part_list_push(parts, part);
        break;
    case TYK_FLOAT:
    case TYK_DOUBLE:
    case TYK_LONGDOUBLE:
        part = tacc_callitf_part_new();
        part->param_idx = param_idx;
        part->access_as_type = arg_type;
        if (state->float_regs_used < 8) {
            if (arg_type->kind == TYK_FLOAT || arg_type->kind == TYK_DOUBLE) {
                part->place.kind = CALLITF_PLACE_FLOAT_REGISTER;
            } else {
                part->place.kind = CALLITF_PLACE_FLOAT_Q_REGISTER;
            }
            part->place.extra.reg.reg =
                tacc_callitf_float_areg(state->float_regs_used);
            state->float_regs_used = state->float_regs_used + 1;
        } else {
            part->place.kind = CALLITF_PLACE_STACK;
            if (arg_type->kind == TYK_LONGDOUBLE) {
                state->used_stack =
                    (uint32_t) tacc_align_up(state->used_stack, 4);
                part->place.extra.stack.offset = (int) (state->used_stack);
                part->place.extra.stack.align_p2 = 4;
                part->place.extra.stack.size = 16;
                state->used_stack = state->used_stack + 16;
            } else {
                part->place.extra.stack.offset = (int) (state->used_stack);
                part->place.extra.stack.align_p2 = 3;
                part->place.extra.stack.size = 8;
                state->used_stack = state->used_stack + 8;
            }
        }
        tacc_callitf_part_list_push(parts, part);
        break;
    case TYK_ARRAY:
    case TYK_INCOMPLETE_ARRAY:
    case TYK_VLA:
    case TYK_DECAYING_VLA:
    case TYK_FN:
    case TYK_LVALUE:
        tacc_assert(ASSERT_ICE, 0, "unnormalized function param type");
        break;
    case TYK_STRUCT:
        tacc_target_callitf_struct_arg(arg_type, state, parts, param_idx);
        break;
    case TYK_UNION:
        tacc_assert(
            ASSERT_TODO, 0, "call interface for struct/union on aarch64");
        break;
    case TYK_VOID:
        tacc_assert(ASSERT_DIAG, 0, "function cannot take void as parameter");
        break;
    }
}

static struct tacc_callitf *tacc_target_callitf_begin(
    struct tacc_callitf_state *state, struct tacc_function_type *ty) {
    struct tacc_callitf *ret;

    ret = tacc_callitf_new();
    ret->frame_grows_upward = 1;
    if (ty->is_vararg) {
        ret->frame_offset = 224;
    } else {
        ret->frame_offset = 16;
    }
    state->used_stack = 0;
    state->int_regs_used = 0;
    state->float_regs_used = 0;

    switch (ty->return_type->kind) {
    case TYK_CHAR:
    case TYK_UCHAR:
    case TYK_SCHAR:
    case TYK_BOOL:
    case TYK_USHORT:
    case TYK_SSHORT:
    case TYK_UINT:
    case TYK_SINT:
    case TYK_ENUM:
    case TYK_ULONG:
    case TYK_SLONG:
    case TYK_ULONGLONG:
    case TYK_SLONGLONG:
    case TYK_PTR:
        ret->retval_kind = CALLITF_RETVAL_REGISTER;
        ret->retval_reg = REG_X0;
        break;
    case TYK_FLOAT:
    case TYK_DOUBLE:
        ret->retval_kind = CALLITF_RETVAL_FLOAT_REGISTER;
        ret->retval_reg = REGF_V0;
        break;
    case TYK_LONGDOUBLE:
        ret->retval_kind = CALLITF_RETVAL_FLOAT_Q_REGISTER;
        ret->retval_reg = REGF_V0;
        break;
    case TYK_VOID:
        ret->retval_kind = CALLITF_RETVAL_NONE;
        break;
    case TYK_STRUCT:
    case TYK_UNION:
        tacc_assert(ASSERT_TODO, 0, "returning struct/union on riscv64");
        break;
    case TYK_FN:
    case TYK_INCOMPLETE_ARRAY:
    case TYK_VLA:
    case TYK_DECAYING_VLA:
    case TYK_ARRAY:
    case TYK_LVALUE:
        tacc_assert(ASSERT_DIAG, 0, "invalid return type");
        break;
    }

    return ret;
}

static struct tacc_target_callitf *tacc_target_callitf_new(void) {
    struct tacc_target_callitf *itf;

    itf = tacc_malloc(sizeof(struct tacc_target_callitf));
    itf->used_stack = 0;
    itf->num_int_registers = 0;
    itf->num_vector_registers = 0;

    return itf;
}

struct tacc_callitf *tacc_target_callitf_from_params(
    struct tacc_type_list *basic_types, struct tacc_function_type *ty) {
    struct tacc_callitf *ret;
    struct tacc_callitf_state state;
    struct tacc_type_list_entry *ty_entry;
    size_t i;

    TACC_UNUSED(basic_types);
    ret = tacc_target_callitf_begin(&state, ty);

    for (i = 0; i < tacc_type_list_len(ty->param_types); i = i + 1) {
        ty_entry = tacc_type_list_get(ty->param_types, i);
        tacc_target_callitf_parts_from_arg(
            ty_entry->content, &state, ret->param_parts, i);
    }

    if (ty->is_vararg) {
        ret->target_extra = tacc_target_callitf_new();
        ret->target_extra->used_stack = state.used_stack;
        ret->target_extra->num_int_registers = (int) state.int_regs_used;
        ret->target_extra->num_vector_registers = (int) state.float_regs_used;
    }

    return ret;
}

struct tacc_callitf *
tacc_target_callitf_at_call_site(struct tacc_type_list *basic_types,
                                 struct tacc_function_type *ty,
                                 struct tacc_type_list *vararg_types) {
    struct tacc_callitf *ret;
    struct tacc_callitf_state state;
    struct tacc_type_list_entry *ty_entry;
    size_t i;
    size_t num_named_params;

    TACC_UNUSED(basic_types);
    ret = tacc_target_callitf_begin(&state, ty);

    if (ty->param_types != NULL) {
        num_named_params = tacc_type_list_len(ty->param_types);
        for (i = 0; i < num_named_params; i = i + 1) {
            ty_entry = tacc_type_list_get(ty->param_types, i);
            tacc_target_callitf_parts_from_arg(
                ty_entry->content, &state, ret->param_parts, i);
        }
    } else {
        num_named_params = 0;
    }
    if (vararg_types != NULL) {
        for (i = 0; i < tacc_type_list_len(vararg_types); i = i + 1) {
            ty_entry = tacc_type_list_get(vararg_types, i);
            tacc_target_callitf_parts_from_arg(ty_entry->content,
                                               &state,
                                               ret->param_parts,
                                               num_named_params + i);
        }
    }

    return ret;
}

void tacc_target_callitf_free(struct tacc_target_callitf *itf) {
    tacc_free(itf);
}
