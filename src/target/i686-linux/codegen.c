#include "codegen.h"
#include "compile.h"
#include "global_object.h"
#include "machine.h"
#include "predef_func.h"
#include "target/codegen.h"
#include "target/i686-linux/registers.h"
#include "target/target.h"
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

static char *tacc_target_register_as_32(enum tacc_target_register reg) {
    switch (reg) {
    case REG_EAX:
        return "%eax";
    case REG_EBX:
        return "%ebx";
    case REG_ECX:
        return "%ecx";
    case REG_EDX:
        return "%edx";
    case REG_ESI:
        return "%esi";
    case REG_EDI:
        return "%edi";
    default:
        return "INVALID-32";
    }
}

static char *tacc_target_register_as_16(enum tacc_target_register reg) {
    switch (reg) {
    case REG_EAX:
        return "%ax";
    case REG_EBX:
        return "%bx";
    case REG_ECX:
        return "%cx";
    case REG_EDX:
        return "%dx";
    case REG_ESI:
        return "%si";
    case REG_EDI:
        return "%di";
    default:
        return "INVALID-16";
    }
}

static char *tacc_target_register_as_8(enum tacc_target_register reg) {
    switch (reg) {
    case REG_EAX:
        return "%al";
    case REG_EBX:
        return "%bl";
    case REG_ECX:
        return "%cl";
    case REG_EDX:
        return "%dl";
    case REG_ESI:
        return "%sil";
    case REG_EDI:
        return "%dil";
    default:
        return "INVALID-8";
    }
}

static char *tacc_target_register_name(enum tacc_target_register reg,
                                       size_t width) {
    switch (width) {
    case 32:
        return tacc_target_register_as_32(reg);
    case 16:
        return tacc_target_register_as_16(reg);
    case 8:
        return tacc_target_register_as_8(reg);
    default:
        tacc_assert(ASSERT_ICE, 0, "invalid width %d", width);
        return NULL;
    }
}

static char *tacc_target_op_suffix(size_t width) {
    switch (width) {
    case 32:
        return "l";
    case 16:
        return "w";
    case 8:
        return "b";
    default:
        tacc_assert(ASSERT_ICE, 0, "invalid width %d", width);
        return NULL;
    }
}

static void tacc_target_cg_int_pair(struct tacc_cg_state *state,
                                    struct tacc_val *val) {
    enum tacc_target_register register_place;
    enum tacc_target_register register_place_2;
    char *reg;

    register_place = tacc_target_cg_alloc_reg(state, REG_ANY);
    register_place_2 =
        tacc_target_cg_alloc_reg(state, REG_ANY & ~(register_place));

    reg = tacc_target_register_as_32(register_place);
    tacc_cg_output(
        state, "\n\t movl $0x%x, %s", val->value.int_value->low, reg);
    reg = tacc_target_register_as_32(register_place_2);
    tacc_cg_output(
        state, "\n\t movl $0x%x, %s", val->value.int_value->high, reg);

    tacc_cg_push_reg_pair(state, register_place, register_place_2, val->type);
}

void tacc_target_cg_move_reg_reg(struct tacc_cg_state *state,
                                 uint32_t from_reg,
                                 uint32_t to_reg) {
    tacc_cg_output(state,
                   "\n\t movl %s, %s",
                   tacc_target_register_as_32(from_reg),
                   tacc_target_register_as_32(to_reg));
}
void tacc_target_cg_move_f_reg_reg(struct tacc_cg_state *state,
                                   uint32_t from,
                                   uint32_t to,
                                   struct tacc_type *as_ty) {
    TACC_UNUSED(state);
    TACC_UNUSED(from);
    TACC_UNUSED(to);
    TACC_UNUSED(as_ty);
    tacc_assert(ASSERT_ICE, 0, "no fregs available");
}

void tacc_target_cg_int(struct tacc_cg_state *state, struct tacc_val *val) {
    enum tacc_target_register register_place;
    char *reg;
    size_t width;

    width = tacc_type_bit_width(val->type);

    if (width > 32) {
        tacc_target_cg_int_pair(state, val);
        return;
    }

    register_place = tacc_target_cg_alloc_reg(state, REG_ANY);

    reg = tacc_target_register_name(register_place, width);
    tacc_cg_output(state,
                   "\n\t mov%s $0x%x, %s",
                   tacc_target_op_suffix(width),
                   val->value.int_value->low,
                   reg);

    tacc_cg_push_reg(state, register_place, val->type);
}

void tacc_target_cg_adjust_top_for_return(struct tacc_cg_state *state,
                                          struct tacc_callitf *itf) {
    int offset;
    struct tacc_type *ty;

    if (itf->retval_kind == CALLITF_RETVAL_FLOAT_X87) {
        offset = tacc_cg_ensure_top_is_scratch(state);
        ty = tacc_cg_top_type(state);
        if (ty->kind == TYK_FLOAT) {
            tacc_cg_output(state, "\n\t flds %d(%%ebp)", offset);
        } else if (ty->kind == TYK_DOUBLE) {
            tacc_cg_output(state, "\n\t fldl %d(%%ebp)", offset);
        } else {
            tacc_cg_output(state, "\n\t fldt %d(%%ebp)", offset);
        }
        return;
    }
    tacc_assert(ASSERT_ICE, 0, "unknown retval reg class");
}

void tacc_target_cg_jump_to_return(struct tacc_cg_state *state) {
    tacc_cg_output(state, "\n\t jmp .L%u_epilog", state->func_name);
}

void tacc_target_cg_prelude(struct tacc_compiler *compiler) {
    TACC_UNUSED(compiler);
}

void tacc_target_cg_state_free(struct tacc_target_cg_state *state) {
    tacc_free(state);
}

void tacc_target_cg_narrow_top(struct tacc_cg_state *state,
                               struct tacc_type *to_type,
                               tacc_bool is_sext) {
    struct tacc_slot *slot;
    uint32_t top_place;
    size_t from_width;
    size_t to_width;

    slot = tacc_cg_get_top(state);
    from_width = tacc_type_bit_width(slot->ty);
    to_width = tacc_type_bit_width(to_type);

    if (from_width > 32 && to_width <= 32) {
        /* first cast to int and forget reg_2 */
        top_place = slot->place.pair.reg;
        if (tacc_type_is_signed(slot->ty)) {
            tacc_cg_pop(state);
            tacc_cg_push_reg(
                state, top_place, tacc_cg_basic_type(state, TYK_SINT));
        } else {
            tacc_cg_pop(state);
            tacc_cg_push_reg(
                state, top_place, tacc_cg_basic_type(state, TYK_UINT));
        }
    }

    /* leave high bits indeterminate */
    TACC_UNUSED(is_sext);
}

void tacc_target_cg_ext_top(struct tacc_cg_state *state,
                            struct tacc_type *type,
                            tacc_bool is_sext) {
    struct tacc_slot *slot;
    uint32_t top_place;
    uint32_t top_place_2;
    enum tacc_target_register top_reg;
    enum tacc_target_register top_reg_2;
    size_t from_width;
    size_t to_width;
    char *reg_name;
    char *reg_name_2;
    char *op_base;
    char *op_suff_from;
    char *op_suff_to;

    slot = tacc_cg_get_top(state);
    from_width = tacc_type_bit_width(slot->ty);
    to_width = tacc_type_bit_width(type);

    if (from_width == to_width) {
        /* Plain sign-conversion. */
        return;
    }

    if (from_width <= 32 && to_width > 32) {
        tacc_target_cg_ext_top(
            state, tacc_cg_basic_type(state, TYK_UINT), is_sext);
        top_reg = tacc_cg_ensure_top_is_single(state, REG_ANY);
        top_place = top_reg;
        top_reg_2 = tacc_target_cg_alloc_reg(state, REG_ANY);
        top_place_2 = top_reg_2;

        reg_name = tacc_target_register_name(top_reg, 32);
        reg_name_2 = tacc_target_register_name(top_reg_2, 32);
        tacc_cg_pop(state);
        tacc_cg_push_reg_pair(state, top_place, top_place_2, type);
        if (is_sext) {
            tacc_cg_output(state, "\n\t movl %s, %s", reg_name, reg_name_2);
            tacc_cg_output(state, "\n\t sarl $31, %s", reg_name_2);
        } else {
            tacc_cg_output(state, "\n\t xorl %s, %s", reg_name_2, reg_name_2);
        }
        return;
    }

    if (is_sext) {
        op_base = "movs";
    } else {
        op_base = "movz";
    }
    op_suff_from = tacc_target_op_suffix(from_width);
    op_suff_to = tacc_target_op_suffix(to_width);
    top_reg = tacc_cg_ensure_top_is_single(state, REG_ANY);
    reg_name = tacc_target_register_name(top_reg, from_width);
    reg_name_2 = tacc_target_register_name(top_reg, to_width);
    tacc_cg_output(state,
                   "\n\t %s%s%s %s, %s",
                   op_base,
                   op_suff_from,
                   op_suff_to,
                   reg_name,
                   reg_name_2);
}

void tacc_target_cg_xchg_reg_reg(struct tacc_cg_state *state,
                                 uint32_t reg_a,
                                 uint32_t reg_b) {
    char *a_name;
    char *b_name;
    a_name = tacc_target_register_as_32(reg_a);
    b_name = tacc_target_register_as_32(reg_b);
    tacc_cg_output(state, "\n\t xchgl %s, %s", a_name, b_name);
}

void tacc_target_cg_finalize(struct tacc_cg_state *state) {
    /* sp at 16k - 4 */
    tacc_cg_enter_prelude(state);
    tacc_cg_output(state, "\n\t pushl %%ebp");
    tacc_cg_output(state, "\n\t movl %%esp, %%ebp");

    /* sp at 16k - 8 */
    tacc_cg_output(state, "\n\t pushl %%ebx");
    /* sp at 16k - 12 */
    tacc_cg_output(state, "\n\t pushl %%esi");
    /* sp at 16k - 16 */
    tacc_cg_output(state, "\n\t pushl %%edi");

    /* no need to move params to stack, they should already all be on stack */

    tacc_cg_output(state,
                   "\n\t subl $%d, %%esp",
                   (int) (state->stack_alloc_high_water_mark + 0xF) & ~0xF);
    tacc_cg_leave_prelude(state);

    tacc_cg_output(state, "\n\t leal -12(%%ebp), %%esp");
    tacc_cg_output(state, "\n\t popl %%edi");
    tacc_cg_output(state, "\n\t popl %%esi");
    tacc_cg_output(state, "\n\t popl %%ebx");
    tacc_cg_output(state, "\n\t popl %%ebp");
    tacc_cg_output(state, "\n\t ret");
}

void tacc_target_cg_deref_int(struct tacc_cg_state *state,
                              struct tacc_type *int_type) {
    uint32_t reg_place;
    uint32_t reg_place_2;
    size_t load_width;
    uint32_t reg;
    uint32_t reg_2;

    load_width = tacc_type_bit_width(int_type);
    reg = tacc_cg_ensure_top_is_single(state, REG_ANY);
    if (load_width > 32) {
        reg_2 = tacc_target_cg_alloc_reg(state, REG_ANY & ~reg);
    }
    tacc_cg_pop(state);

    switch (load_width) {
    case 8:
    case 16:
    case 32:
        tacc_cg_output(state,
                       "\n\t mov%s (%s), %s",
                       tacc_target_op_suffix(load_width),
                       tacc_target_register_as_32(reg),
                       tacc_target_register_name(reg, load_width));
        reg_place = reg;
        tacc_cg_push_reg(state, reg_place, int_type);
        break;
    case 64:
        tacc_cg_output(state,
                       "\n\t movl 4(%s), %s",
                       tacc_target_register_as_32(reg),
                       tacc_target_register_as_32(reg_2));
        tacc_cg_output(state,
                       "\n\t movl (%s), %s",
                       tacc_target_register_as_32(reg),
                       tacc_target_register_as_32(reg));
        reg_place = reg;
        reg_place_2 = reg_2;
        tacc_cg_push_reg_pair(state, reg_place, reg_place_2, int_type);
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "invalid load width %d", load_width);
    }
}

void tacc_target_cg_store_int(struct tacc_cg_state *state,
                              struct tacc_type *int_type) {
    size_t store_width;
    uint32_t reg;
    uint32_t reg_2;
    uint32_t addr_reg;

    store_width = tacc_type_bit_width(int_type);
    if (store_width > 32) {
        reg = REG_ANY;
        reg_2 = REG_ANY;
        tacc_cg_ensure_top_is_pair(state, &reg, &reg_2);
    } else {
        reg = tacc_cg_ensure_top_is_single(state, REG_ANY);
    }
    addr_reg = tacc_cg_ensure_over_is_single(state, REG_ANY);

    switch (store_width) {
    case 8:
    case 16:
    case 32:
        tacc_cg_output(state,
                       "\n\t mov%s %s, (%s)",
                       tacc_target_op_suffix(store_width),
                       tacc_target_register_name(reg, store_width),
                       tacc_target_register_as_32(addr_reg));
        break;
    case 64:
        tacc_cg_output(state,
                       "\n\t movl %s, 4(%s)",
                       tacc_target_register_as_32(reg_2),
                       tacc_target_register_as_32(addr_reg));
        tacc_cg_output(state,
                       "\n\t movl %s, (%s)",
                       tacc_target_register_as_32(reg),
                       tacc_target_register_as_32(addr_reg));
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
    uint32_t reg_place;
    uint32_t reg;
    char *reg_name;

    reg = tacc_target_cg_alloc_reg(state, REG_ANY);
    reg_place = reg;

    reg_name = tacc_target_register_as_32(reg);
    tacc_cg_output(state, "\n\t leal %d(%%ebp), %s", offset, reg_name);
    tacc_cg_push_reg(
        state,
        reg_place,
        tacc_type_to_pointer(state->compiler->target->pointer_ty, ty, 1));
}

void tacc_target_cg_addrof_scratch(struct tacc_cg_state *state,
                                   uint32_t to_reg,
                                   int offset) {
    char *reg_name;

    reg_name = tacc_target_register_as_32(to_reg);
    tacc_cg_output(state, "\n\t leal %d(%%rbp), %s", offset, reg_name);
}

static tacc_bool tacc_target_type_fits_in_single_reg(struct tacc_type *ty) {
    if (ty->kind == TYK_PTR || ty->kind == TYK_LVALUE) {
        return 1;
    }
    if (tacc_type_is_integral(ty)) {
        if (tacc_type_bit_width(ty) <= 32) {
            return 1;
        }
    }
    return 0;
}

void tacc_target_cg_dup(struct tacc_cg_state *state) {
    struct tacc_slot *slot;
    uint32_t reg_place;
    uint32_t reg;
    uint32_t reg_2;
    uint32_t new_reg;
    uint32_t new_reg_2;

    slot = tacc_cg_get_top(state);
    if (tacc_target_type_fits_in_single_reg(slot->ty)) {
        reg = tacc_cg_ensure_top_is_single(state, REG_ANY);
        new_reg = tacc_target_cg_alloc_reg(state, REG_ANY & ~reg);
        tacc_target_cg_move_reg_reg(state, reg, new_reg);
        reg_place = new_reg;
        tacc_cg_push_reg(state, reg_place, slot->ty);
        return;
    }

    reg = REG_ANY;
    reg_2 = REG_ANY;
    tacc_cg_ensure_top_is_pair(state, &reg, &reg_2);
    new_reg = tacc_target_cg_alloc_reg(state, REG_ANY & ~reg);
    new_reg_2 = tacc_target_cg_alloc_reg(state, REG_ANY & ~(reg | new_reg));
    tacc_target_cg_move_reg_reg(state, reg, new_reg);
    tacc_target_cg_move_reg_reg(state, reg_2, new_reg_2);
    tacc_cg_push_reg_pair(state, new_reg, new_reg_2, slot->ty);
}

void tacc_target_cg_addrof_obj(struct tacc_cg_state *state,
                               struct tacc_global_object *object) {
    uint32_t reg;
    char *reg_name;
    struct tacc_string *symbol_name;

    reg = tacc_target_cg_alloc_reg(state, REG_ANY);
    reg_name = tacc_target_register_as_32(reg);
    symbol_name = tacc_get_name(state->compiler->namespaces, object->name_ref);
    tacc_cg_output(state,
                   "\n\t movl $%s, %s",
                   tacc_dynstring_as_str(symbol_name),
                   reg_name);
    tacc_cg_push_reg(state,
                     reg,
                     tacc_type_to_pointer(state->compiler->target->pointer_ty,
                                          object->extra.obj_type,
                                          1));
}

void tacc_target_cg_alloc_stack(struct tacc_cg_state *state, size_t space) {
#ifdef __M2__
    tacc_cg_output(state, "\n\t subl $%d, %%esp", space);
#else
    tacc_cg_output(state, "\n\t subl $%" PRIsz ", %%esp", space);
#endif
}

void tacc_target_cg_dealloc_stack(struct tacc_cg_state *state, size_t space) {
#ifdef __M2__
    tacc_cg_output(state, "\n\t addl $%d, %%esp", space);
#else
    tacc_cg_output(state, "\n\t addl $%" PRIsz ", %%esp", space);
#endif
}

void tacc_target_cg_load_scratch_part(struct tacc_cg_state *state,
                                      int offset,
                                      uint32_t to_reg,
                                      struct tacc_type *ty) {
    size_t width;

    tacc_assert(ASSERT_ICE,
                !tacc_type_is_floating(ty),
                "no float register to load from scratch");

    width = tacc_type_bit_width(ty);
    tacc_cg_output(state,
                   "\n\t mov%s %d(%%ebp), %s",
                   tacc_target_op_suffix(width),
                   offset,
                   tacc_target_register_name(to_reg, width));
}

void tacc_target_cg_load_scratch_pair(struct tacc_cg_state *state,
                                      int offset,
                                      uint32_t to_reg,
                                      uint32_t to_reg_2,
                                      struct tacc_type *ty) {
    size_t width;

    tacc_assert(ASSERT_ICE,
                !tacc_type_is_floating(ty),
                "no float register to load from scratch");

    width = tacc_type_bit_width(ty);
    tacc_cg_output(state,
                   "\n\t mov%s %d(%%ebp), %s",
                   tacc_target_op_suffix(width),
                   offset,
                   tacc_target_register_name(to_reg, width));
    tacc_cg_output(state,
                   "\n\t mov%s %d(%%ebp), %s",
                   tacc_target_op_suffix(width),
                   offset + 4,
                   tacc_target_register_name(to_reg_2, width));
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
    char *dst_reg;
    char *src_reg;
    size_t devnull;
    uint32_t tmp_valid;
    uint32_t tmp_reg;

    TACC_UNUSED(alignment);

    tmp_valid = REG_VOLATILE;
    if (src_base == MEMBASE_REG) {
        tmp_valid = tmp_valid & ~src_descriptor;
        src_reg = tacc_target_register_as_32(src_descriptor);
        src_offset = 0;
    } else if (src_base == MEMBASE_FP) {
        src_reg = "%ebp";
        src_offset = (int32_t) src_descriptor;
    } else {
        src_reg = "%esp";
        src_offset = (int32_t) src_descriptor;
    }
    if (dst_base == MEMBASE_REG) {
        tmp_valid = tmp_valid & ~dst_descriptor;
        dst_reg = tacc_target_register_as_32(dst_descriptor);
        dst_offset = 0;
    } else if (dst_base == MEMBASE_FP) {
        dst_reg = "%ebp";
        dst_offset = (int32_t) dst_descriptor;
    } else {
        dst_reg = "%esp";
        dst_offset = (int32_t) dst_descriptor;
    }

    i = 0;
    if (size >= 4) {
        tmp_reg = tacc_target_cg_alloc_reg(state, tmp_valid);
        for (devnull = i; i < size; i = i + 4) {
            tacc_cg_output(state,
                           "\n\t movl %d(%s), %s",
                           (int) i + src_offset,
                           src_reg,
                           tacc_target_register_as_32(tmp_reg));
            tacc_cg_output(state,
                           "\n\t movl %s, %d(%s)",
                           tacc_target_register_as_32(tmp_reg),
                           (int) i + dst_offset,
                           dst_reg);
        }
    }
    if (size >= 2) {
        tmp_reg = tacc_target_cg_alloc_freg(state, tmp_valid);
        for (devnull = i; i < size; i = i + 2) {
            tacc_cg_output(state,
                           "\n\t movw %d(%s), %s",
                           (int) i + src_offset,
                           src_reg,
                           tacc_target_register_as_16(tmp_reg));
            tacc_cg_output(state,
                           "\n\t movw %s, %d(%s)",
                           tacc_target_register_as_16(tmp_reg),
                           (int) i + dst_offset,
                           dst_reg);
        }
    }
    tmp_reg = tacc_target_cg_alloc_reg(state, tmp_valid);
    for (devnull = i; i < size; i = i + 1) {
        tacc_cg_output(state,
                       "\n\t movb %d(%s), %s",
                       (int) i + src_offset,
                       src_reg,
                       tacc_target_register_as_8(tmp_reg));
        tacc_cg_output(state,
                       "\n\t movb %s, %d(%s)",
                       tacc_target_register_as_8(tmp_reg),
                       (int) i + dst_offset,
                       dst_reg);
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

    TACC_UNUSED(alignment);

    i = 0;
    tmp_reg = tacc_target_cg_alloc_reg(state, REG_VOLATILE);
    if (size >= 4) {
        for (devnull = i; i < size; i = i + 4) {
            tacc_cg_output(state,
                           "\n\t movl %s, %d(%%ebp)",
                           tacc_target_register_as_32(tmp_reg),
                           (int) i + offset);
        }
    }
    if (size >= 2) {
        for (devnull = i; i < size; i = i + 2) {
            tacc_cg_output(state,
                           "\n\t movw %s, %d(%%ebp)",
                           tacc_target_register_as_16(tmp_reg),
                           (int) i + offset);
        }
    }
    for (devnull = i; i < size; i = i + 1) {
        tacc_cg_output(state,
                       "\n\t movb %s, %d(%%ebp)",
                       tacc_target_register_as_8(tmp_reg),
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
                (size & 3) == 0,
                "move_scratch_to_stack: not a multiple of 4");
    for (i = 0; i < size; i = i + 4) {
        tacc_cg_output(
            state, "\n\t movl %d(%%ebp), %%eax", from_fp_offset + (int) i);
        tacc_cg_output(
            state, "\n\t movl %%eax, %d(%%esp)", to_sp_offset + (int) i);
    }
}

void tacc_target_cg_store_reg_to_scratch(struct tacc_cg_state *state,
                                         int offset,
                                         uint32_t reg,
                                         struct tacc_type *ty) {
    tacc_cg_output(state,
                   "\n\t mov%s %s, %d(%%ebp)",
                   tacc_target_op_suffix(tacc_type_bit_width(ty)),
                   tacc_target_register_name(reg, tacc_type_bit_width(ty)),
                   offset);
}

void tacc_target_cg_store_f_reg_to_scratch(struct tacc_cg_state *state,
                                           int offset,
                                           uint32_t reg,
                                           struct tacc_type *ty) {
    TACC_UNUSED(state);
    TACC_UNUSED(offset);
    TACC_UNUSED(reg);
    TACC_UNUSED(ty);
    tacc_assert(ASSERT_ICE, 0, "float regs don't exist");
}

void tacc_target_cg_store_reg_pair_to_scratch(struct tacc_cg_state *state,
                                              int offset,
                                              uint32_t reg,
                                              uint32_t reg_2) {
    tacc_cg_output(state,
                   "\n\t movl %s, %d(%%ebp)",
                   tacc_target_register_as_32(reg),
                   offset);
    tacc_cg_output(state,
                   "\n\t movl %s, %d(%%ebp)",
                   tacc_target_register_as_32(reg_2),
                   offset + 4);
}

void tacc_target_cg_call_top(struct tacc_cg_state *state,
                             struct tacc_callitf *itf) {
    struct tacc_slot *slot;

    TACC_UNUSED(itf);

    slot = tacc_cg_get_top(state);

    tacc_assert(ASSERT_ICE,
                slot->place_kind == PLACE_SCRATCH,
                "expected callee pointer to be in scratch");
    tacc_cg_output(state, "\n\t movl %d(%%ebp), %%eax", slot->place.offset);
    tacc_cg_pop(state);
    tacc_cg_output(state, "\n\t call *%%eax");
}

void tacc_target_cg_normalize_retval(struct tacc_cg_state *state,
                                     struct tacc_callitf *itf,
                                     struct tacc_type *return_ty) {
    int offset;

    switch (itf->retval_kind) {
    case CALLITF_RETVAL_FLOAT_X87:
        offset = tacc_cg_alloc_scratch(state, 12, 2);
        tacc_cg_output(state, "\n\t fstpt %d(%%ebp)", offset);
        tacc_cg_push_scratch(
            state, offset, tacc_cg_basic_type(state, TYK_LONGDOUBLE));
        tacc_cg_convert_top(state, return_ty);
        break;
    default:
        tacc_assert(ASSERT_ICE,
                    0,
                    "this retval should have been normalized by generic code");
        break;
    }
}

void tacc_target_cg_convert_float(struct tacc_cg_state *state,
                                  struct tacc_type *to_type) {
    int offset;
    struct tacc_slot *slot;

    slot = tacc_cg_get_top(state);
    if (tacc_type_is_compatible(slot->ty, to_type)) {
        return;
    }
    offset = tacc_cg_ensure_top_is_scratch(state);
    if (slot->ty->kind == TYK_LONGDOUBLE) {
        tacc_cg_output(state, "\n\t fldt %d(%%ebp)", offset);
    } else if (slot->ty->kind == TYK_DOUBLE) {
        tacc_cg_output(state, "\n\t fldl %d(%%ebp)", offset);
    } else {
        tacc_cg_output(state, "\n\t flds %d(%%ebp)", offset);
    }
    if (to_type->kind == TYK_LONGDOUBLE) {
        tacc_cg_output(state, "\n\t fstpt %d(%%ebp)", offset);
    } else if (to_type->kind == TYK_DOUBLE) {
        tacc_cg_output(state, "\n\t fstpl %d(%%ebp)", offset);
    } else {
        tacc_cg_output(state, "\n\t fstps %d(%%ebp)", offset);
    }
    tacc_cg_pop(state);
    tacc_cg_push_scratch(state, offset, to_type);
}

void tacc_target_cg_deref_float(struct tacc_cg_state *state,
                                struct tacc_type *float_type) {
    int offset;
    uint32_t ptr_reg;

    offset = tacc_cg_alloc_scratch(
        state, tacc_type_size(float_type), tacc_type_alignment_p2(float_type));
    ptr_reg = tacc_cg_ensure_top_is_single(state, REG_ANY);
    if (float_type->kind == TYK_LONGDOUBLE) {
        tacc_cg_output(
            state, "\n\t fldt (%s)", tacc_target_register_as_32(ptr_reg));
        tacc_cg_output(state, "\n\t fstpt %d(%%ebp)", offset);
    } else if (float_type->kind == TYK_DOUBLE) {
        tacc_cg_output(
            state, "\n\t fldl (%s)", tacc_target_register_as_32(ptr_reg));
        tacc_cg_output(state, "\n\t fstpl %d(%%ebp)", offset);
    } else {
        tacc_cg_output(
            state, "\n\t flds (%s)", tacc_target_register_as_32(ptr_reg));
        tacc_cg_output(state, "\n\t fstps %d(%%ebp)", offset);
    }
    tacc_cg_pop(state);
    tacc_cg_push_scratch(state, offset, float_type);
}

void tacc_target_cg_deref_into_scratch(struct tacc_cg_state *state,
                                       struct tacc_type *type) {
    size_t size;
    size_t alignment;
    int offset;
    size_t devnull;

    size = tacc_type_size(type);
    alignment = tacc_type_alignment_p2(type);
    offset = tacc_cg_alloc_scratch(state, size, alignment);

    tacc_cg_ensure_top_is_single(state, REG_ESI);
    tacc_target_cg_alloc_reg(state, REG_ECX);
    tacc_cg_output(state, "\n\t leal %d(%%ebp), %%edi", offset);
    if (size & 1) {
        tacc_cg_output(state, "\n\t mov $%d, %%ecx", (int) size);
        tacc_cg_output(state, "\n\t rep movsb");
    } else if (size & 3) {
        tacc_cg_output(state, "\n\t mov $%d, %%ecx", (int) (size >> 1));
        tacc_cg_output(state, "\n\t rep movsw");
    } else if (size & 7) {
        tacc_cg_output(state, "\n\t mov $%d, %%ecx", (int) (size >> 2));
        tacc_cg_output(state, "\n\t rep movsd");
    }

    tacc_cg_pop(state);
    tacc_cg_push_scratch(state, offset, type);
    TACC_UNUSED(devnull);
}

void tacc_target_cg_store_float(struct tacc_cg_state *state,
                                struct tacc_type *float_type) {
    int offset;
    uint32_t ptr_reg;

    offset = tacc_cg_ensure_top_is_scratch(state);
    ptr_reg = tacc_cg_ensure_over_is_single(state, REG_ANY);
    if (float_type->kind == TYK_LONGDOUBLE) {
        tacc_cg_output(state, "\n\t fldt %d(%%ebp)", offset);
        tacc_cg_output(
            state, "\n\t fstpt (%s)", tacc_target_register_as_32(ptr_reg));
    } else if (float_type->kind == TYK_DOUBLE) {
        tacc_cg_output(state, "\n\t fldl %d(%%ebp)", offset);
        tacc_cg_output(
            state, "\n\t fstpl (%s)", tacc_target_register_as_32(ptr_reg));
    } else {
        tacc_cg_output(state, "\n\t flds %d(%%ebp)", offset);
        tacc_cg_output(
            state, "\n\t fstps (%s)", tacc_target_register_as_32(ptr_reg));
    }
    tacc_cg_pop(state);
    tacc_cg_pop(state);
}

void tacc_target_cg_store_aggregate(struct tacc_cg_state *state,
                                    struct tacc_type *aggr_type) {
    uint32_t ptr_reg;
    int offset;

    ptr_reg = tacc_cg_ensure_over_is_single(state, REG_ANY);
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
    int offset;

    offset = tacc_cg_alloc_scratch(state, 12, 2);
    tacc_cg_output(state, "\n\t fldt .Lfloat_%d", index);
    tacc_cg_output(state, "\n\t fstpt %d(%%ebp)", offset);

    tacc_cg_push_scratch(
        state, offset, tacc_cg_basic_type(state, TYK_LONGDOUBLE));
}

void tacc_target_cg_string(struct tacc_cg_state *state,
                           int index,
                           struct tacc_type *ty) {
    uint32_t reg;

    reg = tacc_target_cg_alloc_reg(state, REG_ANY);
    tacc_cg_output(state,
                   "\n\t leal .Lstring_%d, %s",
                   index,
                   tacc_target_register_as_32(reg));

    tacc_cg_push_reg(state, reg, ty);
}

void tacc_target_cg_copy_param(struct tacc_cg_state *state,
                               struct tacc_callitf_part *in_place,
                               struct tacc_local_var *locvar_place) {
    TACC_UNUSED(state);
    TACC_UNUSED(in_place);
    TACC_UNUSED(locvar_place);
    tacc_assert(ASSERT_ICE, 0, "no special argument places");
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
    uint32_t l_reg_2;
    uint32_t r_reg;
    uint32_t r_reg_2;
    enum tacc_predef_func_id func_id;
    char *op;
    struct tacc_type *ty;
    tacc_bool is_signed;
    tacc_bool is_cmp;
    size_t width;

    width = tacc_type_bit_width(tacc_cg_over_type(state));
    is_signed = tacc_type_is_signed(tacc_cg_over_type(state));

    if (width > 32) {
        if (binop_kind == EX_SHL || binop_kind == EX_SHR) {
            r_reg = tacc_cg_ensure_top_is_single(state, REG_ECX);
            l_reg = REG_ANY & ~REG_ECX;
            l_reg_2 = REG_ANY & ~REG_ECX;
            tacc_cg_ensure_over_is_pair(state, &l_reg, &l_reg_2);
            tacc_cg_pop(state);
            tacc_cg_pop(state);

            tacc_cg_output(state, "\n\t test $0x20, %%cl");
            tacc_cg_output(state, "\n\t jnz 1f");

            /* shift < 32 */
            if (binop_kind == EX_SHL) {
                tacc_cg_output(state,
                               "\n\t shldl %%cl, %s, %s",
                               tacc_target_register_as_32(l_reg),
                               tacc_target_register_as_32(l_reg_2));
                tacc_cg_output(state,
                               "\n\t shll %%cl, %s",
                               tacc_target_register_as_32(l_reg));
            } else {
                tacc_cg_output(state,
                               "\n\t shrdl %%cl, %s, %s",
                               tacc_target_register_as_32(l_reg_2),
                               tacc_target_register_as_32(l_reg));
                if (is_signed) {
                    tacc_cg_output(state,
                                   "\n\t sarl %%cl, %s",
                                   tacc_target_register_as_32(l_reg_2));
                } else {
                    tacc_cg_output(state,
                                   "\n\t shrl %%cl, %s",
                                   tacc_target_register_as_32(l_reg_2));
                }
            }
            tacc_cg_output(state, "\n\t jmp 2f");
            tacc_cg_output(state, "\n1:");

            /* shift >= 32 */
            if (binop_kind == EX_SHL) {
                tacc_cg_output(state,
                               "\n\t movl %s, %s",
                               tacc_target_register_as_32(l_reg),
                               tacc_target_register_as_32(l_reg_2));
                tacc_cg_output(state,
                               "\n\t shll %%cl, %s",
                               tacc_target_register_as_32(l_reg_2));
                tacc_cg_output(state,
                               "\n\t xorl %s, %s",
                               tacc_target_register_as_32(l_reg),
                               tacc_target_register_as_32(l_reg));
            } else {
                tacc_cg_output(state,
                               "\n\t movl %s, %s",
                               tacc_target_register_as_32(l_reg_2),
                               tacc_target_register_as_32(l_reg));
                if (is_signed) {
                    tacc_cg_output(state,
                                   "\n\t sarl %%cl, %s",
                                   tacc_target_register_as_32(l_reg));
                    tacc_cg_output(state,
                                   "\n\t sarl $31, %s",
                                   tacc_target_register_as_32(l_reg_2));
                } else {
                    tacc_cg_output(state,
                                   "\n\t shrl %%cl, %s",
                                   tacc_target_register_as_32(l_reg));
                    tacc_cg_output(state,
                                   "\n\t xorl %s, %s",
                                   tacc_target_register_as_32(l_reg_2),
                                   tacc_target_register_as_32(l_reg_2));
                }
            }

            tacc_cg_output(state, "\n2:");

            tacc_cg_push_reg_pair(state, l_reg, l_reg_2, output_type);
            return;
        }

        l_reg = REG_ANY;
        l_reg_2 = REG_ANY;
        tacc_cg_ensure_over_is_pair(state, &l_reg, &l_reg_2);
        r_reg = REG_ANY & ~(l_reg | l_reg_2);
        r_reg_2 = r_reg;
        tacc_cg_ensure_top_is_pair(state, &r_reg, &r_reg_2);

        switch (binop_kind) {
        case EX_ADD:
            tacc_cg_pop(state);
            tacc_cg_pop(state);
            tacc_cg_output(state,
                           "\n\t addl %s, %s",
                           tacc_target_register_as_32(r_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_output(state,
                           "\n\t adcl %s, %s",
                           tacc_target_register_as_32(r_reg_2),
                           tacc_target_register_as_32(l_reg_2));
            tacc_cg_push_reg_pair(state, l_reg, l_reg_2, output_type);

            break;
        case EX_SUB:
            tacc_cg_pop(state);
            tacc_cg_pop(state);
            tacc_cg_output(state,
                           "\n\t subl %s, %s",
                           tacc_target_register_as_32(r_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_output(state,
                           "\n\t sbbl %s, %s",
                           tacc_target_register_as_32(r_reg_2),
                           tacc_target_register_as_32(l_reg_2));
            tacc_cg_push_reg_pair(state, l_reg, l_reg_2, output_type);

            break;
        case EX_MUL:
            ty = tacc_cg_push_func(state, PREDEF__TACCRT_MULDI3);
            tacc_cg_rot(state);
            tacc_cg_rot(state);
            tacc_cg_call(state, ty, 2);
            break;
        case EX_DIV:
            if (is_signed) {
                func_id = PREDEF__TACCRT_DIVDI3;
            } else {
                func_id = PREDEF__TACCRT_UDIVDI3;
            }
            ty = tacc_cg_push_func(state, func_id);
            tacc_cg_rot(state);
            tacc_cg_rot(state);
            tacc_cg_call(state, ty, 2);
            break;
        case EX_REM:
            if (is_signed) {
                func_id = PREDEF__TACCRT_MODDI3;
            } else {
                func_id = PREDEF__TACCRT_UMODDI3;
            }
            ty = tacc_cg_push_func(state, func_id);
            tacc_cg_rot(state);
            tacc_cg_rot(state);
            tacc_cg_call(state, ty, 2);
            break;
        case EX_BAND:
            tacc_cg_pop(state);
            tacc_cg_pop(state);
            tacc_cg_output(state,
                           "\n\t andl %s, %s",
                           tacc_target_register_as_32(r_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_output(state,
                           "\n\t andl %s, %s",
                           tacc_target_register_as_32(r_reg_2),
                           tacc_target_register_as_32(l_reg_2));
            tacc_cg_push_reg_pair(state, l_reg, l_reg_2, output_type);

            break;
        case EX_BOR:
            tacc_cg_pop(state);
            tacc_cg_pop(state);
            tacc_cg_output(state,
                           "\n\t orl %s, %s",
                           tacc_target_register_as_32(r_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_output(state,
                           "\n\t orl %s, %s",
                           tacc_target_register_as_32(r_reg_2),
                           tacc_target_register_as_32(l_reg_2));
            tacc_cg_push_reg_pair(state, l_reg, l_reg_2, output_type);

            break;
        case EX_BXOR:
            tacc_cg_pop(state);
            tacc_cg_pop(state);
            tacc_cg_output(state,
                           "\n\t xorl %s, %s",
                           tacc_target_register_as_32(r_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_output(state,
                           "\n\t xorl %s, %s",
                           tacc_target_register_as_32(r_reg_2),
                           tacc_target_register_as_32(l_reg_2));
            tacc_cg_push_reg_pair(state, l_reg, l_reg_2, output_type);

            break;
        case EX_EQ:
            tacc_cg_pop(state);
            tacc_cg_pop(state);
            tacc_cg_output(state,
                           "\n\t cmpl %s, %s",
                           tacc_target_register_as_32(l_reg),
                           tacc_target_register_as_32(r_reg));
            tacc_cg_output(
                state, "\n\t sete %s", tacc_target_register_as_8(r_reg));
            tacc_cg_output(state,
                           "\n\t cmpl %s, %s",
                           tacc_target_register_as_32(l_reg_2),
                           tacc_target_register_as_32(r_reg_2));
            tacc_cg_output(
                state, "\n\t sete %s", tacc_target_register_as_8(l_reg));
            tacc_cg_output(state,
                           "\n\t andb %s, %s",
                           tacc_target_register_as_8(r_reg),
                           tacc_target_register_as_8(l_reg));
            tacc_cg_output(state,
                           "\n\t movzbl %s, %s",
                           tacc_target_register_as_8(l_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_push_reg(state, l_reg, output_type);
            break;
        case EX_NE:
            tacc_cg_pop(state);
            tacc_cg_pop(state);
            tacc_cg_output(state,
                           "\n\t cmpl %s, %s",
                           tacc_target_register_as_32(l_reg),
                           tacc_target_register_as_32(r_reg));
            tacc_cg_output(
                state, "\n\t setne %s", tacc_target_register_as_8(r_reg));
            tacc_cg_output(state,
                           "\n\t cmpl %s, %s",
                           tacc_target_register_as_32(l_reg_2),
                           tacc_target_register_as_32(r_reg_2));
            tacc_cg_output(
                state, "\n\t setne %s", tacc_target_register_as_8(l_reg));
            tacc_cg_output(state,
                           "\n\t orb %s, %s",
                           tacc_target_register_as_8(r_reg),
                           tacc_target_register_as_8(l_reg));
            tacc_cg_output(state,
                           "\n\t movzbl %s, %s",
                           tacc_target_register_as_8(l_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_push_reg(state, l_reg, output_type);
            break;
        case EX_LE:
            tacc_cg_pop(state);
            tacc_cg_pop(state);
            tacc_cg_output(state,
                           "\n\t cmpl %s, %s",
                           tacc_target_register_as_32(l_reg),
                           tacc_target_register_as_32(r_reg));
            tacc_cg_output(state,
                           "\n\t sbbl %s, %s",
                           tacc_target_register_as_32(l_reg_2),
                           tacc_target_register_as_32(r_reg_2));
            if (is_signed) {
                tacc_cg_output(
                    state, "\n\t setge %s", tacc_target_register_as_8(l_reg));
            } else {
                tacc_cg_output(
                    state, "\n\t setae %s", tacc_target_register_as_8(l_reg));
            }
            tacc_cg_output(state,
                           "\n\t movzbl %s, %s",
                           tacc_target_register_as_8(l_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_push_reg(state, l_reg, output_type);
            break;
        case EX_LT:
            tacc_cg_pop(state);
            tacc_cg_pop(state);
            tacc_cg_output(state,
                           "\n\t cmpl %s, %s",
                           tacc_target_register_as_32(r_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_output(state,
                           "\n\t sbbl %s, %s",
                           tacc_target_register_as_32(r_reg_2),
                           tacc_target_register_as_32(l_reg_2));
            if (is_signed) {
                tacc_cg_output(
                    state, "\n\t setl %s", tacc_target_register_as_8(l_reg));
            } else {
                tacc_cg_output(
                    state, "\n\t setb %s", tacc_target_register_as_8(l_reg));
            }
            tacc_cg_output(state,
                           "\n\t movzbl %s, %s",
                           tacc_target_register_as_8(l_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_push_reg(state, l_reg, output_type);
            break;
        case EX_GE:
            tacc_cg_pop(state);
            tacc_cg_pop(state);
            tacc_cg_output(state,
                           "\n\t cmpl %s, %s",
                           tacc_target_register_as_32(r_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_output(state,
                           "\n\t sbbl %s, %s",
                           tacc_target_register_as_32(r_reg_2),
                           tacc_target_register_as_32(l_reg_2));
            if (is_signed) {
                tacc_cg_output(
                    state, "\n\t setge %s", tacc_target_register_as_8(l_reg));
            } else {
                tacc_cg_output(
                    state, "\n\t setae %s", tacc_target_register_as_8(l_reg));
            }
            tacc_cg_output(state,
                           "\n\t movzbl %s, %s",
                           tacc_target_register_as_8(l_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_push_reg(state, l_reg, output_type);
            break;
        case EX_GT:
            tacc_cg_pop(state);
            tacc_cg_pop(state);
            tacc_cg_output(state,
                           "\n\t cmpl %s, %s",
                           tacc_target_register_as_32(l_reg),
                           tacc_target_register_as_32(r_reg));
            tacc_cg_output(state,
                           "\n\t sbbl %s, %s",
                           tacc_target_register_as_32(l_reg_2),
                           tacc_target_register_as_32(r_reg_2));
            if (is_signed) {
                tacc_cg_output(
                    state, "\n\t setl %s", tacc_target_register_as_8(l_reg));
            } else {
                tacc_cg_output(
                    state, "\n\t setb %s", tacc_target_register_as_8(l_reg));
            }
            tacc_cg_output(state,
                           "\n\t movzbl %s, %s",
                           tacc_target_register_as_8(l_reg),
                           tacc_target_register_as_32(l_reg));
            tacc_cg_push_reg(state, l_reg, output_type);
            break;
        default:
            tacc_assert(ASSERT_ICE, 0, "bad binop");
            break;
        }
        return;
    }

    if (binop_kind == EX_DIV || binop_kind == EX_REM) {
        tacc_cg_ensure_over_is_single(state, REG_EAX);
        r_reg =
            tacc_cg_ensure_top_is_single(state, REG_ANY & ~(REG_EAX | REG_EDX));
        tacc_target_cg_alloc_reg(state, REG_EDX);

        tacc_assert(ASSERT_ICE,
                    width == 32,
                    "div: integer promotions didn't do what I thought");
        if (is_signed) {
            tacc_cg_output(state, "\n\t cltd");
            tacc_cg_output(
                state, "\n\t idivl %s", tacc_target_register_as_32(r_reg));
        } else {
            tacc_cg_output(state, "\n\t xor %%edx, %%edx");
            tacc_cg_output(
                state, "\n\t divl %s", tacc_target_register_as_32(r_reg));
        }
        tacc_cg_pop(state);
        tacc_cg_pop(state);
        if (binop_kind == EX_DIV) {
            tacc_cg_push_reg(state, REG_EAX, output_type);
        } else {
            tacc_cg_push_reg(state, REG_EDX, output_type);
        }
        return;
    }

    is_cmp = 0;
    switch (binop_kind) {
    case EX_ADD:
        op = "add";
        break;
    case EX_SUB:
        op = "sub";
        break;
    case EX_MUL:
        op = "imul";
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
    case EX_SHR:
        r_reg = tacc_cg_ensure_top_is_single(state, REG_ECX);
        l_reg = tacc_cg_ensure_over_is_single(state, REG_ANY & ~REG_ECX);
        tacc_cg_pop(state);
        tacc_cg_pop(state);

        if (is_signed) {
            if (binop_kind == EX_SHL) {
                op = "sal";
            } else {
                op = "sar";
            }
        } else {
            if (binop_kind == EX_SHL) {
                op = "shl";
            } else {
                op = "shr";
            }
        }

        /* l-sized shift is always right; cl > sizeof(ty) is UB */
        tacc_cg_output(
            state, "\n\t %sl %%cl, %s", op, tacc_target_register_as_32(l_reg));

        tacc_cg_push_reg(state, l_reg, output_type);
        return;
    case EX_EQ:
        op = "sete";
        is_cmp = 1;
        break;
    case EX_NE:
        op = "setne";
        is_cmp = 1;
        break;
    case EX_LE:
        is_cmp = 1;
        if (is_signed) {
            op = "setle";
        } else {
            op = "setbe";
        }
        break;
    case EX_LT:
        is_cmp = 1;
        if (is_signed) {
            op = "setl";
        } else {
            op = "setb";
        }
        break;
    case EX_GE:
        is_cmp = 1;
        if (is_signed) {
            op = "setge";
        } else {
            op = "setae";
        }
        break;
    case EX_GT:
        is_cmp = 1;
        if (is_signed) {
            op = "setg";
        } else {
            op = "seta";
        }
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "can't generate code for this binop");
        return;
    }

    l_reg = tacc_cg_ensure_over_is_single(state, REG_ANY);
    r_reg = tacc_cg_ensure_top_is_single(state, REG_ANY & ~l_reg);

    tacc_cg_pop(state);
    tacc_cg_pop(state);

    if (binop_kind == EX_SHL || binop_kind == EX_SHR) {
        tacc_cg_output(state,
                       "\n\t %s%s %s, %s",
                       op,
                       tacc_target_op_suffix(width),
                       tacc_target_register_as_8(r_reg),
                       tacc_target_register_name(l_reg, width));
    } else if (is_cmp) {
        tacc_cg_output(state,
                       "\n\t cmp%s %s, %s",
                       tacc_target_op_suffix(width),
                       tacc_target_register_name(r_reg, width),
                       tacc_target_register_name(l_reg, width));
        tacc_cg_output(
            state, "\n\t %s %s", op, tacc_target_register_as_8(l_reg));
        tacc_cg_output(state,
                       "\n\t movzbl %s, %s",
                       tacc_target_register_as_8(l_reg),
                       tacc_target_register_as_32(l_reg));
    } else {
        tacc_cg_output(state,
                       "\n\t %s%s %s, %s",
                       op,
                       tacc_target_op_suffix(width),
                       tacc_target_register_name(r_reg, width),
                       tacc_target_register_name(l_reg, width));
    }
    tacc_cg_push_reg(state, l_reg, output_type);
}

void tacc_target_cg_float_binop(struct tacc_cg_state *state,
                                enum tacc_expr_kind binop_kind,
                                struct tacc_type *output_type) {

    uint32_t out_reg;
    uint32_t out_reg_2;
    char *access_suffix;
    int offset;
    tacc_bool is_cmp;
    char *op;
    struct tacc_type *ty;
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

    if (ty->kind == TYK_LONGDOUBLE) {
        access_suffix = "t";
    } else if (ty->kind == TYK_DOUBLE) {
        access_suffix = "l";
    } else {
        access_suffix = "s";
    }

    offset = tacc_cg_ensure_top_is_scratch(state);
    tacc_cg_output(state, "\n\t fld%s %d(%%ebp)", access_suffix, offset);
    tacc_cg_pop(state);
    offset = tacc_cg_ensure_top_is_scratch(state);
    tacc_cg_output(state, "\n\t fld%s %d(%%ebp)", access_suffix, offset);
    tacc_cg_pop(state);

    is_cmp = 0;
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
        is_cmp = 1;
        op = "ucom";
        out_reg = tacc_target_cg_alloc_reg(state, REG_ANY);
        out_reg_2 = tacc_target_cg_alloc_reg(state, REG_ANY & ~out_reg);
        break;
    case EX_LE:
    case EX_LT:
        is_cmp = 1;
        op = "com";
        out_reg = tacc_target_cg_alloc_reg(state, REG_ANY);
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "can't generate code for this binop");
        return;
    }

    if (is_cmp) {
        tacc_cg_output(state, "\n\t fxch %%st(1)");
        tacc_cg_output(state, "\n\t f%sip", op);
        tacc_cg_output(state, "\n\t fstp %%st(0)");
        switch (actual_binop_kind) {
        case EX_EQ:
            tacc_cg_output(
                state, "\n\t setnp %s", tacc_target_register_as_8(out_reg));
            tacc_cg_output(
                state, "\n\t sete %s", tacc_target_register_as_8(out_reg_2));
            tacc_cg_output(state,
                           "\n\t and %s, %s",
                           tacc_target_register_as_8(out_reg_2),
                           tacc_target_register_as_8(out_reg));
            break;
        case EX_NE:
            tacc_cg_output(
                state, "\n\t setp %s", tacc_target_register_as_8(out_reg));
            tacc_cg_output(
                state, "\n\t setne %s", tacc_target_register_as_8(out_reg_2));
            tacc_cg_output(state,
                           "\n\t or %s, %s",
                           tacc_target_register_as_8(out_reg_2),
                           tacc_target_register_as_8(out_reg));
            break;
        case EX_LT:
            tacc_cg_output(
                state, "\n\t seta %s", tacc_target_register_as_8(out_reg));
            break;
        case EX_LE:
            tacc_cg_output(
                state, "\n\t setnb %s", tacc_target_register_as_8(out_reg));
            break;
        default:
            tacc_assert(ASSERT_ICE, 0, "bad comparison binop");
        }
        tacc_cg_output(state,
                       "\n\t movzbl %s, %s",
                       tacc_target_register_as_8(out_reg),
                       tacc_target_register_as_32(out_reg));
        tacc_cg_push_reg(state, out_reg, output_type);
        return;
    }
    tacc_cg_output(state, "\n\t f%sp %%st(1)", op);
    /* reuse scratch */
    tacc_cg_output(state, "\n\t fstp%s %d(%%ebp)", access_suffix, offset);
    tacc_cg_push_scratch(state, offset, output_type);
}

int tacc_target_cg_branch_if_false(struct tacc_cg_state *state,
                                   int to_label_maybe) {
    uint32_t b_reg;
    int label;

    b_reg = tacc_cg_ensure_top_is_single(state, REG_ANY);
    tacc_cg_pop(state);

    label = to_label_maybe;
    if (label == 0) {
        label = tacc_cg_new_label(state);
    }

    tacc_cg_output(state,
                   "\n\t testl %s, %s",
                   tacc_target_register_as_32(b_reg),
                   tacc_target_register_as_32(b_reg));
    tacc_cg_output(
        state, "\n\t jz .Ltacc_%s_%d", tacc_cg_func_name_as_str(state), label);

    return label;
}

int tacc_target_cg_branch(struct tacc_cg_state *state, int to_label_maybe) {
    int label;

    label = to_label_maybe;
    if (label == 0) {
        label = tacc_cg_new_label(state);
    }

    tacc_cg_output(
        state, "\n\t jmp .Ltacc_%s_%d", tacc_cg_func_name_as_str(state), label);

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
                   "\n\t jmp .Ltaccnamed_%s_%s",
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

    b_reg = tacc_cg_ensure_top_is_single(state, REG_ANY);
    tacc_cg_pop(state);

    tacc_cg_output(state,
                   "\n\t testl %s, %s",
                   tacc_target_register_as_32(b_reg),
                   tacc_target_register_as_32(b_reg));
    tacc_cg_output(state,
                   "\n\t jz .Ltacc_%s_%d",
                   tacc_cg_func_name_as_str(state),
                   to_label);

    return b_reg;
}

uint32_t tacc_target_cg_branch_if_true_saving_reg(struct tacc_cg_state *state,
                                                  int to_label) {
    uint32_t b_reg;

    b_reg = tacc_cg_ensure_top_is_single(state, REG_ANY);
    tacc_cg_pop(state);

    tacc_cg_output(state,
                   "\n\t testl %s, %s",
                   tacc_target_register_as_32(b_reg),
                   tacc_target_register_as_32(b_reg));
    tacc_cg_output(state,
                   "\n\t jnz .Ltacc_%s_%d",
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

    va_reg = tacc_cg_ensure_top_is_single(state, REG_ANY);
    tmp_reg = tacc_target_cg_alloc_reg(state, REG_ANY & ~va_reg);
    tacc_cg_pop(state);

    tacc_cg_output(state,
                   "\n\t leal %d(%%ebp), %s",
                   (int) (state->interface->target_extra->stack_used),
                   tacc_target_register_as_32(tmp_reg));
    tacc_cg_output(state,
                   "\n\t movl %s, (%s)",
                   tacc_target_register_as_32(tmp_reg),
                   tacc_target_register_as_32(va_reg));
}

void tacc_target_cg_va_copy(struct tacc_cg_state *state) {
    uint32_t va_list_reg_src;
    uint32_t va_list_reg_dst;

    va_list_reg_src = tacc_cg_ensure_top_is_single(state, REG_ANY);
    va_list_reg_dst =
        tacc_cg_ensure_over_is_single(state, REG_ANY & ~va_list_reg_src);
    tacc_cg_pop(state);
    tacc_cg_pop(state);

    tacc_cg_output(state,
                   "\n\t movl %s, (%s)",
                   tacc_target_register_as_32(va_list_reg_src),
                   tacc_target_register_as_32(va_list_reg_dst));
}

void tacc_target_cg_va_arg(struct tacc_cg_state *state,
                           struct tacc_type *arg_type) {
    uint32_t va_reg;
    uint32_t tmp_reg;

    tacc_assert(ASSERT_TODO,
                tacc_type_is_integral(arg_type) || arg_type->kind == TYK_PTR,
                "non-integral va_arg");
    tacc_assert(ASSERT_TODO,
                arg_type->kind != TYK_ULONGLONG &&
                    arg_type->kind != TYK_SLONGLONG,
                "large integer va_arg");

    va_reg = tacc_cg_ensure_top_is_single(state, REG_ANY);
    tmp_reg = tacc_target_cg_alloc_reg(state, REG_ANY & ~va_reg);
    tacc_cg_pop(state);

    tacc_cg_output(state,
                   "\n\t movl (%s), %s",
                   tacc_target_register_as_32(va_reg),
                   tacc_target_register_as_32(tmp_reg));
    tacc_cg_output(
        state, "\n\t addl $4, (%s)", tacc_target_register_as_32(va_reg));

    tacc_cg_output(state,
                   "\n\t movl (%s), %s",
                   tacc_target_register_as_32(tmp_reg),
                   tacc_target_register_as_32(tmp_reg));
    tacc_cg_push_reg(state, tmp_reg, arg_type);
}
