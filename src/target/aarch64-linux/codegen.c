#include "codegen.h"
#include "call_itf.h"
#include "compile.h"
#include "global_object.h"
#include "machine.h"
#include "namespaces.h"
#include "target/aarch64-linux/registers.h"
#include "target/codegen.h"
#include "target/target.h"
#include "type.h"
#include "util.h"

struct tacc_target_cg_state {
    uint32_t x;
};

struct tacc_target_cg_state *tacc_target_cg_state_new(void) {
    struct tacc_target_cg_state *state;

    state = tacc_malloc(sizeof(struct tacc_target_cg_state));

    return state;
}

static char *tacc_target_register_as_64(enum tacc_target_register reg) {
    switch (reg) {
    case REG_X0:
        return "x0";
    case REG_X1:
        return "x1";
    case REG_X2:
        return "x2";
    case REG_X3:
        return "x3";
    case REG_X4:
        return "x4";
    case REG_X5:
        return "x5";
    case REG_X6:
        return "x6";
    case REG_X7:
        return "x7";
    case REG_X8:
        return "x8";
    case REG_X9:
        return "x9";
    case REG_X10:
        return "x10";
    case REG_X11:
        return "x11";
    case REG_X12:
        return "x12";
    case REG_X13:
        return "x13";
    case REG_X14:
        return "x14";
    case REG_X15:
        return "x15";
    case REG_X19:
        return "x19";
    case REG_X20:
        return "x20";
    case REG_X21:
        return "x21";
    case REG_X22:
        return "x22";
    case REG_X23:
        return "x23";
    case REG_X24:
        return "x24";
    case REG_X25:
        return "x25";
    case REG_X26:
        return "x26";
    case REG_X27:
        return "x27";
    case REG_X28:
        return "x28";
    default:
        return "INVALID-64";
    }
}

static char *tacc_target_register_as_32(enum tacc_target_register reg) {
    switch (reg) {
    case REG_X0:
        return "w0";
    case REG_X1:
        return "w1";
    case REG_X2:
        return "w2";
    case REG_X3:
        return "w3";
    case REG_X4:
        return "w4";
    case REG_X5:
        return "w5";
    case REG_X6:
        return "w6";
    case REG_X7:
        return "w7";
    case REG_X8:
        return "w8";
    case REG_X9:
        return "w9";
    case REG_X10:
        return "w10";
    case REG_X11:
        return "w11";
    case REG_X12:
        return "w12";
    case REG_X13:
        return "w13";
    case REG_X14:
        return "w14";
    case REG_X15:
        return "w15";
    case REG_X19:
        return "w19";
    case REG_X20:
        return "w20";
    case REG_X21:
        return "w21";
    case REG_X22:
        return "w22";
    case REG_X23:
        return "w23";
    case REG_X24:
        return "w24";
    case REG_X25:
        return "w25";
    case REG_X26:
        return "w26";
    case REG_X27:
        return "w27";
    case REG_X28:
        return "w28";
    default:
        return "INVALID-32";
    }
}

static char *tacc_target_f_register_as_32(enum tacc_target_register_float reg) {
    switch (reg) {
    case REGF_V0:
        return "s0";
    case REGF_V1:
        return "s1";
    case REGF_V2:
        return "s2";
    case REGF_V3:
        return "s3";
    case REGF_V4:
        return "s4";
    case REGF_V5:
        return "s5";
    case REGF_V6:
        return "s6";
    case REGF_V7:
        return "s7";
    case REGF_V8:
        return "s8";
    case REGF_V9:
        return "s9";
    case REGF_V10:
        return "s10";
    case REGF_V11:
        return "s11";
    case REGF_V12:
        return "s12";
    case REGF_V13:
        return "s13";
    case REGF_V14:
        return "s14";
    case REGF_V15:
        return "s15";
    case REGF_V16:
        return "s16";
    case REGF_V17:
        return "s17";
    case REGF_V18:
        return "s18";
    case REGF_V19:
        return "s19";
    case REGF_V20:
        return "s20";
    case REGF_V21:
        return "s21";
    case REGF_V22:
        return "s22";
    case REGF_V23:
        return "s23";
    case REGF_V24:
        return "s24";
    case REGF_V25:
        return "s25";
    case REGF_V26:
        return "s26";
    case REGF_V27:
        return "s27";
    case REGF_V28:
        return "s28";
    case REGF_V29:
        return "s29";
    case REGF_V30:
        return "s30";
    default:
        return "INVALID-F32";
    }
}
static char *tacc_target_f_register_as_64(enum tacc_target_register_float reg) {
    switch (reg) {
    case REGF_V0:
        return "d0";
    case REGF_V1:
        return "d1";
    case REGF_V2:
        return "d2";
    case REGF_V3:
        return "d3";
    case REGF_V4:
        return "d4";
    case REGF_V5:
        return "d5";
    case REGF_V6:
        return "d6";
    case REGF_V7:
        return "d7";
    case REGF_V8:
        return "d8";
    case REGF_V9:
        return "d9";
    case REGF_V10:
        return "d10";
    case REGF_V11:
        return "d11";
    case REGF_V12:
        return "d12";
    case REGF_V13:
        return "d13";
    case REGF_V14:
        return "d14";
    case REGF_V15:
        return "d15";
    case REGF_V16:
        return "d16";
    case REGF_V17:
        return "d17";
    case REGF_V18:
        return "d18";
    case REGF_V19:
        return "d19";
    case REGF_V20:
        return "d20";
    case REGF_V21:
        return "d21";
    case REGF_V22:
        return "d22";
    case REGF_V23:
        return "d23";
    case REGF_V24:
        return "d24";
    case REGF_V25:
        return "d25";
    case REGF_V26:
        return "d26";
    case REGF_V27:
        return "d27";
    case REGF_V28:
        return "d28";
    case REGF_V29:
        return "d29";
    case REGF_V30:
        return "d30";
    default:
        return "INVALID-F64";
    }
}

static char *
tacc_target_f_register_as_128(enum tacc_target_register_float reg) {
    switch (reg) {
    case REGF_V0:
        return "q0";
    case REGF_V1:
        return "q1";
    case REGF_V2:
        return "q2";
    case REGF_V3:
        return "q3";
    case REGF_V4:
        return "q4";
    case REGF_V5:
        return "q5";
    case REGF_V6:
        return "q6";
    case REGF_V7:
        return "q7";
    case REGF_V8:
        return "q8";
    case REGF_V9:
        return "q9";
    case REGF_V10:
        return "q10";
    case REGF_V11:
        return "q11";
    case REGF_V12:
        return "q12";
    case REGF_V13:
        return "q13";
    case REGF_V14:
        return "q14";
    case REGF_V15:
        return "q15";
    case REGF_V16:
        return "q16";
    case REGF_V17:
        return "q17";
    case REGF_V18:
        return "q18";
    case REGF_V19:
        return "q19";
    case REGF_V20:
        return "q20";
    case REGF_V21:
        return "q21";
    case REGF_V22:
        return "q22";
    case REGF_V23:
        return "q23";
    case REGF_V24:
        return "q24";
    case REGF_V25:
        return "q25";
    case REGF_V26:
        return "q26";
    case REGF_V27:
        return "q27";
    case REGF_V28:
        return "q28";
    case REGF_V29:
        return "q29";
    case REGF_V30:
        return "q30";
    default:
        return "INVALID-F128";
    }
}

static char *tacc_target_register_name(enum tacc_target_register reg,
                                       size_t width) {
    switch (width) {
    case 64:
        return tacc_target_register_as_64(reg);
    case 32:
    case 16:
    case 8:
        return tacc_target_register_as_32(reg);
    default:
        tacc_assert(ASSERT_ICE, 0, "invalid width %d", width);
        return NULL;
    }
}

static char *tacc_target_f_register_name(enum tacc_target_register_float reg,
                                         size_t width) {
    switch (width) {
    case 128:
        return tacc_target_f_register_as_128(reg);
    case 64:
        return tacc_target_f_register_as_64(reg);
    case 32:
        return tacc_target_f_register_as_32(reg);
    default:
        tacc_assert(ASSERT_ICE, 0, "invalid float width %d", width);
        return NULL;
    }
}

void tacc_target_cg_int(struct tacc_cg_state *state, struct tacc_val *val) {
    enum tacc_target_register register_place;
    char *reg;
    size_t width;

    register_place = tacc_target_cg_alloc_reg(state, REG_VOLATILE);
    width = tacc_type_bit_width(val->type);
    if (width <= 32) {
        reg = tacc_target_register_as_32(register_place);
    } else {
        reg = tacc_target_register_as_64(register_place);
    }
    tacc_cg_output(
        state, "\n\t movz %s, #0x%x", reg, val->value.int_value->low & 0xFFFF);
    if ((val->value.int_value->low >> ((unsigned) 16)) != 0) {
        tacc_cg_output(state,
                       "\n\t movk %s, #0x%x, lsl #16",
                       reg,
                       (val->value.int_value->low >> ((unsigned) 16)) & 0xFFFF);
    }
    if (width > 32) {
        if ((val->value.int_value->high & 0xFFFF) != 0) {
            tacc_cg_output(state,
                           "\n\t movk %s, #0x%x, lsl #32",
                           reg,
                           (val->value.int_value->high) & 0xFFFF);
        }
        if ((val->value.int_value->high >> ((unsigned) 16)) != 0) {
            tacc_cg_output(state,
                           "\n\t movk %s, #0x%x, lsl #48",
                           reg,
                           (val->value.int_value->high >> ((unsigned) 16)) &
                               0xFFFF);
        }
    }

    tacc_cg_push_reg(state, register_place, val->type);
}

void tacc_target_cg_adjust_top_for_return(struct tacc_cg_state *state,
                                          struct tacc_callitf *itf) {
    int offset;
    if (itf->retval_kind == CALLITF_RETVAL_FLOAT_Q_REGISTER) {
        offset = tacc_cg_ensure_top_is_scratch(state);
        tacc_cg_output(state,
                       "\n\t ldr %s, [fp, #%d]",
                       tacc_target_f_register_as_128(itf->retval_reg),
                       offset);
        return;
    }
    tacc_assert(ASSERT_ICE, 0, "unknown retval reg class");
}

void tacc_target_cg_jump_to_return(struct tacc_cg_state *state) {
    tacc_cg_output(state, "\n\t b .L%u_epilog", state->func_name);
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
    tacc_target_cg_ext_top(state, to_type, is_sext);
}

void tacc_target_cg_ext_top(struct tacc_cg_state *state,
                            struct tacc_type *type,
                            tacc_bool is_sext) {
    struct tacc_slot *slot;
    enum tacc_target_register top_reg;
    char *reg_name;
    int width;
    size_t from_width;
    size_t to_width;

    slot = tacc_cg_get_top(state);
    top_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    from_width = tacc_type_bit_width(slot->ty);
    to_width = tacc_type_bit_width(type);

    if (from_width == to_width) {
        /*
         * Plain sign-conversion. For widths < 32, the value is already
         * sign-extended. For widths 32 and 64, there is no sign/zero extension
         * to be done, as the register width encodes the width.
         */
        return;
    }
    if (from_width > to_width) {
        /* narrowing path */
        width = (int) to_width;
    } else {
        width = (int) from_width;
    }

    if (to_width <= 32) {
        reg_name = tacc_target_register_as_32(top_reg);
    } else {
        reg_name = tacc_target_register_as_64(top_reg);
    }
    if (is_sext) {
        tacc_cg_output(
            state, "\n\t sbfx %s, %s, #0, #%d", reg_name, reg_name, width);
    } else {
        tacc_cg_output(
            state, "\n\t ubfx %s, %s, #0, #%d", reg_name, reg_name, width);
    }
}

void tacc_target_cg_move_reg_reg(struct tacc_cg_state *state,
                                 uint32_t from,
                                 uint32_t to) {
    char *reg_name;
    char *reg_name_2;

    reg_name = tacc_target_register_name(from, 64);
    reg_name_2 = tacc_target_register_name(to, 64);
    tacc_cg_output(state, "\n\t mov %s, %s", reg_name_2, reg_name);
}
void tacc_target_cg_move_f_reg_reg(struct tacc_cg_state *state,
                                   uint32_t from,
                                   uint32_t to,
                                   struct tacc_type *as_ty) {
    char *reg_name;
    char *reg_name_2;

    reg_name = tacc_target_f_register_name(from, tacc_type_bit_width(as_ty));
    reg_name_2 = tacc_target_f_register_name(to, tacc_type_bit_width(as_ty));
    tacc_cg_output(state, "\n\t fmov %s, %s", reg_name_2, reg_name);
}

void tacc_target_cg_xchg_reg_reg(struct tacc_cg_state *state,
                                 uint32_t reg_a,
                                 uint32_t reg_b) {
    char *reg_name;
    char *reg_name_2;

    reg_name = tacc_target_register_name(reg_a, 64);
    reg_name_2 = tacc_target_register_name(reg_b, 64);

    tacc_cg_output(
        state, "\n\t eor %s, %s, %s", reg_name, reg_name, reg_name_2);
    tacc_cg_output(
        state, "\n\t eor %s, %s, %s", reg_name_2, reg_name, reg_name);
    tacc_cg_output(
        state, "\n\t eor %s, %s, %s", reg_name, reg_name, reg_name_2);
}

void tacc_target_cg_copy_param(struct tacc_cg_state *state,
                               struct tacc_callitf_part *in_place,
                               struct tacc_local_var *locvar_place) {
    tacc_assert(ASSERT_ICE,
                in_place->place.kind == CALLITF_PLACE_FLOAT_Q_REGISTER,
                "expected Q register place");
    tacc_cg_output(
        state,
        "\n\t str %s, [fp, #%d]",
        tacc_target_f_register_name(in_place->place.extra.reg.reg, 128),
        (int) (in_place->offset_from_param_start) + locvar_place->offset);
}

void tacc_target_cg_finalize(struct tacc_cg_state *state) {
    struct tacc_callitf_part_list_entry *param_entry;
    struct tacc_ident_list_entry *param_ident_entry;
    struct tacc_local_var_map_entry *locvar_place;
    size_t i;
    int stack_alloc_size;

    stack_alloc_size =
        ((int) (state->stack_alloc_high_water_mark + 0xF) & ~0xF);

    tacc_cg_enter_prelude(state);
    tacc_cg_output(state, "\n\t sub sp, sp, #%d", stack_alloc_size);
    tacc_cg_output(state, "\n\t stp fp, lr, [sp]");
    tacc_cg_output(state, "\n\t mov fp, sp");
    if (state->func_type->is_vararg) {
        tacc_cg_output(state, "\n\t stp x0, x1, [fp, #16]");
        tacc_cg_output(state, "\n\t stp x2, x3, [fp, #32]");
        tacc_cg_output(state, "\n\t stp x4, x5, [fp, #48]");
        tacc_cg_output(state, "\n\t stp x6, x7, [fp, #64]");
        tacc_cg_output(state, "\n\t stp q0, q1, [fp, #80]");
        tacc_cg_output(state, "\n\t stp q2, q3, [fp, #112]");
        tacc_cg_output(state, "\n\t stp q4, q5, [fp, #144]");
        tacc_cg_output(state, "\n\t stp q6, q7, [fp, #176]");

        /*
         * Store entry sp to known location. Code outside the prelude doesn't
         * know the offset from fp (or from sp) to entry sp, so we really must
         * store it.
         */
        tacc_cg_output(state, "\n\t add x9, fp, #%d", stack_alloc_size);
        tacc_cg_output(state, "\n\t str x9, [fp, #208]");
    }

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

    tacc_cg_output(state, "\n\t mov sp, fp");
    tacc_cg_output(state, "\n\t ldp fp, lr, [sp]");
    tacc_cg_output(state, "\n\t add sp, sp, #%d", stack_alloc_size);
    tacc_cg_output(state, "\n\t ret");
}

void tacc_target_cg_deref_int(struct tacc_cg_state *state,
                              struct tacc_type *int_type) {
    struct tacc_slot *slot;
    size_t load_width;
    uint32_t reg;
    char *reg_name;
    char *addr_name;
    char *sext;

    slot = tacc_cg_get_top(state);
    load_width = tacc_type_bit_width(int_type);
    reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    addr_name = tacc_target_register_as_64(reg);
    if (load_width > 32) {
        reg_name = tacc_target_register_as_64(reg);
    } else {
        reg_name = tacc_target_register_as_32(reg);
    }
    sext = "";
    if (tacc_type_is_signed(int_type)) {
        sext = "s";
    }

    switch (load_width) {
    case 8:
        tacc_cg_output(
            state, "\n\t ldr%sb %s, [%s]", sext, reg_name, addr_name);
        break;
    case 16:
        tacc_cg_output(
            state, "\n\t ldr%sh %s, [%s]", sext, reg_name, addr_name);
        break;
    case 32:
    case 64:
        tacc_cg_output(state, "\n\t ldr %s, [%s]", reg_name, addr_name);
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
    if (store_width > 32) {
        reg_name = tacc_target_register_as_64(reg);
    } else {
        reg_name = tacc_target_register_as_32(reg);
    }

    switch (store_width) {
    case 8:
        tacc_cg_output(state, "\n\t strb %s, [%s]", reg_name, addr_name);
        break;
    case 16:
        tacc_cg_output(state, "\n\t strh %s, [%s]", reg_name, addr_name);
        break;
    case 32:
    case 64:
        tacc_cg_output(state, "\n\t str %s, [%s]", reg_name, addr_name);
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
    tacc_cg_output(state, "\n\t add %s, fp, #%d", reg_name, offset);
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
    tacc_cg_output(state, "\n\t add %s, fp, #%d", reg_name, offset);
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
                   "\n\t adrp %s, %s",
                   reg_name,
                   tacc_dynstring_as_str(symbol_name));
    tacc_cg_output(state,
                   "\n\t add %s, %s, :lo12:%s",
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
    tacc_cg_output(state, "\n\t sub sp, sp, #%d", space);
#else
    tacc_cg_output(state, "\n\t sub sp, sp, #%" PRIsz "", space);
#endif
}

void tacc_target_cg_dealloc_stack(struct tacc_cg_state *state, size_t space) {
#ifdef __M2__
    tacc_cg_output(state, "\n\t add sp, sp, #%d", space);
#else
    tacc_cg_output(state, "\n\t add sp, sp, #%" PRIsz "", space);
#endif
}

void tacc_target_cg_load_scratch_part(struct tacc_cg_state *state,
                                      int offset,
                                      uint32_t to_reg,
                                      struct tacc_type *ty) {
    size_t width;
    char *width_suffix;

    width = tacc_type_bit_width(ty);

    if (tacc_type_is_floating(ty)) {
        tacc_cg_output(state,
                       "\n\t ldr %s, [fp, #%d]",
                       tacc_target_f_register_name(to_reg, width),
                       offset);
    } else {
        tacc_assert(ASSERT_ICE,
                    tacc_type_is_integral(ty) || ty->kind == TYK_PTR ||
                        ty->kind == TYK_LVALUE,
                    "cannot load scratch part of invalid type");
        if (width == 8) {
            width_suffix = "b";
        } else if (width == 16) {
            width_suffix = "h";
        } else {
            width_suffix = "";
        }
        tacc_cg_output(state,
                       "\n\t ldr%s %s, [fp, #%d]",
                       width_suffix,
                       tacc_target_register_name(to_reg, width),
                       offset);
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
    tacc_assert(ASSERT_ICE, 0, "attempt to load scratch pair on aarch64");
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
        tacc_cg_output(
            state, "\n\t ldr x9, [fp, #%d]", from_fp_offset + (int) i);
        tacc_cg_output(state, "\n\t str x9, [sp, #%d]", to_sp_offset + (int) i);
    }
}

void tacc_target_cg_store_reg_to_scratch(struct tacc_cg_state *state,
                                         int offset,
                                         uint32_t reg,
                                         struct tacc_type *ty) {
    char *width_suffix;
    size_t width;

    width = tacc_type_bit_width(ty);
    if (width == 8) {
        width_suffix = "b";
    } else if (width == 16) {
        width_suffix = "h";
    } else {
        width_suffix = "";
    }

    tacc_cg_output(state,
                   "\n\t str%s %s, [fp, #%d]",
                   width_suffix,
                   tacc_target_register_name(reg, width),
                   offset);
}

void tacc_target_cg_store_f_reg_to_scratch(struct tacc_cg_state *state,
                                           int offset,
                                           uint32_t reg,
                                           struct tacc_type *ty) {
    char *reg_name;

    reg_name = tacc_target_f_register_name(reg, tacc_type_bit_width(ty));
    tacc_cg_output(state, "\n\t str %s, [fp, #%d]", reg_name, offset);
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
    tacc_cg_output(state, "\n\t ldr x9, [fp, #%d]", slot->place.offset);
    tacc_cg_pop(state);
    tacc_cg_output(state, "\n\t blr x9");
}

void tacc_target_cg_normalize_retval(struct tacc_cg_state *state,
                                     struct tacc_callitf *itf,
                                     struct tacc_type *return_ty) {
    int offset;
    tacc_assert(ASSERT_ICE,
                itf->retval_kind == CALLITF_RETVAL_FLOAT_Q_REGISTER,
                "this retval should have been normalized by generic code");

    offset = tacc_cg_alloc_scratch(state, 16, 4);
    tacc_cg_output(state, "\n\t str q0, [fp, #%d]", offset);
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
    reg = tacc_cg_ensure_top_is_single_f(state, REGV_VOLATILE);
    if (to_type->kind == TYK_FLOAT) {
        tacc_cg_output(state,
                       "\n\t fcvt %s, %s",
                       tacc_target_f_register_name(reg, 32),
                       tacc_target_f_register_name(reg, 64));
    } else {
        tacc_cg_output(state,
                       "\n\t fcvt %s, %s",
                       tacc_target_f_register_name(reg, 64),
                       tacc_target_f_register_name(reg, 32));
    }
}

void tacc_target_cg_deref_float(struct tacc_cg_state *state,
                                struct tacc_type *float_type) {
    int offset;
    uint32_t ptr_reg;
    uint32_t reg;

    ptr_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    reg = tacc_target_cg_alloc_freg(state, REGV_VOLATILE);
    tacc_cg_pop(state);
    if (float_type->kind == TYK_LONGDOUBLE) {
        offset = tacc_cg_alloc_scratch(state,
                                       tacc_type_size(float_type),
                                       tacc_type_alignment_p2(float_type));
        tacc_cg_output(state,
                       "\n\t ldr %s, [%s]",
                       tacc_target_f_register_as_128(reg),
                       tacc_target_register_as_64(ptr_reg));
        tacc_cg_output(state,
                       "\n\t str %s, [fp, #%d]",
                       tacc_target_f_register_as_128(reg),
                       offset);
        tacc_cg_push_scratch(state, offset, float_type);
        return;
    }
    if (float_type->kind == TYK_DOUBLE) {
        tacc_cg_output(state,
                       "\n\t ldr %s, [%s]",
                       tacc_target_f_register_as_64(reg),
                       tacc_target_register_as_64(ptr_reg));
    } else {
        tacc_cg_output(state,
                       "\n\t ldr %s, [%s]",
                       tacc_target_f_register_as_32(reg),
                       tacc_target_register_as_64(ptr_reg));
    }
    tacc_cg_push_freg(state, reg, float_type);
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
    uint32_t tmp_reg_2;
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
        src_reg = "fp";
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
        dst_reg = "fp";
        dst_offset = (int32_t) dst_descriptor;
    } else {
        dst_reg = "sp";
        dst_offset = (int32_t) dst_descriptor;
    }

    i = 0;
    if (size >= 32 && alignment >= 4) {
        tmp_reg = tacc_target_cg_alloc_freg(state, REGV_VOLATILE);
        tmp_reg_2 = tacc_target_cg_alloc_freg(state, REGV_VOLATILE & ~tmp_reg);
        for (devnull = i; i < size; i = i + 32) {
            tacc_cg_output(state,
                           "\n\t ldp %s, %s, [%s, #%d]",
                           tacc_target_f_register_as_128(tmp_reg),
                           tacc_target_f_register_as_128(tmp_reg_2),
                           src_reg,
                           (int) i + src_offset);
            tacc_cg_output(state,
                           "\n\t stp %s, %s, [%s, #%u]",
                           tacc_target_f_register_as_128(tmp_reg),
                           tacc_target_f_register_as_128(tmp_reg_2),
                           dst_reg,
                           (int) i + dst_offset);
        }
    }
    if (size >= 16 && alignment >= 3) {
        tmp_reg = tacc_target_cg_alloc_reg(state, tmp_valid);
        tmp_reg_2 = tacc_target_cg_alloc_reg(state, tmp_valid & ~tmp_reg);
        for (devnull = i; i < size; i = i + 16) {
            tacc_cg_output(state,
                           "\n\t ldp %s, %s, [%s, #%d]",
                           tacc_target_register_as_64(tmp_reg),
                           tacc_target_register_as_64(tmp_reg_2),
                           src_reg,
                           (int) i + src_offset);
            tacc_cg_output(state,
                           "\n\t stp %s, %s, [%s, #%d]",
                           tacc_target_register_as_64(tmp_reg),
                           tacc_target_register_as_64(tmp_reg_2),
                           dst_reg,
                           (int) i + dst_offset);
        }
    }
    if (size >= 8 && alignment >= 2) {
        tmp_reg = tacc_target_cg_alloc_reg(state, tmp_valid);
        tmp_reg_2 = tacc_target_cg_alloc_reg(state, tmp_valid & ~tmp_reg);
        for (devnull = i; i < size; i = i + 8) {
            tacc_cg_output(state,
                           "\n\t ldp %s, %s, [%s, #%d]",
                           tacc_target_register_as_32(tmp_reg),
                           tacc_target_register_as_32(tmp_reg_2),
                           src_reg,
                           (int) i + src_offset);
            tacc_cg_output(state,
                           "\n\t stp %s, %s, [%s, #%d]",
                           tacc_target_register_as_32(tmp_reg),
                           tacc_target_register_as_32(tmp_reg_2),
                           dst_reg,
                           (int) i + dst_offset);
        }
    }
    if (size >= 4 && alignment >= 2) {
        tmp_reg = tacc_target_cg_alloc_reg(state, tmp_valid);
        for (devnull = i; i < size; i = i + 4) {
            tacc_cg_output(state,
                           "\n\t ldr %s, [%s, #%d]",
                           tacc_target_register_as_32(tmp_reg),
                           src_reg,
                           (int) i + src_offset);
            tacc_cg_output(state,
                           "\n\t str %s, [%s, #%u]",
                           tacc_target_register_as_32(tmp_reg),
                           dst_reg,
                           (int) i + dst_offset);
        }
    }
    if (size >= 2 && alignment >= 1) {
        tmp_reg = tacc_target_cg_alloc_reg(state, tmp_valid);
        for (devnull = i; i < size; i = i + 2) {
            tacc_cg_output(state,
                           "\n\t ldrh %s, [%s, #%d]",
                           tacc_target_register_as_32(tmp_reg),
                           src_reg,
                           (int) i + src_offset);
            tacc_cg_output(state,
                           "\n\t strh %s, [%s, #%u]",
                           tacc_target_register_as_32(tmp_reg),
                           dst_reg,
                           (int) i + dst_offset);
        }
    }
    tmp_reg = tacc_target_cg_alloc_reg(state, tmp_valid);
    for (devnull = i; i < size; i = i + 1) {
        tacc_cg_output(state,
                       "\n\t ldrb %s, [%s, #%d]",
                       tacc_target_register_as_32(tmp_reg),
                       src_reg,
                       (int) i + src_offset);
        tacc_cg_output(state,
                       "\n\t strb %s, [%s, #%d]",
                       tacc_target_register_as_32(tmp_reg),
                       dst_reg,
                       (int) i + dst_offset);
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
                   "\n\t eor %s, %s, %s",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(tmp_reg));
    if (size >= 8 && alignment >= 3) {
        for (devnull = i; i < size; i = i + 8) {
            tacc_cg_output(state,
                           "\n\t str %s, [fp, #%d]",
                           tacc_target_register_as_64(tmp_reg),
                           (int) i + offset);
        }
    }
    if (size >= 4 && alignment >= 2) {
        for (devnull = i; i < size; i = i + 4) {
            tacc_cg_output(state,
                           "\n\t str %s, [fp, #%d]",
                           tacc_target_register_as_32(tmp_reg),
                           (int) i + offset);
        }
    }
    if (size >= 2 && alignment >= 1) {
        for (devnull = i; i < size; i = i + 2) {
            tacc_cg_output(state,
                           "\n\t strh %s, [fp, #%d]",
                           tacc_target_register_as_32(tmp_reg),
                           (int) i + offset);
        }
    }
    for (devnull = i; i < size; i = i + 1) {
        tacc_cg_output(state,
                       "\n\t strb %s, [fp, #%d]",
                       tacc_target_register_as_32(tmp_reg),
                       (int) i + offset);
    }
    TACC_UNUSED(devnull);
}

void tacc_target_cg_deref_into_scratch(struct tacc_cg_state *state,
                                       struct tacc_type *type) {
    size_t size;
    size_t alignment;
    int offset;
    uint32_t ptr_reg;
    size_t devnull;

    size = tacc_type_size(type);
    alignment = tacc_type_alignment_p2(type);
    offset = tacc_cg_alloc_scratch(state, size, alignment);
    ptr_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);

    tacc_target_cg_memcpy(state,
                          MEMBASE_REG,
                          ptr_reg,
                          MEMBASE_FP,
                          (uint32_t) offset,
                          size,
                          alignment);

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
    reg = tacc_target_cg_alloc_freg(state, REGV_VOLATILE);
    if (float_type->kind == TYK_LONGDOUBLE) {
        offset = tacc_cg_ensure_top_is_scratch(state);
        tacc_cg_output(state,
                       "\n\t ldr %s, [fp, #%d]",
                       tacc_target_f_register_as_128(reg),
                       offset);
        tacc_cg_output(state,
                       "\n\t str %s, [%s]",
                       tacc_target_f_register_as_128(reg),
                       tacc_target_register_as_64(ptr_reg));
        tacc_cg_pop(state);
        tacc_cg_pop(state);
        return;
    }
    if (float_type->kind == TYK_DOUBLE) {
        tacc_cg_output(state,
                       "\n\t str %s, [%s]",
                       tacc_target_f_register_as_64(reg),
                       tacc_target_register_as_64(ptr_reg));
    } else {
        tacc_cg_output(state,
                       "\n\t str %s, [%s]",
                       tacc_target_f_register_as_32(reg),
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
    uint32_t reg;
    int offset;

    offset = tacc_cg_alloc_scratch(state, 16, 4);
    reg = tacc_target_cg_alloc_freg(state, REGV_VOLATILE);
    scratch_reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE);
    tacc_cg_output(state,
                   "\n\t adrp %s, .Lfloat_%d",
                   tacc_target_register_as_64(scratch_reg),
                   index);
    tacc_cg_output(state,
                   "\n\t add %s, %s, :lo12:.Lfloat_%d",
                   tacc_target_register_as_64(scratch_reg),
                   tacc_target_register_as_64(scratch_reg),
                   index);
    tacc_cg_output(state,
                   "\n\t ldr %s, [%s]",
                   tacc_target_f_register_as_128(reg),
                   tacc_target_register_as_64(scratch_reg));
    tacc_cg_output(state,
                   "\n\t str %s, [fp, #%d]",
                   tacc_target_f_register_as_128(reg),
                   offset);
    tacc_cg_push_scratch(
        state, offset, tacc_cg_basic_type(state, TYK_LONGDOUBLE));
}

void tacc_target_cg_string(struct tacc_cg_state *state,
                           int index,
                           struct tacc_type *ty) {
    uint32_t reg;

    reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE);
    tacc_cg_output(state,
                   "\n\t adrp %s, .Lstring_%d",
                   tacc_target_register_as_64(reg),
                   index);
    tacc_cg_output(state,
                   "\n\t add %s, %s, :lo12:.Lstring_%d",
                   tacc_target_register_as_64(reg),
                   tacc_target_register_as_64(reg),
                   index);

    tacc_cg_push_reg(state, reg, ty);
}

void tacc_target_cg_prepare_arg(struct tacc_cg_state *state,
                                struct tacc_slot *slot,
                                struct tacc_callitf_part *itf_part) {
    tacc_assert(ASSERT_ICE,
                itf_part->place.kind == CALLITF_PLACE_FLOAT_Q_REGISTER,
                "expected q register param part");
    tacc_assert(ASSERT_ICE,
                slot->place_kind == PLACE_SCRATCH,
                "expected q register initializer to be in scratch");
    tacc_cg_output(state,
                   "\n\t ldr %s, [fp, #%d]",
                   tacc_target_f_register_as_128(itf_part->place.extra.reg.reg),
                   slot->place.offset);
}

void tacc_target_cg_binop(struct tacc_cg_state *state,
                          enum tacc_expr_kind binop_kind,
                          struct tacc_type *output_type) {

    uint32_t l_reg;
    uint32_t r_reg;
    uint32_t scratch;
    size_t width;
    char *op;
    tacc_bool is_signed;
    enum tacc_expr_kind actual_binop_kind;
    tacc_bool is_cmp;

    actual_binop_kind = binop_kind;
    is_signed = tacc_type_is_signed(tacc_cg_over_type(state));
    width = tacc_type_bit_width(tacc_cg_over_type(state));

    if (binop_kind == EX_GE || binop_kind == EX_GT) {
        tacc_cg_swap(state);
        if (binop_kind == EX_GE) {
            actual_binop_kind = EX_LE;
        } else {
            actual_binop_kind = EX_LT;
        }
    }

    l_reg = tacc_cg_ensure_over_is_single(state, REG_VOLATILE);
    r_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE & ~l_reg);
    is_cmp = 0;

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
        if (is_signed) {
            op = "sdiv";
        } else {
            op = "udiv";
        }
        break;
    case EX_REM:
        if (is_signed) {
            op = "sdiv";
        } else {
            op = "udiv";
        }
        scratch =
            tacc_target_cg_alloc_reg(state, REG_VOLATILE & ~(l_reg | r_reg));
        tacc_cg_output(state,
                       "\n\t %s %s, %s, %s",
                       op,
                       tacc_target_register_name(scratch, width),
                       tacc_target_register_name(l_reg, width),
                       tacc_target_register_name(r_reg, width));
        tacc_cg_output(state,
                       "\n\t msub %s, %s, %s, %s",
                       tacc_target_register_name(l_reg, width),
                       tacc_target_register_name(scratch, width),
                       tacc_target_register_name(r_reg, width),
                       tacc_target_register_name(l_reg, width));
        tacc_cg_push_reg(state, l_reg, output_type);
        return;
    case EX_BAND:
        op = "and";
        break;
    case EX_BOR:
        op = "orr";
        break;
    case EX_BXOR:
        op = "eor";
        break;
    case EX_SHL:
        op = "lsl";
        break;
    case EX_SHR:
        if (is_signed) {
            op = "asr";
        } else {
            op = "lsr";
        }
        break;
    case EX_EQ:
        is_cmp = 1;
        op = "eq";
        break;
    case EX_NE:
        is_cmp = 1;
        op = "ne";
        break;
    case EX_LE:
        is_cmp = 1;
        if (is_signed) {
            op = "le";
        } else {
            op = "ls";
        }
        break;
    case EX_LT:
        is_cmp = 1;
        if (is_signed) {
            op = "lt";
        } else {
            op = "cc";
        }
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "can't generate code for this binop");
        return;
    }

    if (is_cmp) {
        tacc_cg_output(state,
                       "\n\t cmp %s, %s",
                       tacc_target_register_name(l_reg, width),
                       tacc_target_register_name(r_reg, width));
        tacc_cg_output(
            state, "\n\t cset %s, %s", tacc_target_register_as_32(l_reg), op);
        tacc_cg_push_reg(state, l_reg, output_type);
        return;
    }

    tacc_cg_output(state,
                   "\n\t %s %s, %s, %s",
                   op,
                   tacc_target_register_name(l_reg, width),
                   tacc_target_register_name(l_reg, width),
                   tacc_target_register_name(r_reg, width));
    tacc_cg_push_reg(state, l_reg, output_type);
}

void tacc_target_cg_float_binop(struct tacc_cg_state *state,
                                enum tacc_expr_kind binop_kind,
                                struct tacc_type *output_type) {

    uint32_t l_reg;
    uint32_t r_reg;
    uint32_t out_reg;
    enum tacc_predef_func_id predef_func;
    size_t width;
    tacc_bool is_cmp;
    char *op;
    struct tacc_type *ty;
    struct tacc_type *func_ty;
    enum tacc_expr_kind actual_binop_kind;

    ty = tacc_cg_top_type(state);
    actual_binop_kind = binop_kind;
    width = tacc_type_bit_width(ty);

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

    l_reg = tacc_cg_ensure_over_is_single_f(state, REG_VOLATILE);
    r_reg = tacc_cg_ensure_top_is_single_f(state, REG_VOLATILE & ~l_reg);
    tacc_cg_pop(state);
    tacc_cg_pop(state);

    switch (actual_binop_kind) {
    case EX_ADD:
        op = "fadd";
        break;
    case EX_SUB:
        op = "fsub";
        break;
    case EX_MUL:
        op = "fmul";
        break;
    case EX_DIV:
        op = "fdiv";
        break;
    case EX_EQ:
        op = "eq";
        is_cmp = 1;
        break;
    case EX_NE:
        op = "ne";
        is_cmp = 1;
        break;
    case EX_LE:
        op = "ls";
        is_cmp = 1;
        break;
    case EX_LT:
        op = "mi";
        is_cmp = 1;
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "can't generate code for this binop");
        return;
    }

    if (is_cmp) {
        out_reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE);
        tacc_cg_output(state,
                       "\n\t fcmp %s, %s",
                       tacc_target_f_register_name(l_reg, width),
                       tacc_target_f_register_name(r_reg, width));
        tacc_cg_output(
            state, "\n\t cset %s, %s", tacc_target_register_as_32(out_reg), op);
        tacc_cg_push_reg(state, out_reg, output_type);
        return;
    }
    tacc_cg_output(state,
                   "\n\t %s %s, %s, %s",
                   op,
                   tacc_target_f_register_name(l_reg, width),
                   tacc_target_f_register_name(l_reg, width),
                   tacc_target_f_register_name(r_reg, width));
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
                   "\n\t tst %s, %s",
                   tacc_target_register_as_32(b_reg),
                   tacc_target_register_as_32(b_reg));
    tacc_cg_output(state,
                   "\n\t b.eq .Ltacc_%s_%d",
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
        state, "\n\t b .Ltacc_%s_%d", tacc_cg_func_name_as_str(state), label);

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
                   "\n\t b .Ltaccnamed_%s_%s",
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
                   "\n\t tst %s, %s",
                   tacc_target_register_as_32(b_reg),
                   tacc_target_register_as_32(b_reg));
    tacc_cg_output(state,
                   "\n\t b.eq .Ltacc_%s_%d",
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
                   "\n\t tst %s, %s",
                   tacc_target_register_as_32(b_reg),
                   tacc_target_register_as_32(b_reg));
    tacc_cg_output(state,
                   "\n\t b.ne .Ltacc_%s_%d",
                   tacc_cg_func_name_as_str(state),
                   to_label);

    return b_reg;
}

struct tacc_type *
tacc_target_new_va_list_type(struct tacc_namespaces *namespaces) {
    struct tacc_type *ty;
    struct tacc_type *void_ptr;
    struct tacc_field_list *fields;
    struct tacc_field *field;

    ty = tacc_type_new();
    tacc_type_list_push(namespaces->anonymous_types, ty);
    ty->kind = TYK_STRUCT;
    ty->extra.structure = tacc_struct_union_type_new();
    ty->extra.structure->alignment_p2 = 3;
    ty->extra.structure->size = 32;
    fields = ty->extra.structure->fields;

    void_ptr = tacc_type_to_pointer(
        namespaces->target->pointer_ty,
        tacc_get_basic_type(namespaces->basic_types, TYK_VOID),
        1);

    field = tacc_field_new();
    field->name = tacc_dynstring_new();
    field->owned_name = 1;
    tacc_dynstring_concat(field->name, "stack");
    field->offset = 0;
    field->type = void_ptr;
    tacc_field_list_push(fields, field);

    field = tacc_field_new();
    field->name = tacc_dynstring_new();
    field->owned_name = 1;
    tacc_dynstring_concat(field->name, "gr_top");
    field->offset = 8;
    field->type = void_ptr;
    tacc_field_list_push(fields, field);

    field = tacc_field_new();
    field->name = tacc_dynstring_new();
    field->owned_name = 1;
    tacc_dynstring_concat(field->name, "vr_top");
    field->offset = 16;
    field->type = void_ptr;
    tacc_field_list_push(fields, field);

    field = tacc_field_new();
    field->name = tacc_dynstring_new();
    field->owned_name = 1;
    tacc_dynstring_concat(field->name, "gr_offs");
    field->offset = 24;
    field->type = tacc_get_basic_type(namespaces->basic_types, TYK_SINT);
    tacc_field_list_push(fields, field);

    field = tacc_field_new();
    field->name = tacc_dynstring_new();
    field->owned_name = 1;
    tacc_dynstring_concat(field->name, "vr_offs");
    field->offset = 28;
    field->type = tacc_get_basic_type(namespaces->basic_types, TYK_SINT);
    tacc_field_list_push(fields, field);

    return ty;
}

void tacc_target_cg_va_start(struct tacc_cg_state *state) {
    uint32_t va_list_reg;
    uint32_t tmp_reg;

    va_list_reg = tacc_cg_ensure_top_is_single(state, REG_VOLATILE);
    tmp_reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE & ~va_list_reg);
    tacc_cg_pop(state);

    /* stack */
    /* first, load entry sp */
    tacc_cg_output(
        state, "\n\t ldr %s, [fp, #208]", tacc_target_register_as_64(tmp_reg));
    /* then, add offset from sp to aligned end of stack params */
    tacc_cg_output(
        state,
        "\n\t add %s, %s, #%d",
        tacc_target_register_as_64(tmp_reg),
        tacc_target_register_as_64(tmp_reg),
        (int) (tacc_align_up(state->interface->target_extra->used_stack, 3)));
    tacc_cg_output(state,
                   "\n\t str %s, [%s]",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(va_list_reg));

    /* gr_top */
    tacc_cg_output(
        state, "\n\t add %s, fp, #80", tacc_target_register_as_64(tmp_reg));
    tacc_cg_output(state,
                   "\n\t str %s, [%s, #8]",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(va_list_reg));

    /* vr_top */
    tacc_cg_output(
        state, "\n\t add %s, fp, #208", tacc_target_register_as_64(tmp_reg));
    tacc_cg_output(state,
                   "\n\t str %s, [%s, #16]",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(va_list_reg));

    /* gr_offs */
    tacc_cg_output(state,
                   "\n\t mov %s, #-%d",
                   tacc_target_register_as_32(tmp_reg),
                   (8 - state->interface->target_extra->num_int_registers) * 8);
    tacc_cg_output(state,
                   "\n\t str %s, [%s, #24]",
                   tacc_target_register_as_32(tmp_reg),
                   tacc_target_register_as_64(va_list_reg));

    /* vr_offs */
    tacc_cg_output(state,
                   "\n\t mov %s, #-%d",
                   tacc_target_register_as_32(tmp_reg),
                   (8 - state->interface->target_extra->num_vector_registers) *
                       16);
    tacc_cg_output(state,
                   "\n\t str %s, [%s, #28]",
                   tacc_target_register_as_32(tmp_reg),
                   tacc_target_register_as_64(va_list_reg));
}

void tacc_target_cg_va_copy(struct tacc_cg_state *state) {
    int va_list_src_off;
    uint32_t va_list_reg_dst;

    va_list_src_off = tacc_cg_ensure_top_is_scratch(state);
    va_list_reg_dst = tacc_cg_ensure_over_is_single(state, REG_VOLATILE);
    tacc_cg_pop(state);
    tacc_cg_pop(state);

    tacc_target_cg_memcpy(state,
                          MEMBASE_FP,
                          (uint32_t) va_list_src_off,
                          MEMBASE_REG,
                          va_list_reg_dst,
                          32,
                          3);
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

    /* load gr_offs */
    tacc_cg_output(state,
                   "\n\t ldr %s, [%s, #24]",
                   tacc_target_register_as_32(tmp_reg),
                   tacc_target_register_as_64(va_reg));
    tacc_cg_output(
        state, "\n\t cmp %s, #0", tacc_target_register_as_32(tmp_reg));
    tacc_cg_output(state, "\n\t b.ge 1f");
    tacc_cg_output(state,
                   "\n\t add %s, %s, #8",
                   tacc_target_register_as_32(tmp_reg),
                   tacc_target_register_as_32(tmp_reg));
    tacc_cg_output(state,
                   "\n\t str %s, [%s, #24]",
                   tacc_target_register_as_32(tmp_reg),
                   tacc_target_register_as_64(va_reg));
    /* load gr_top */
    tacc_cg_output(state,
                   "\n\t ldr %s, [%s, #8]",
                   tacc_target_register_as_64(va_reg),
                   tacc_target_register_as_64(va_reg));
    /*
     * compute gr_top + gr_offs. could technically have used ldrsw, but this is
     * easier.
     */
    tacc_cg_output(state,
                   "\n\t sbfx %s, %s, #0, #32",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(tmp_reg));
    tacc_cg_output(state,
                   "\n\t add %s, %s, %s",
                   tacc_target_register_as_64(va_reg),
                   tacc_target_register_as_64(va_reg),
                   tacc_target_register_as_64(tmp_reg));
    tacc_cg_output(state,
                   "\n\t ldr %s, [%s, #-8]", /* offset -8 because tmp_reg still
                                                holds the incremented offset */
                   tacc_target_register_as_64(va_reg),
                   tacc_target_register_as_64(va_reg));
    tacc_cg_output(state, "\n\t b 2f");

    tacc_cg_output(state, "\n1:");
    tacc_cg_output(state,
                   "\n\t ldr %s, [%s]",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(va_reg));
    tacc_cg_output(state,
                   "\n\t add %s, %s, #8",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(tmp_reg));
    tacc_cg_output(state,
                   "\n\t str %s, [%s]",
                   tacc_target_register_as_64(tmp_reg),
                   tacc_target_register_as_64(va_reg));
    tacc_cg_output(state,
                   "\n\t ldr %s, [%s, #-8]", /* offset -8 because tmp_reg still
                                                holds the incremented offset */
                   tacc_target_register_as_64(va_reg),
                   tacc_target_register_as_64(tmp_reg));

    tacc_cg_output(state, "\n2:");

    tacc_cg_push_reg(state, va_reg, arg_type);
}
