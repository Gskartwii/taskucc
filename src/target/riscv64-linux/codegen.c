#include "codegen.h"
#include "compile.h"
#include "global_object.h"
#include "machine.h"
#include "predef_func.h"
#include "target/codegen.h"
#include "target/riscv64-linux/registers.h"
#include "type.h"
#include "util.h"

struct tacc_target_cg_state {
    int x;
};

struct tacc_target_cg_state *tacc_target_cg_state_new(void) {
    struct tacc_target_cg_state *state;

    state = tacc_malloc(sizeof(struct tacc_target_cg_state));

    return state;
}

static char *tacc_target_register_as_64(enum tacc_target_register reg) {
    switch (reg) {
    case REG_T0:
        return "t0";
    case REG_T1:
        return "t1";
    case REG_S1:
        return "s1";
    case REG_A0:
        return "a0";
    case REG_A1:
        return "a1";
    case REG_A2:
        return "a2";
    case REG_A3:
        return "a3";
    case REG_A4:
        return "a4";
    case REG_A5:
        return "a5";
    case REG_A6:
        return "a6";
    case REG_A7:
        return "a7";
    case REG_S2:
        return "s2";
    case REG_S3:
        return "s3";
    case REG_S4:
        return "s4";
    case REG_S5:
        return "s5";
    case REG_S6:
        return "s6";
    case REG_S7:
        return "s7";
    case REG_S8:
        return "s8";
    case REG_S9:
        return "s9";
    case REG_S10:
        return "s10";
    case REG_S11:
        return "s11";
    case REG_T3:
        return "t3";
    case REG_T4:
        return "t4";
    case REG_T5:
        return "t5";
    default:
        return "INVALID-64";
    }
}

static char *tacc_target_f_register_name(enum tacc_target_register_float reg) {
    switch (reg) {
    case REGF_T0:
        return "ft0";
    case REGF_T1:
        return "ft1";
    case REGF_T2:
        return "ft2";
    case REGF_T3:
        return "ft3";
    case REGF_T4:
        return "ft4";
    case REGF_T5:
        return "ft5";
    case REGF_T6:
        return "ft6";
    case REGF_T7:
        return "ft7";
    case REGF_S1:
        return "fs1";
    case REGF_A0:
        return "fa0";
    case REGF_A1:
        return "fa1";
    case REGF_A2:
        return "fa2";
    case REGF_A3:
        return "fa3";
    case REGF_A4:
        return "fa4";
    case REGF_A5:
        return "fa5";
    case REGF_A6:
        return "fa6";
    case REGF_A7:
        return "fa7";
    case REGF_S2:
        return "fs2";
    case REGF_S3:
        return "fs3";
    case REGF_S4:
        return "fs4";
    case REGF_S5:
        return "fs5";
    case REGF_S6:
        return "fs6";
    case REGF_S7:
        return "fs7";
    case REGF_S8:
        return "fs8";
    case REGF_S9:
        return "fs9";
    case REGF_S10:
        return "fs10";
    case REGF_S11:
        return "fs11";
    case REGF_T8:
        return "ft8";
    case REGF_T9:
        return "ft9";
    case REGF_T10:
        return "ft10";
    case REGF_T11:
        return "ft11";
    default:
        return "INVALID-F";
    }
}

void tacc_target_cg_int(struct tacc_cg_state *state, struct tacc_val *val) {
    enum tacc_target_register register_place;
    char *reg;
    size_t i;

    register_place = tacc_target_cg_alloc_reg(state, REG_VOLATILE);
    reg = tacc_target_register_as_64(register_place);
    tacc_cg_output(state, "\n\t li %s, 0x%x", reg, val->value.int_value->high);
    for (i = 0; i < 32; i = i + 4) {
        tacc_cg_output(
            state, "%x", (val->value.int_value->low >> (28 - i)) & 0xF);
    }

    tacc_cg_push_reg(state, register_place, val->type);
}

static void tacc_target_cg_off_from_x_to_t6(struct tacc_cg_state *state,
                                            const char *x,
                                            int offset) {
    uint32_t offset_adjust;

    offset_adjust = (uint32_t) offset + 2048;

    if (offset_adjust <= 4096) {
        tacc_cg_output(state, "\n\t addi t6, %s, %d", x, offset);
    } else {
        tacc_cg_output(state, "\n\t li t6, %d", offset);
        tacc_cg_output(state, "\n\t add t6, %s, t6", x);
    }
}

static void tacc_target_cg_off_to_t6(struct tacc_cg_state *state, int offset) {
    tacc_target_cg_off_from_x_to_t6(state, "s0", offset);
}

void tacc_target_cg_adjust_top_for_return(struct tacc_cg_state *state,
                                          struct tacc_callitf *itf) {
    int offset;
    if (itf->retval_kind == CALLITF_RETVAL_FLOAT_AS_INT_REGPAIR) {
        offset = tacc_cg_ensure_top_is_scratch(state);
        tacc_target_cg_off_to_t6(state, offset);
        tacc_cg_output(state,
                       "\n\t ld %s, (t6)",
                       tacc_target_register_as_64(itf->retval_reg));
        tacc_cg_output(state,
                       "\n\t ld %s, 8(t6)",
                       tacc_target_register_as_64(itf->retval_reg_2));
        return;
    }
    tacc_assert(ASSERT_ICE, 0, "unknown retval reg class");
}

void tacc_target_cg_jump_to_return(struct tacc_cg_state *state) {
    tacc_cg_output(state, "\n\t j .L%u_epilog", state->func_name);
}

void tacc_target_cg_prelude(struct tacc_compiler *compiler) {
    TACC_UNUSED(compiler);
}

void tacc_target_cg_state_free(struct tacc_target_cg_state *state) {
    tacc_free(state);
}

tacc_bool tacc_type_needs_reg_pair(struct tacc_type *ty) {
    TACC_UNUSED(ty);

    return 0;
}

void tacc_target_cg_narrow_top(struct tacc_cg_state *state,
                               struct tacc_type *to_type,
                               tacc_bool is_sext) {
    enum tacc_target_register top_reg;
    char *reg_name;
    size_t to_width;
    int width;

    top_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    to_width = tacc_type_bit_width(to_type);
    width = 64 - (int) to_width;
    reg_name = tacc_target_register_as_64(top_reg);
    tacc_cg_output(state, "\n\t slli %s, %s, %d", reg_name, reg_name, width);
    if (is_sext) {
        tacc_cg_output(
            state, "\n\t srai %s, %s, %d", reg_name, reg_name, width);
    } else {
        tacc_cg_output(
            state, "\n\t srli %s, %s, %d", reg_name, reg_name, width);
        if (to_width <= 32) {
            tacc_cg_output(state, "\n\t addiw %s, %s, 0", reg_name, reg_name);
        }
    }
}

void tacc_target_cg_ext_top(struct tacc_cg_state *state,
                            struct tacc_type *ty,
                            tacc_bool is_sext) {
    struct tacc_slot *slot;
    enum tacc_target_register top_reg;
    char *reg_name;
    size_t from_width;
    int width;

    TACC_UNUSED(ty);

    slot = tacc_cg_get_top(state);
    from_width = tacc_type_bit_width(slot->ty);
    top_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    width = 64 - (int) from_width;
    reg_name = tacc_target_register_as_64(top_reg);
    tacc_cg_output(state, "\n\t slli %s, %s, %d", reg_name, reg_name, width);
    if (is_sext) {
        tacc_cg_output(
            state, "\n\t srai %s, %s, %d", reg_name, reg_name, width);
    } else {
        tacc_cg_output(
            state, "\n\t srli %s, %s, %d", reg_name, reg_name, width);
        if (tacc_type_bit_width(ty) <= 32) {
            tacc_cg_output(state, "\n\t addiw %s, %s, 0", reg_name, reg_name);
        }
    }
}

void tacc_target_cg_move_reg_reg(struct tacc_cg_state *state,
                                 uint32_t from,
                                 uint32_t to) {
    char *reg_name;
    char *reg_name_2;

    reg_name = tacc_target_register_as_64(from);
    reg_name_2 = tacc_target_register_as_64(to);
    tacc_cg_output(state, "\n\t mv %s, %s", reg_name_2, reg_name);
}
void tacc_target_cg_move_f_reg_reg(struct tacc_cg_state *state,
                                   uint32_t from,
                                   uint32_t to,
                                   struct tacc_type *as_ty) {
    char *reg_name;
    char *reg_name_2;

    reg_name = tacc_target_f_register_name(from);
    reg_name_2 = tacc_target_f_register_name(to);
    if (as_ty->kind == TYK_DOUBLE) {
        tacc_cg_output(state, "\n\t fmv.d %s, %s", reg_name_2, reg_name);
    } else {
        tacc_cg_output(state, "\n\t fmv.s %s, %s", reg_name_2, reg_name);
    }
}

void tacc_target_cg_xchg_reg_reg(struct tacc_cg_state *state,
                                 uint32_t reg_a,
                                 uint32_t reg_b) {
    char *reg_name;
    char *reg_name_2;

    reg_name = tacc_target_register_as_64(reg_a);
    reg_name_2 = tacc_target_register_as_64(reg_b);

    tacc_cg_output(
        state, "\n\t xor %s, %s, %s", reg_name, reg_name, reg_name_2);
    tacc_cg_output(
        state, "\n\t xor %s, %s, %s", reg_name_2, reg_name, reg_name);
    tacc_cg_output(
        state, "\n\t xor %s, %s, %s", reg_name, reg_name, reg_name_2);
}

void tacc_target_cg_copy_param(struct tacc_cg_state *state,
                               struct tacc_callitf_part *in_place,
                               struct tacc_local_var *locvar_place) {
    TACC_UNUSED(state);
    TACC_UNUSED(in_place);
    TACC_UNUSED(locvar_place);
    tacc_assert(ASSERT_ICE, 0, "no special argument places");
}

void tacc_target_cg_finalize(struct tacc_cg_state *state) {
    struct tacc_callitf_part_list_entry *param_entry;
    struct tacc_ident_list_entry *param_ident_entry;
    struct tacc_local_var_map_entry *locvar_place;
    size_t i;
    int frame_pos;

    tacc_cg_enter_prelude(state);
    if (state->func_type->is_vararg) {
        frame_pos = -80;
        tacc_cg_output(state, "\n\t sd a0, -64(sp)");
        tacc_cg_output(state, "\n\t sd a1, -56(sp)");
        tacc_cg_output(state, "\n\t sd a2, -48(sp)");
        tacc_cg_output(state, "\n\t sd a3, -40(sp)");
        tacc_cg_output(state, "\n\t sd a4, -32(sp)");
        tacc_cg_output(state, "\n\t sd a5, -24(sp)");
        tacc_cg_output(state, "\n\t sd a6, -16(sp)");
        tacc_cg_output(state, "\n\t sd a7, -8(sp)");
        tacc_cg_output(state, "\n\t sd ra, -72(sp)");
        tacc_cg_output(state, "\n\t sd s0, -80(sp)");
        tacc_cg_output(state, "\n\t addi s0, sp, -64");
    } else {
        frame_pos = -16;
        tacc_cg_output(state, "\n\t sd ra, -8(sp)");
        tacc_cg_output(state, "\n\t sd s0, -16(sp)");
        tacc_cg_output(state, "\n\t mv s0, sp");
    }

    tacc_cg_output(state,
                   "\n\t li t6, -%d",
                   (int) (state->stack_alloc_high_water_mark + 0xF) & ~0xF);
    tacc_cg_output(state, "\n\t add sp, s0, t6");

    for (i = 0; i < tacc_callitf_part_list_len(state->interface->param_parts);
         i = i + 1) {
        param_entry =
            tacc_callitf_part_list_get(state->interface->param_parts, i);
        param_ident_entry = tacc_ident_list_get(
            state->param_names, param_entry->content->param_idx);
        locvar_place =
            tacc_local_var_map_get(state->locals, param_ident_entry->content);
        tacc_cg_copy_param(state, param_entry->content, locvar_place->content);
    }
    tacc_cg_leave_prelude(state);

    if (state->func_type->is_vararg) {
        tacc_cg_output(state, "\n\t addi sp, s0, 64");
    } else {
        tacc_cg_output(state, "\n\t mv sp, s0");
    }
    tacc_cg_output(state, "\n\t ld s0, %d(sp)", frame_pos);
    tacc_cg_output(state, "\n\t ld ra, %d(sp)", frame_pos + 8);
    tacc_cg_output(state, "\n\t ret");
}

void tacc_target_cg_deref_int(struct tacc_cg_state *state,
                              struct tacc_type *int_type) {
    struct tacc_slot *slot;
    size_t load_width;
    uint32_t reg;
    char *reg_name;
    char *addr_name;
    char *zext;

    slot = tacc_cg_get_top(state);
    load_width = tacc_type_bit_width(int_type);
    reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    reg_name = tacc_target_register_as_64(reg);
    addr_name = tacc_target_register_as_64(reg);
    zext = "";
    if (!tacc_type_is_signed(int_type)) {
        zext = "u";
    }

    switch (load_width) {
    case 8:
        tacc_cg_output(state, "\n\t lb%s %s, (%s)", zext, reg_name, addr_name);
        break;
    case 16:
        tacc_cg_output(state, "\n\t lh%s %s, (%s)", zext, reg_name, addr_name);
        break;
    case 32:
        tacc_cg_output(state, "\n\t lw %s, (%s)", reg_name, addr_name);
        break;
    case 64:
        tacc_cg_output(state, "\n\t ld %s, (%s)", reg_name, addr_name);
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "invalid load width %d", load_width);
    }
    slot->ty = int_type;
}
void tacc_target_cg_store_int(struct tacc_cg_state *state,
                              struct tacc_type *int_type) {
    size_t store_width;
    uint32_t reg;
    uint32_t addr_reg;
    char *reg_name;
    char *addr_name;

    store_width = tacc_type_bit_width(int_type);
    reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    addr_reg = tacc_cg_ensure_over_is_single(state, REG_VOLATILE & ~reg);
    addr_name = tacc_target_register_as_64(addr_reg);
    reg_name = tacc_target_register_as_64(reg);

    switch (store_width) {
    case 8:
        tacc_cg_output(state, "\n\t sb %s, (%s)", reg_name, addr_name);
        break;
    case 16:
        tacc_cg_output(state, "\n\t sh %s, (%s)", reg_name, addr_name);
        break;
    case 32:
        tacc_cg_output(state, "\n\t sw %s, (%s)", reg_name, addr_name);
        break;
    case 64:
        tacc_cg_output(state, "\n\t sd %s, (%s)", reg_name, addr_name);
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "invalid store width %d", store_width);
    }

    tacc_cg_pop(state);
    tacc_cg_pop(state);
}

void tacc_target_cg_addrof_var(struct tacc_cg_state *state,
                               int offset,
                               struct tacc_type *ty) {
    uint32_t reg;
    char *reg_name;

    reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE);

    reg_name = tacc_target_register_as_64(reg);
    tacc_target_cg_off_to_t6(state, offset);
    tacc_cg_output(state, "\n\t mv %s, t6", reg_name);
    tacc_cg_push_reg(
        state,
        reg,
        tacc_type_to_pointer(state->compiler->target->pointer_ty, ty, 1));
}

void tacc_target_cg_addrof_scratch(struct tacc_cg_state *state,
                                   uint32_t to_reg,
                                   int offset) {
    char *reg_name;

    reg_name = tacc_target_register_as_64(to_reg);
    tacc_target_cg_off_to_t6(state, offset);
    tacc_cg_output(state, "\n\t mv %s, t6", reg_name);
}

void tacc_target_cg_dup(struct tacc_cg_state *state) {
    struct tacc_slot *slot;
    uint32_t reg;
    uint32_t new_reg;

    slot = tacc_cg_get_top(state);
    reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    new_reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE & ~reg);
    tacc_target_cg_move_reg_reg(state, reg, new_reg);
    tacc_cg_push_reg(state, new_reg, slot->ty);
}

void tacc_target_cg_addrof_obj(struct tacc_cg_state *state,
                               struct tacc_global_object *object) {
    uint32_t reg;
    char *reg_name;
    struct tacc_string *symbol_name;

    reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE);
    reg_name = tacc_target_register_as_64(reg);
    symbol_name = tacc_get_name(state->compiler->namespaces, object->name_ref);
    tacc_cg_output(state,
                   "\n\t lui %s, %%hi(%s)",
                   reg_name,
                   tacc_dynstring_as_str(symbol_name));
    tacc_cg_output(state,
                   "\n\t addi %s, %s, %%lo(%s)",
                   reg_name,
                   reg_name,
                   tacc_dynstring_as_str(symbol_name));
    tacc_cg_push_reg(state,
                     reg,
                     tacc_type_to_pointer(state->compiler->target->pointer_ty,
                                          object->extra.obj_type,
                                          1));
}

void tacc_target_cg_alloc_stack(struct tacc_cg_state *state, size_t space) {
#ifdef __M2__
    tacc_cg_output(state, "\n\t addi sp, sp, -%d", space);
#else
    tacc_cg_output(state, "\n\t addi sp, sp, -%" PRIsz "", space);
#endif
}

void tacc_target_cg_dealloc_stack(struct tacc_cg_state *state, size_t space) {
#ifdef __M2__
    tacc_cg_output(state, "\n\t addi sp, sp, %d", space);
#else
    tacc_cg_output(state, "\n\t addi sp, sp, %" PRIsz "", space);
#endif
}

void tacc_target_cg_load_scratch_part(struct tacc_cg_state *state,
                                      int offset,
                                      uint32_t to_reg,
                                      struct tacc_type *ty) {
    char *reg_name;
    char *signedness;

    tacc_target_cg_off_to_t6(state, offset);
    if (tacc_type_is_floating(ty)) {
        if (ty->kind == TYK_FLOAT) {
            tacc_cg_output(state,
                           "\n\t flw %s, (t6)",
                           tacc_target_f_register_name(to_reg));
        } else {
            tacc_cg_output(state,
                           "\n\t fld %s, (t6)",
                           tacc_target_f_register_name(to_reg));
        }
        return;
    }

    signedness = "u";
    if (tacc_type_is_signed(ty)) {
        signedness = "";
    }
    reg_name = tacc_target_register_as_64(to_reg);

    switch (tacc_type_bit_width(ty)) {
    case 64:
        tacc_cg_output(state, "\n\t ld %s, (t6)", reg_name);
        break;
    case 32:
        tacc_cg_output(state, "\n\t lw %s, (t6)", reg_name);
        break;
    case 16:
        tacc_cg_output(state, "\n\t lh%s %s, (t6)", signedness, reg_name);
        break;
    case 8:
        tacc_cg_output(state, "\n\t lb%s %s, (t6)", signedness, reg_name);
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "nonsensical bitwidth");
        break;
    }
}

void tacc_target_cg_load_scratch_pair(struct tacc_cg_state *state,
                                      int offset,
                                      uint32_t to_reg,
                                      uint32_t to_reg_2,
                                      struct tacc_type *as_type) {
    TACC_UNUSED(state);
    TACC_UNUSED(offset);
    TACC_UNUSED(to_reg);
    TACC_UNUSED(to_reg_2);
    TACC_UNUSED(as_type);
    tacc_assert(ASSERT_ICE, 0, "attempt to load scratch pair on riscv64");
}

void tacc_target_cg_memcpy(struct tacc_cg_state *state,
                           enum tacc_cg_membase src_base,
                           uint32_t src_descriptor,
                           enum tacc_cg_membase dst_base,
                           uint32_t dst_descriptor,
                           size_t size,
                           size_t alignment) {
    size_t i;
    int src_offset;
    int dst_offset;
    uint32_t tmp_reg;
    uint32_t tmp_valid;
    size_t devnull;
    char *dst_reg;
    char *src_reg;

    tmp_valid = REG_VOLATILE;
    if (src_base == MEMBASE_REG) {
        tmp_valid = tmp_valid & ~src_descriptor;
        src_reg = tacc_target_register_as_64(src_descriptor);
        src_offset = 0;
    } else if (src_base == MEMBASE_FP) {
        src_reg = "s0";
        src_offset = (int32_t) src_descriptor;
    } else {
        src_reg = "sp";
        src_offset = (int32_t) src_descriptor;
    }
    if (dst_base == MEMBASE_REG) {
        tmp_valid = tmp_valid & ~dst_descriptor;
        dst_reg = tacc_target_register_as_64(dst_descriptor);
        dst_offset = 0;
    } else if (dst_base == MEMBASE_FP) {
        dst_reg = "s0";
        dst_offset = (int32_t) dst_descriptor;
    } else {
        dst_reg = "sp";
        dst_offset = (int32_t) dst_descriptor;
    }

    i = 0;
    if (size >= 8 && alignment >= 3) {
        tmp_reg = tacc_target_cg_alloc_reg(state, tmp_valid);
        for (devnull = i; i < size; i = i + 8) {
            tacc_target_cg_off_from_x_to_t6(
                state, src_reg, (int) i + src_offset);
            tacc_cg_output(
                state, "\n\t ld %s, (t6)", tacc_target_register_as_64(tmp_reg));
            tacc_target_cg_off_from_x_to_t6(
                state, dst_reg, (int) i + dst_offset);
            tacc_cg_output(
                state, "\n\t sd %s, (t6)", tacc_target_register_as_64(tmp_reg));
        }
    }
    if (size >= 4 && alignment >= 2) {
        tmp_reg = tacc_target_cg_alloc_reg(state, tmp_valid);
        for (devnull = i; i < size; i = i + 4) {
            tacc_target_cg_off_from_x_to_t6(
                state, src_reg, (int) i + src_offset);
            tacc_cg_output(
                state, "\n\t lw %s, (t6)", tacc_target_register_as_64(tmp_reg));
            tacc_target_cg_off_from_x_to_t6(
                state, dst_reg, (int) i + dst_offset);
            tacc_cg_output(
                state, "\n\t sw %s, (t6)", tacc_target_register_as_64(tmp_reg));
        }
    }
    if (size >= 2 && alignment >= 1) {
        tmp_reg = tacc_target_cg_alloc_reg(state, tmp_valid);
        for (devnull = i; i < size; i = i + 2) {
            tacc_target_cg_off_from_x_to_t6(
                state, src_reg, (int) i + src_offset);
            tacc_cg_output(
                state, "\n\t lh %s, (t6)", tacc_target_register_as_64(tmp_reg));
            tacc_target_cg_off_from_x_to_t6(
                state, dst_reg, (int) i + dst_offset);
            tacc_cg_output(
                state, "\n\t sh %s, (t6)", tacc_target_register_as_64(tmp_reg));
        }
    }
    tmp_reg = tacc_target_cg_alloc_reg(state, tmp_valid);
    for (devnull = i; i < size; i = i + 1) {
        tacc_target_cg_off_from_x_to_t6(state, src_reg, (int) i + src_offset);
        tacc_cg_output(
            state, "\n\t lb %s, (t6)", tacc_target_register_as_64(tmp_reg));
        tacc_target_cg_off_from_x_to_t6(state, dst_reg, (int) i + dst_offset);
        tacc_cg_output(
            state, "\n\t sb %s, (t6)", tacc_target_register_as_64(tmp_reg));
    }
    TACC_UNUSED(devnull);
}

void tacc_target_cg_clear(struct tacc_cg_state *state,
                          int offset,
                          size_t size,
                          size_t alignment) {
    size_t i;
    size_t devnull;
    uint32_t tmp_reg;

    i = 0;
    tmp_reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE);
    tacc_cg_output(state,
                   "\n\t xor %s, %s, %s",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(tmp_reg));
    if (size >= 8 && alignment >= 3) {
        for (devnull = i; i < size; i = i + 8) {
            tacc_cg_output(state,
                           "\n\t sd %s, %d(s0)",
                           tacc_target_register_as_64(tmp_reg),
                           (int) i + offset);
        }
    }
    if (size >= 4 && alignment >= 2) {
        for (devnull = i; i < size; i = i + 4) {
            tacc_cg_output(state,
                           "\n\t sw %s, %d(s0)",
                           tacc_target_register_as_64(tmp_reg),
                           (int) i + offset);
        }
    }
    if (size >= 2 && alignment >= 1) {
        for (devnull = i; i < size; i = i + 2) {
            tacc_cg_output(state,
                           "\n\t sh %s, %d(s0)",
                           tacc_target_register_as_64(tmp_reg),
                           (int) i + offset);
        }
    }
    for (devnull = i; i < size; i = i + 1) {
        tacc_cg_output(state,
                       "\n\t sb %s, %d(s0)",
                       tacc_target_register_as_64(tmp_reg),
                       (int) i + offset);
    }
    TACC_UNUSED(devnull);
}

void tacc_target_cg_move_scratch_to_stack(struct tacc_cg_state *state,
                                          int from_fp_offset,
                                          int to_sp_offset,
                                          size_t size) {
    size_t i;

    tacc_assert(ASSERT_ICE,
                (size & 7) == 0,
                "move_scratch_to_stack: not a multiple of 8");
    for (i = 0; i < size; i = i + 8) {
        tacc_target_cg_off_to_t6(state, from_fp_offset + (int) i);
        tacc_cg_output(state, "\n\t ld t0, (t6)");
        tacc_target_cg_off_to_t6(state, to_sp_offset + (int) i);
        tacc_cg_output(state, "\n\t sd t0, (t6)");
    }
}

void tacc_target_cg_store_reg_to_scratch(struct tacc_cg_state *state,
                                         int offset,
                                         uint32_t reg,
                                         struct tacc_type *ty) {
    char *reg_name;
    char *op;

    reg_name = tacc_target_register_as_64(reg);

    switch (tacc_type_bit_width(ty)) {
    case 64:
        op = "sd";
        break;
    case 32:
        op = "sw";
        break;
    case 16:
        op = "sh";
        break;
    case 8:
        op = "sb";
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "nonsensical bitwidth");
        return;
    }

    tacc_target_cg_off_to_t6(state, offset);
    tacc_cg_output(state, "\n\t %s %s, (t6)", op, reg_name);
}

void tacc_target_cg_store_f_reg_to_scratch(struct tacc_cg_state *state,
                                           int offset,
                                           uint32_t reg,
                                           struct tacc_type *ty) {
    char *reg_name;
    char *op;

    reg_name = tacc_target_f_register_name(reg);

    switch (tacc_type_bit_width(ty)) {
    case 64:
        op = "fsd";
        break;
    case 32:
        op = "fsw";
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "nonsensical bitwidth");
        return;
    }

    tacc_target_cg_off_to_t6(state, offset);
    tacc_cg_output(state, "\n\t %s %s, (t6)", op, reg_name);
}

void tacc_target_cg_store_reg_pair_to_scratch(struct tacc_cg_state *state,
                                              int offset,
                                              uint32_t reg,
                                              uint32_t reg_2) {
    TACC_UNUSED(state);
    TACC_UNUSED(offset);
    TACC_UNUSED(reg);
    TACC_UNUSED(reg_2);
    tacc_assert(ASSERT_ICE, 0, "not expecting to spill register pairs");
}

void tacc_target_cg_call_top(struct tacc_cg_state *state,
                             struct tacc_callitf *itf) {
    struct tacc_slot *slot;

    TACC_UNUSED(itf);

    slot = tacc_cg_get_top(state);

    tacc_assert(ASSERT_ICE,
                slot->place_kind == PLACE_SCRATCH,
                "expected callee pointer to be in scratch");
    tacc_target_cg_off_to_t6(state, slot->place.offset);
    tacc_cg_output(state, "\n\t ld t0, (t6)");
    tacc_cg_pop(state);
    tacc_cg_output(state, "\n\t jalr t0");
}

void tacc_target_cg_normalize_retval(struct tacc_cg_state *state,
                                     struct tacc_callitf *itf,
                                     struct tacc_type *return_ty) {
    int offset;
    tacc_assert(ASSERT_ICE,
                itf->retval_kind == CALLITF_RETVAL_FLOAT_AS_INT_REGPAIR,
                "this retval should have been normalized by generic code");

    offset = tacc_cg_alloc_scratch(state, 16, 4);
    tacc_target_cg_off_to_t6(state, offset);
    tacc_cg_output(
        state, "\n\t sd %s, (t6)", tacc_target_register_as_64(itf->retval_reg));
    tacc_cg_output(state,
                   "\n\t sd %s, 8(t6)",
                   tacc_target_register_as_64(itf->retval_reg_2));
    tacc_cg_push_scratch(
        state, offset, tacc_cg_basic_type(state, TYK_LONGDOUBLE));
    tacc_cg_convert_top(state, return_ty);
}

void tacc_target_cg_convert_float(struct tacc_cg_state *state,
                                  struct tacc_type *to_type) {
    uint32_t reg;
    struct tacc_slot *slot;
    struct tacc_type *ty;

    slot = tacc_cg_get_top(state);
    if (tacc_type_is_compatible(slot->ty, to_type)) {
        return;
    }
    if (slot->ty->kind == TYK_LONGDOUBLE) {
        if (to_type->kind == TYK_FLOAT) {
            ty = tacc_cg_push_func(state, PREDEF__TACCRT_TRUNCTFSF2);
        } else {
            ty = tacc_cg_push_func(state, PREDEF__TACCRT_TRUNCTFDF2);
        }
        slot = tacc_cg_get_top(state);
        tacc_cg_swap(state);
        tacc_cg_call(state, ty, 1);
        return;
    }
    if (to_type->kind == TYK_LONGDOUBLE) {
        if (slot->ty->kind == TYK_FLOAT) {
            ty = tacc_cg_push_func(state, PREDEF__TACCRT_EXTENDSFTF2);
        } else {
            ty = tacc_cg_push_func(state, PREDEF__TACCRT_EXTENDDFTF2);
        }
        slot = tacc_cg_get_top(state);
        tacc_cg_swap(state);
        tacc_cg_call(state, ty, 1);
        return;
    }
    reg = tacc_cg_ensure_top_is_single_f(state, REGF_VOLATILE);
    if (to_type->kind == TYK_FLOAT) {
        tacc_cg_output(state,
                       "\n\t fcvt.d.s %s, %s",
                       tacc_target_f_register_name(reg),
                       tacc_target_f_register_name(reg));
    } else {
        tacc_cg_output(state,
                       "\n\t fcvt.s.d %s, %s",
                       tacc_target_f_register_name(reg),
                       tacc_target_f_register_name(reg));
    }
}

void tacc_target_cg_deref_float(struct tacc_cg_state *state,
                                struct tacc_type *float_type) {
    int offset;
    uint32_t ptr_reg;
    uint32_t reg;

    ptr_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    tacc_cg_pop(state);
    if (float_type->kind == TYK_LONGDOUBLE) {
        offset = tacc_cg_alloc_scratch(state,
                                       tacc_type_size(float_type),
                                       tacc_type_alignment_p2(float_type));
        reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE & ~ptr_reg);
        tacc_target_cg_off_to_t6(state, offset);
        tacc_cg_output(state,
                       "\n\t ld %s, (%s)",
                       tacc_target_register_as_64(reg),
                       tacc_target_register_as_64(ptr_reg));
        tacc_cg_output(
            state, "\n\t sd %s, (t6)", tacc_target_register_as_64(reg));
        tacc_cg_output(state,
                       "\n\t ld %s, 8(%s)",
                       tacc_target_register_as_64(reg),
                       tacc_target_register_as_64(ptr_reg));
        tacc_cg_output(
            state, "\n\t sd %s, 8(t6)", tacc_target_register_as_64(reg));
        tacc_cg_push_scratch(state, offset, float_type);
        return;
    }
    reg = tacc_target_cg_alloc_freg(state, REGF_VOLATILE);
    if (float_type->kind == TYK_DOUBLE) {
        tacc_cg_output(state,
                       "\n\t fld %s, (%s)",
                       tacc_target_f_register_name(reg),
                       tacc_target_register_as_64(ptr_reg));
    } else {
        tacc_cg_output(state,
                       "\n\t flw %s, (%s)",
                       tacc_target_f_register_name(reg),
                       tacc_target_register_as_64(ptr_reg));
    }
    tacc_cg_push_freg(state, reg, float_type);
}

void tacc_target_cg_deref_into_scratch(struct tacc_cg_state *state,
                                       struct tacc_type *type) {
    size_t i;
    size_t size;
    size_t alignment;
    int offset;
    uint32_t ptr_reg;
    uint32_t tmp_reg;
    size_t devnull;

    size = tacc_type_size(type);
    alignment = tacc_type_alignment_p2(type);
    offset = tacc_cg_alloc_scratch(state, size, alignment);
    ptr_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);

    i = 0;
    if (size >= 8 && alignment >= 3) {
        tmp_reg = tacc_target_cg_alloc_freg(state, REG_VOLATILE & ~ptr_reg);
        for (devnull = i; i < size; i = i + 8) {
            tacc_cg_output(state,
                           "\n\t ld %s, %d(%s)",
                           tacc_target_register_as_64(tmp_reg),
                           (int) i,
                           tacc_target_register_as_64(ptr_reg));
            tacc_cg_output(state,
                           "\n\t sd %s, %d(s0)",
                           tacc_target_register_as_64(tmp_reg),
                           offset + (int) i);
        }
    }
    if (size >= 4 && alignment >= 2) {
        tmp_reg = tacc_target_cg_alloc_freg(state, REG_VOLATILE & ~ptr_reg);
        for (devnull = i; i < size; i = i + 4) {
            tacc_cg_output(state,
                           "\n\t lw %s, %d(%s)",
                           tacc_target_register_as_64(tmp_reg),
                           (int) i,
                           tacc_target_register_as_64(ptr_reg));
            tacc_cg_output(state,
                           "\n\t sw %s, %d(s0)",
                           tacc_target_register_as_64(tmp_reg),
                           offset + (int) i);
        }
    }
    if (size >= 2 && alignment >= 1) {
        tmp_reg = tacc_target_cg_alloc_freg(state, REG_VOLATILE & ~ptr_reg);
        for (devnull = i; i < size; i = i + 2) {
            tacc_cg_output(state,
                           "\n\t lh %s, %d(%s)",
                           tacc_target_register_as_64(tmp_reg),
                           (int) i,
                           tacc_target_register_as_64(ptr_reg));
            tacc_cg_output(state,
                           "\n\t sh %s, %d(s0)",
                           tacc_target_register_as_64(tmp_reg),
                           offset + (int) i);
        }
    }
    tmp_reg = tacc_target_cg_alloc_freg(state, REG_VOLATILE & ~ptr_reg);
    for (devnull = i; i < size; i = i + 1) {
        tmp_reg = tacc_target_cg_alloc_freg(state, REG_VOLATILE & ~ptr_reg);
        for (devnull = i; i < size; i = i + 1) {
            tacc_cg_output(state,
                           "\n\t lb %s, %d(%s)",
                           tacc_target_register_as_64(tmp_reg),
                           (int) i,
                           tacc_target_register_as_64(ptr_reg));
            tacc_cg_output(state,
                           "\n\t sb %s, %d(s0)",
                           tacc_target_register_as_64(tmp_reg),
                           offset + (int) i);
        }
    }
    tacc_cg_pop(state);
    tacc_cg_push_scratch(state, offset, type);
    TACC_UNUSED(devnull);
}

void tacc_target_cg_store_float(struct tacc_cg_state *state,
                                struct tacc_type *float_type) {
    int offset;
    uint32_t ptr_reg;
    uint32_t reg;

    ptr_reg = tacc_cg_ensure_over_is_single(state, REG_VOLATILE);
    if (float_type->kind == TYK_LONGDOUBLE) {
        offset = tacc_cg_ensure_top_is_scratch(state);
        reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE & ~ptr_reg);
        tacc_target_cg_off_to_t6(state, offset);
        tacc_cg_output(
            state, "\n\t ld %s, (t6)", tacc_target_register_as_64(reg));
        tacc_cg_output(state,
                       "\n\t sd %s, (%s)",
                       tacc_target_register_as_64(reg),
                       tacc_target_register_as_64(ptr_reg));
        tacc_cg_output(
            state, "\n\t ld %s, 8(t6)", tacc_target_register_as_64(reg));
        tacc_cg_output(state,
                       "\n\t sd %s, 8(%s)",
                       tacc_target_register_as_64(reg),
                       tacc_target_register_as_64(ptr_reg));
        tacc_cg_pop(state);
        tacc_cg_pop(state);
        return;
    }
    reg = tacc_cg_ensure_top_is_single_f(state, REGF_VOLATILE);
    if (float_type->kind == TYK_DOUBLE) {
        tacc_cg_output(state,
                       "\n\t fsd %s, (%s)",
                       tacc_target_f_register_name(reg),
                       tacc_target_register_as_64(ptr_reg));
    } else {
        tacc_cg_output(state,
                       "\n\t fsw %s, (%s)",
                       tacc_target_f_register_name(reg),
                       tacc_target_register_as_64(ptr_reg));
    }
    tacc_cg_pop(state);
    tacc_cg_pop(state);
}

void tacc_target_cg_store_aggregate(struct tacc_cg_state *state,
                                    struct tacc_type *aggr_type) {
    uint32_t ptr_reg;
    int offset;

    ptr_reg = tacc_cg_ensure_over_is_single(state, REG_VOLATILE);
    offset = tacc_cg_ensure_top_is_scratch(state);

    tacc_target_cg_memcpy(state,
                          MEMBASE_FP,
                          (uint32_t) offset,
                          MEMBASE_REG,
                          ptr_reg,
                          tacc_type_size(aggr_type),
                          tacc_type_alignment_p2(aggr_type));
    tacc_cg_pop(state);
    tacc_cg_pop(state);
}

void tacc_target_cg_float(struct tacc_cg_state *state, int index) {
    uint32_t scratch_reg;
    int offset;

    offset = tacc_cg_alloc_scratch(state, 16, 4);
    scratch_reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE);
    tacc_target_cg_off_to_t6(state, offset);
    tacc_cg_output(state,
                   "\n\t la %s, .Lfloat_%d",
                   tacc_target_register_as_64(scratch_reg),
                   index);
    tacc_cg_output(state,
                   "\n\t ld %s, (%s)",
                   tacc_target_register_as_64(scratch_reg),
                   tacc_target_register_as_64(scratch_reg));
    tacc_cg_output(
        state, "\n\t sd %s, (t6)", tacc_target_register_as_64(scratch_reg));
    tacc_cg_output(state,
                   "\n\t la %s, .Lfloat_%d",
                   tacc_target_register_as_64(scratch_reg),
                   index);
    tacc_cg_output(state,
                   "\n\t ld %s, 8(%s)",
                   tacc_target_register_as_64(scratch_reg),
                   tacc_target_register_as_64(scratch_reg));
    tacc_cg_output(
        state, "\n\t sd %s, 8(t6)", tacc_target_register_as_64(scratch_reg));

    tacc_cg_push_scratch(
        state, offset, tacc_cg_basic_type(state, TYK_LONGDOUBLE));
}

void tacc_target_cg_string(struct tacc_cg_state *state,
                           int index,
                           struct tacc_type *ty) {
    uint32_t reg;

    reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE);
    tacc_cg_output(state,
                   "\n\t la %s, .Lstring_%d",
                   tacc_target_register_as_64(reg),
                   index);

    tacc_cg_push_reg(state, reg, ty);
}

void tacc_target_cg_prepare_arg(struct tacc_cg_state *state,
                                struct tacc_slot *slot,
                                struct tacc_callitf_part *itf_part) {
    TACC_UNUSED(state);
    TACC_UNUSED(slot);
    TACC_UNUSED(itf_part);
    tacc_assert(ASSERT_ICE, 0, "no special argument places");
}

void tacc_target_cg_binop(struct tacc_cg_state *state,
                          enum tacc_expr_kind binop_kind,
                          struct tacc_type *output_type) {

    uint32_t l_reg;
    uint32_t r_reg;
    size_t width;
    char *op;
    tacc_bool is_signed;

    is_signed = tacc_type_is_signed(tacc_cg_over_type(state));
    width = tacc_type_bit_width(tacc_cg_over_type(state));
    l_reg = tacc_cg_ensure_over_is_single(state, REG_VOLATILE);
    r_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE & ~l_reg);

    tacc_cg_pop(state);
    tacc_cg_pop(state);

    switch (binop_kind) {
    case EX_ADD:
        if (width <= 32) {
            op = "addw";
        } else {
            op = "add";
        }
        break;
    case EX_SUB:
        if (width <= 32) {
            op = "subw";
        } else {
            op = "sub";
        }
        break;
    case EX_MUL:
        if (width <= 32) {
            op = "mulw";
        } else {
            op = "mul";
        }
        break;
    case EX_DIV:
        if (is_signed) {
            if (width <= 32) {
                op = "divw";
            } else {
                op = "div";
            }
        } else {
            if (width <= 32) {
                op = "divuw";
            } else {
                op = "divu";
            }
        }
        break;
    case EX_REM:
        if (is_signed) {
            if (width <= 32) {
                op = "remw";
            } else {
                op = "rem";
            }
        } else {
            if (width <= 32) {
                op = "remuw";
            } else {
                op = "remu";
            }
        }
        break;
    case EX_BAND:
        op = "and";
        break;
    case EX_BOR:
        op = "or";
        break;
    case EX_BXOR:
        op = "xor";
        break;
    case EX_SHL:
        if (width <= 32) {
            op = "sllw";
        } else {
            op = "sll";
        }
        break;
    case EX_SHR:
        if (is_signed) {
            if (width <= 32) {
                op = "sraw";
            } else {
                op = "sra";
            }
        } else {
            if (width <= 32) {
                op = "srlw";
            } else {
                op = "srl";
            }
        }
        break;
    case EX_EQ:
        tacc_cg_output(state,
                       "\n\t xor %s, %s, %s",
                       tacc_target_register_as_64(l_reg),
                       tacc_target_register_as_64(l_reg),
                       tacc_target_register_as_64(r_reg));
        tacc_cg_output(state,
                       "\n\t seqz %s, %s",
                       tacc_target_register_as_64(l_reg),
                       tacc_target_register_as_64(l_reg));
        tacc_cg_push_reg(state, l_reg, output_type);
        return;
    case EX_NE:
        tacc_cg_output(state,
                       "\n\t xor %s, %s, %s",
                       tacc_target_register_as_64(l_reg),
                       tacc_target_register_as_64(l_reg),
                       tacc_target_register_as_64(r_reg));
        tacc_cg_output(state,
                       "\n\t snez %s, %s",
                       tacc_target_register_as_64(l_reg),
                       tacc_target_register_as_64(l_reg));
        tacc_cg_push_reg(state, l_reg, output_type);
        return;
    case EX_LE:
        if (is_signed) {
            tacc_cg_output(state,
                           "\n\t slt %s, %s, %s",
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(r_reg),
                           tacc_target_register_as_64(l_reg));
        } else {
            tacc_cg_output(state,
                           "\n\t sltu %s, %s, %s",
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(r_reg),
                           tacc_target_register_as_64(l_reg));
        }
        tacc_cg_output(state,
                       "\n\t seqz %s, %s",
                       tacc_target_register_as_64(l_reg),
                       tacc_target_register_as_64(l_reg));
        tacc_cg_push_reg(state, l_reg, output_type);
        return;
    case EX_LT:
        if (is_signed) {
            tacc_cg_output(state,
                           "\n\t slt %s, %s, %s",
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(r_reg));
        } else {
            tacc_cg_output(state,
                           "\n\t sltu %s, %s, %s",
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(r_reg));
        }
        tacc_cg_push_reg(state, l_reg, output_type);
        return;
    case EX_GE:
        if (is_signed) {
            tacc_cg_output(state,
                           "\n\t slt %s, %s, %s",
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(r_reg));
        } else {
            tacc_cg_output(state,
                           "\n\t sltu %s, %s, %s",
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(r_reg));
        }
        tacc_cg_output(state,
                       "\n\t seqz %s, %s",
                       tacc_target_register_as_64(l_reg),
                       tacc_target_register_as_64(l_reg));
        tacc_cg_push_reg(state, l_reg, output_type);
        return;
    case EX_GT:
        if (is_signed) {
            tacc_cg_output(state,
                           "\n\t slt %s, %s, %s",
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(r_reg),
                           tacc_target_register_as_64(l_reg));
        } else {
            tacc_cg_output(state,
                           "\n\t sltu %s, %s, %s",
                           tacc_target_register_as_64(l_reg),
                           tacc_target_register_as_64(r_reg),
                           tacc_target_register_as_64(l_reg));
        }
        tacc_cg_push_reg(state, l_reg, output_type);
        return;
    default:
        tacc_assert(ASSERT_ICE, 0, "can't generate code for this binop");
        return;
    }

    tacc_cg_output(state,
                   "\n\t %s %s, %s, %s",
                   op,
                   tacc_target_register_as_64(l_reg),
                   tacc_target_register_as_64(l_reg),
                   tacc_target_register_as_64(r_reg));
    tacc_cg_push_reg(state, l_reg, output_type);
}

void tacc_target_cg_float_binop(struct tacc_cg_state *state,
                                enum tacc_expr_kind binop_kind,
                                struct tacc_type *output_type) {

    uint32_t l_reg;
    uint32_t r_reg;
    uint32_t out_reg;
    enum tacc_predef_func_id predef_func;
    tacc_bool is_cmp;
    char *op;
    char *op_suffix;
    struct tacc_type *ty;
    struct tacc_type *func_ty;
    enum tacc_expr_kind actual_binop_kind;

    ty = tacc_cg_top_type(state);
    actual_binop_kind = binop_kind;

    if (binop_kind == EX_GE || binop_kind == EX_GT) {
        tacc_cg_swap(state);
        if (binop_kind == EX_GE) {
            actual_binop_kind = EX_LE;
        } else {
            actual_binop_kind = EX_LT;
        }
    }

    is_cmp = 0;
    if (ty->kind == TYK_LONGDOUBLE) {
        switch (actual_binop_kind) {
        case EX_ADD:
            predef_func = PREDEF__TACCRT_ADDTF3;
            break;
        case EX_SUB:
            predef_func = PREDEF__TACCRT_SUBTF3;
            break;
        case EX_MUL:
            predef_func = PREDEF__TACCRT_MULTF3;
            break;
        case EX_DIV:
            predef_func = PREDEF__TACCRT_DIVTF3;
            break;
        case EX_EQ:
            is_cmp = 1;
            predef_func = PREDEF__TACCRT_EQTF2;
            break;
        case EX_NE:
            is_cmp = 1;
            predef_func = PREDEF__TACCRT_NETF2;
            break;
        case EX_LE:
            is_cmp = 1;
            predef_func = PREDEF__TACCRT_LETF2;
            break;
        case EX_LT:
            is_cmp = 1;
            predef_func = PREDEF__TACCRT_LTTF2;
            break;
        default:
            tacc_assert(ASSERT_ICE, 0, "can't generate code for this binop");
            return;
        }
        func_ty = tacc_cg_push_func(state, predef_func);
        tacc_cg_rot(state);
        tacc_cg_rot(state);
        tacc_cg_call(state, func_ty, 2);
        if (is_cmp) {
            tacc_cg_const_sint(state, 0);
            tacc_target_cg_binop(state, actual_binop_kind, output_type);
        }
        return;
    }

    if (ty->kind == TYK_DOUBLE) {
        op_suffix = "d";
    } else {
        op_suffix = "s";
    }
    l_reg = tacc_cg_ensure_over_is_single_f(state, REG_VOLATILE);
    r_reg = tacc_cg_ensure_top_is_single_f(state, REG_VOLATILE & ~l_reg);
    tacc_cg_pop(state);
    tacc_cg_pop(state);

    switch (actual_binop_kind) {
    case EX_ADD:
        op = "add";
        break;
    case EX_SUB:
        op = "sub";
        break;
    case EX_MUL:
        op = "mul";
        break;
    case EX_DIV:
        op = "div";
        break;
    case EX_EQ:
    case EX_NE:
        op = "eq";
        is_cmp = 1;
        break;
    case EX_LE:
        op = "le";
        is_cmp = 1;
        break;
    case EX_LT:
        op = "lt";
        is_cmp = 1;
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "can't generate code for this binop");
        return;
    }

    if (is_cmp) {
        out_reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE);
        tacc_cg_output(state,
                       "\n\t f%s.%s %s, %s, %s",
                       op,
                       op_suffix,
                       tacc_target_register_as_64(out_reg),
                       tacc_target_f_register_name(l_reg),
                       tacc_target_f_register_name(r_reg));
        if (binop_kind == EX_NE) {
            tacc_cg_output(state,
                           "\n\t seqz %s, %s",
                           tacc_target_register_as_64(out_reg),
                           tacc_target_register_as_64(out_reg));
        }
        tacc_cg_push_reg(state, out_reg, output_type);
        return;
    }
    tacc_cg_output(state,
                   "\n\t f%s.%s %s, %s, %s",
                   op,
                   op_suffix,
                   tacc_target_f_register_name(l_reg),
                   tacc_target_f_register_name(l_reg),
                   tacc_target_f_register_name(r_reg));
    tacc_cg_push_freg(state, l_reg, output_type);
}

int tacc_target_cg_branch_if_false(struct tacc_cg_state *state,
                                   int to_label_maybe) {
    uint32_t b_reg;
    int label;

    b_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    tacc_cg_pop(state);

    label = to_label_maybe;
    if (label == 0) {
        label = tacc_cg_new_label(state);
    }

    tacc_cg_output(state,
                   "\n\t beq %s, zero, .Ltacc_%s_%d",
                   tacc_target_register_as_64(b_reg),
                   tacc_cg_func_name_as_str(state),
                   label);

    return label;
}

int tacc_target_cg_branch(struct tacc_cg_state *state, int to_label_maybe) {
    int label;

    label = to_label_maybe;
    if (label == 0) {
        label = tacc_cg_new_label(state);
    }

    tacc_cg_output(
        state, "\n\t j .Ltacc_%s_%d", tacc_cg_func_name_as_str(state), label);

    return label;
}

int tacc_target_cg_emit_label(struct tacc_cg_state *state, int label_id_maybe) {
    int label;

    label = label_id_maybe;
    if (label == 0) {
        label = tacc_cg_new_label(state);
    }

    tacc_cg_output(
        state, "\n.Ltacc_%s_%d:", tacc_cg_func_name_as_str(state), label);

    return label;
}

void tacc_target_cg_branch_named_label(struct tacc_cg_state *state,
                                       struct tacc_string *name) {
    tacc_cg_output(state,
                   "\n\t j .Ltaccnamed_%s_%s",
                   tacc_cg_func_name_as_str(state),
                   tacc_dynstring_as_str(name));
}

void tacc_target_cg_emit_named_label(struct tacc_cg_state *state,
                                     struct tacc_string *name) {
    tacc_cg_output(state,
                   "\n.Ltaccnamed_%s_%s:",
                   tacc_cg_func_name_as_str(state),
                   tacc_dynstring_as_str(name));
}

uint32_t tacc_target_cg_branch_if_false_saving_reg(struct tacc_cg_state *state,
                                                   int to_label) {
    uint32_t b_reg;

    b_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    tacc_cg_pop(state);

    tacc_cg_output(state,
                   "\n\t beq %s, zero, .Ltacc_%s_%d",
                   tacc_target_register_as_64(b_reg),
                   tacc_cg_func_name_as_str(state),
                   to_label);

    return b_reg;
}

uint32_t tacc_target_cg_branch_if_true_saving_reg(struct tacc_cg_state *state,
                                                  int to_label) {
    uint32_t b_reg;

    b_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    tacc_cg_pop(state);

    tacc_cg_output(state,
                   "\n\t bne %s, zero, .Ltacc_%s_%d",
                   tacc_target_register_as_64(b_reg),
                   tacc_cg_func_name_as_str(state),
                   to_label);

    return b_reg;
}

struct tacc_type *
tacc_target_new_va_list_type(struct tacc_namespaces *namespaces) {
    return tacc_type_to_pointer(
        namespaces->target->pointer_ty,
        tacc_get_basic_type(namespaces->basic_types, TYK_CHAR),
        1);
}

void tacc_target_cg_va_start(struct tacc_cg_state *state) {
    uint32_t va_reg;
    uint32_t tmp_reg;

    va_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    tmp_reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE & ~va_reg);
    tacc_cg_pop(state);

    if (state->interface->target_extra->num_int_regs < 8) {
        tacc_cg_output(state,
                       "\n\t addi %s, s0, %d",
                       tacc_target_register_as_64(tmp_reg),
                       8 * state->interface->target_extra->num_int_regs);
    } else {
        tacc_cg_output(state,
                       "\n\t addi %s, s0, %d",
                       tacc_target_register_as_64(tmp_reg),
                       64 + state->interface->target_extra->used_stack);
    }
    tacc_cg_output(state,
                   "\n\t sd %s, (%s)",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(va_reg));
}

void tacc_target_cg_va_copy(struct tacc_cg_state *state) {
    uint32_t va_list_reg_src;
    uint32_t va_list_reg_dst;

    va_list_reg_src = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    va_list_reg_dst =
        tacc_cg_ensure_over_is_single(state, REG_VOLATILE & ~va_list_reg_src);
    tacc_cg_pop(state);
    tacc_cg_pop(state);

    tacc_cg_output(state,
                   "\n\t sd %s, (%s)",
                   tacc_target_register_as_64(va_list_reg_src),
                   tacc_target_register_as_64(va_list_reg_dst));
}

void tacc_target_cg_va_arg(struct tacc_cg_state *state,
                           struct tacc_type *arg_type) {
    uint32_t va_reg;
    uint32_t tmp_reg;

    tacc_assert(ASSERT_TODO,
                tacc_type_is_integral(arg_type) || arg_type->kind == TYK_PTR,
                "non-integral va_arg");

    va_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    tmp_reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE & ~va_reg);
    tacc_cg_pop(state);

    tacc_cg_output(state,
                   "\n\t ld %s, (%s)",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(va_reg));
    tacc_cg_output(state,
                   "\n\t addi %s, %s, 8",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(tmp_reg));
    tacc_cg_output(state,
                   "\n\t sd %s, (%s)",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(va_reg));
    tacc_cg_output(state,
                   "\n\t addi %s, %s, -8",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(tmp_reg));

    tacc_cg_output(state,
                   "\n\t ld %s, (%s)",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(tmp_reg));
    tacc_cg_push_reg(state, tmp_reg, arg_type);
}
