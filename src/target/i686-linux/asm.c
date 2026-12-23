#include "target/asm.h"
#include "soft_u64.h"
#include "taas.h"
#include "util.h"

struct tacc_asm_target *tacc_asm_target_new(void) {
    struct tacc_asm_target *target;

    target = tacc_malloc(sizeof(struct tacc_asm_target));
    target->at_comments = 0;
    target->hash_comments = 1;
    target->hash_comments_bol = 1;

    return target;
}

struct tacc_asm_symbol *
tacc_target_asm_parse_expr(struct tacc_file_iter *iter) {
    TACC_UNUSED(iter);
    /* TODO: @plt specifiers? */
    return NULL;
}

void tacc_target_asm_output_8byte(struct tacc_asm_state *state,
                                  struct tacc_asm_symbol *sym) {
    TACC_UNUSED(state);
    TACC_UNUSED(sym);
    tacc_assert(ASSERT_DIAG, 0, ".8byte is too large for this arch");
}

static void tacc_target_asm_out32_le(struct tacc_asm_state *state,
                                     struct tacc_asm_symbol *symbol) {
    if (symbol->name != NULL) {
        tacc_asm_emit_reloc(state, symbol, 1 /* R_386_32 */);
    }
    tacc_asm_out8(state, (uint8_t) (symbol->offset->low));
    tacc_asm_out8(state, (uint8_t) (symbol->offset->low >> 8));
    tacc_asm_out8(state, (uint8_t) (symbol->offset->low >> 16));
    tacc_asm_out8(state, (uint8_t) (symbol->offset->low >> 24));
}
void tacc_target_asm_output_4byte(struct tacc_asm_state *state,
                                  struct tacc_asm_symbol *sym) {
    tacc_target_asm_out32_le(state, sym);
}
static void tacc_target_asm_out16_le(struct tacc_asm_state *state,
                                     struct tacc_asm_symbol *symbol) {
    if (symbol->name != NULL) {
        tacc_asm_emit_reloc(state, symbol, 20 /* R_386_16 */);
    }
    tacc_asm_out8(state, (uint8_t) (symbol->offset->low));
    tacc_asm_out8(state, (uint8_t) (symbol->offset->low >> 8));
}

enum tacc_target_asm_stmt {
    INSTR_MOV_REG,
    INSTR_MOV_FROM,
    INSTR_MOVX,
    INSTR_ADD_REG,
    INSTR_ADD_FROM,
    INSTR_SUB_REG,
    INSTR_SUB_FROM,
    INSTR_XOR_REG,
    INSTR_XOR_FROM,
    INSTR_OR_REG,
    INSTR_OR_FROM,
    INSTR_AND_REG,
    INSTR_AND_FROM,
    INSTR_MUL_AX,
    INSTR_IMUL_AX,
    INSTR_IMUL_REG2,
    INSTR_IDIV,
    INSTR_DIV,
    INSTR_MOV_IMM,
    INSTR_ADD_IMM,
    INSTR_SUB_IMM,
    INSTR_XOR_IMM,
    INSTR_OR_IMM,
    INSTR_AND_IMM,
    INSTR_LEA,
    INSTR_PUSH_REG,
    INSTR_POP,
    INSTR_PUSH_IMM,
    INSTR_TEST_REG,
    INSTR_TEST_IMM,
    INSTR_CMP_REG,
    INSTR_CMP_FROM,
    INSTR_CMP_IMM,
    INSTR_CALL_INDIRECT,
    INSTR_JUMP_CC,
    INSTR_JUMP,
    INSTR_RET,
    INSTR_SEXT,
    INSTR_SHIFT,
    INSTR_SHIFT_IMM,
    INSTR_SET_CC,
    INSTR_NOT,
    INSTR_NEG,

    INSTRFLAG_66 = 0x1000000,
    INSTRFLAG_ALT = 0x2000000,
    INSTRFLAG_IMM8 = 0x4000000,
    INSTRFLAG_IMM16 = 0x8000000,
    INSTRFLAG_IMM32 = 0x10000000,
    INSTRFLAG_IMM_WIDTH = 0x1C000000,
    INSTRFLAG_ALL = 0x1F000000
};

static void tacc_target_asm_out_le(struct tacc_asm_state *state,
                                   uint32_t imm_flags,
                                   struct tacc_asm_symbol *symbol) {
    switch (imm_flags) {
    case INSTRFLAG_IMM8:
        /* Unofficial relocation */
        if (symbol->name != NULL) {
            tacc_asm_emit_reloc(state, symbol, 22 /* R_386_8 */);
        }
        tacc_asm_out8(state, (uint8_t) (symbol->offset->low));
        break;
    case INSTRFLAG_IMM16:
        tacc_target_asm_out16_le(state, symbol);
        break;
    case INSTRFLAG_IMM32:
        tacc_target_asm_out32_le(state, symbol);
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "bad width");
        break;
    }
}

static void tacc_target_asm_out_multiop(struct tacc_asm_state *state,
                                        uint32_t op) {
    uint8_t b1;
    uint8_t b2;
    uint8_t b3;
    uint8_t b4;

    b1 = (uint8_t) (op >> 24);
    b2 = (uint8_t) (op >> 16);
    b3 = (uint8_t) (op >> 8);
    b4 = (uint8_t) op;

    if (b1 != 0) {
        tacc_asm_out8(state, b1);
    }
    if (b2 != 0) {
        tacc_asm_out8(state, b2);
    }
    if (b3 != 0) {
        tacc_asm_out8(state, b3);
    }
    if (b4 != 0) {
        tacc_asm_out8(state, b4);
    }
}

static void tacc_target_asm_emit_pcrel32(struct tacc_asm_state *state,
                                         struct tacc_asm_symbol *symbol) {
    struct tacc_u64 addend;

    tacc_assert(ASSERT_DIAG,
                symbol->name != NULL,
                "pc-relative relocation without target");
    tacc_asm_emit_reloc(state, symbol, 2 /* R_386_PC32 */);
    tacc_u64_add_s32(&addend, symbol->offset, -4);

    tacc_asm_out8(state, addend.low & 0xFF);
    tacc_asm_out8(state, (addend.low >> 8) & 0xFF);
    tacc_asm_out8(state, (addend.low >> 16) & 0xFF);
    tacc_asm_out8(state, (addend.low >> 24) & 0xFF);
}

enum tacc_target_asm_width {
    ASM_WIDTH_B = 0x8,
    ASM_WIDTH_W = 0x10,
    ASM_WIDTH_L = 0x20,
    ASM_WIDTH_BWL = 0x38,
    ASM_WIDTH_WL = 0x30,
};

enum tacc_target_asm_operand_form {
    FORM_REG,

    SIB_ABS,
    SIB_ABS_INDEX,
    SIB_BASE,
    SIB_BASE_INDEX,
};

enum tacc_target_asm_reg {
    ASM_REG_EAX,
    ASM_REG_EBX,
    ASM_REG_ECX,
    ASM_REG_EDX,
    ASM_REG_ESP,
    ASM_REG_EBP,
    ASM_REG_ESI,
    ASM_REG_EDI,
};

static tacc_bool tacc_asm_stmt_is_reg(struct tacc_asm_statement *stmt) {
    return tacc_asm_stmt_get_i32(stmt, "form") == FORM_REG;
}

static enum tacc_target_asm_reg
tacc_asm_stmt_get_reg(struct tacc_asm_statement *stmt) {
    tacc_assert(
        ASSERT_ICE, tacc_asm_stmt_is_reg(stmt), "not a register operand");
    return tacc_asm_stmt_get_i32(stmt, "reg");
}

static tacc_bool tacc_asm_stmt_is_sib(struct tacc_asm_statement *stmt) {
    return tacc_asm_stmt_get_i32(stmt, "form") >= SIB_ABS &&
           tacc_asm_stmt_get_i32(stmt, "form") <= SIB_BASE_INDEX;
}

static void tacc_target_asm_emit_mem_op(struct tacc_asm_statement *rm_op,
                                        uint32_t reg_field,
                                        uint32_t base_op,
                                        struct tacc_asm_state *state) {
    uint32_t reg;
    struct tacc_asm_symbol *displacement;
    uint32_t mod;
    uint32_t rm;
    struct tacc_asm_symbol *sib_scale;
    uint32_t sib_scale_enc;
    uint32_t sib_index;
    uint32_t sib_base;
    enum tacc_target_asm_operand_form sib_form;
    tacc_bool encode_sib;
    tacc_bool is_zero_disp;

    encode_sib = 1;

    reg = reg_field;
    sib_form = tacc_asm_stmt_get_i32(rm_op, "form");
    displacement = tacc_asm_stmt_get_symbol(rm_op, "disp");
    if (displacement->name == NULL && tacc_u64_is_zero(displacement->offset)) {
        is_zero_disp = 1;
    } else {
        is_zero_disp = 0;
    }

    switch (sib_form) {
    case SIB_ABS:
        mod = 0;
        encode_sib = 0;
        rm = ASM_REG_EBP;
        break;

    case SIB_ABS_INDEX:
        mod = 0;
        rm = ASM_REG_ESP;
        sib_base = ASM_REG_EBP;
        sib_index = (uint8_t) tacc_asm_stmt_get_reg(
            tacc_asm_stmt_get_sub(rm_op, "index"));
        tacc_assert(
            ASSERT_DIAG, sib_index != ASM_REG_ESP, "cannot use esp as index");
        sib_scale = tacc_asm_stmt_get_symbol(rm_op, "scale");
        break;

    case SIB_BASE:
        rm = (uint8_t) tacc_asm_stmt_get_reg(
            tacc_asm_stmt_get_sub(rm_op, "base"));
        if (rm == ASM_REG_EBP || !is_zero_disp) {
            mod = 2;
        } else if (is_zero_disp) {
            mod = 0;
            displacement = NULL;
        } else {
            mod = 2;
        }
        if (rm == ASM_REG_ESP) {
            sib_base = rm;
            sib_index = ASM_REG_ESP;
            sib_scale = NULL;
            /* transform to SIB form rather than rm form */
            rm = ASM_REG_ESP;
        } else {
            encode_sib = 0;
        }
        break;

    case SIB_BASE_INDEX:
        sib_base = (uint8_t) tacc_asm_stmt_get_reg(
            tacc_asm_stmt_get_sub(rm_op, "base"));

        if (sib_base == ASM_REG_EBP || !is_zero_disp) {
            mod = 2;
        } else if (is_zero_disp) {
            mod = 0;
            displacement = NULL;
        }

        rm = ASM_REG_ESP;
        sib_index = (uint8_t) tacc_asm_stmt_get_reg(
            tacc_asm_stmt_get_sub(rm_op, "index"));
        tacc_assert(
            ASSERT_DIAG, sib_index != ASM_REG_ESP, "cannot use rsp as index");
        if (tacc_asm_stmt_is_symbol(rm_op, "scale")) {
            sib_scale = tacc_asm_stmt_get_symbol(rm_op, "scale");
        } else {
            sib_scale = NULL;
        }
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "form_reg as sib operand");
        break;
    }

    tacc_target_asm_out_multiop(state, base_op);
    tacc_asm_out8(state, (uint8_t) ((mod << 6) | (rm & 7) | ((reg & 7) << 3)));
    if (encode_sib) {
        if (sib_scale != NULL) {
            tacc_assert(ASSERT_DIAG,
                        sib_scale->name == NULL,
                        "cannot use relocation in scale factor");
            switch (sib_scale->offset->low) {
            case 1:
                sib_scale_enc = 0;
                break;
            case 2:
                sib_scale_enc = 1;
                break;
            case 4:
                sib_scale_enc = 2;
                break;
            case 8:
                sib_scale_enc = 3;
                break;
            default:
                tacc_assert(
                    ASSERT_DIAG, 0, "invalid scaling factor %d", sib_scale);
                break;
            }
        } else {
            sib_scale_enc = 0;
        }
        tacc_asm_out8(state,
                      (uint8_t) ((sib_scale_enc << 6) | ((sib_index & 7) << 3) |
                                 (sib_base & 7)));
    }
    if (displacement != NULL) {
        tacc_target_asm_out32_le(state, displacement);
    }
}

static void tacc_target_asm_emit_rr(uint32_t reg_op,
                                    uint32_t rm_op,
                                    uint32_t op,
                                    struct tacc_asm_state *state) {
    uint32_t from;
    uint32_t to;
    uint8_t modrm;

    from = reg_op;
    to = rm_op;

    tacc_target_asm_out_multiop(state, op);
    modrm = (uint8_t) (0xc0 | (to & 7) | ((from & 7) << 3));
    tacc_asm_out8(state, modrm);
}

static void tacc_target_asm_emit_sib_r(struct tacc_asm_statement *rm_op,
                                       uint8_t reg_field,
                                       uint32_t base_op,
                                       struct tacc_asm_state *state) {
    uint32_t reg;

    reg = reg_field;
    tacc_target_asm_emit_mem_op(rm_op, reg, base_op, state);
}

static void tacc_target_asm_emit_modrm_rm(uint32_t base_op,
                                          uint8_t reg,
                                          struct tacc_asm_statement *rm_op,
                                          struct tacc_asm_state *state) {
    if (tacc_asm_stmt_is_reg(rm_op)) {
        tacc_target_asm_emit_rr(
            reg, tacc_asm_stmt_get_reg(rm_op), base_op, state);
    } else if (tacc_asm_stmt_is_sib(rm_op)) {
        tacc_target_asm_emit_sib_r(rm_op, reg, base_op, state);
    } else {
        tacc_assert(ASSERT_ICE, 0, "I don't know this kind of modrm");
    }
}

static void tacc_target_asm_emit_setcc(struct tacc_asm_statement *stmt,
                                       struct tacc_asm_state *state) {
    uint32_t cc;
    struct tacc_asm_statement *to_op;

    cc = tacc_asm_stmt_get_i32(stmt, "cc");
    to_op = tacc_asm_stmt_get_sub(stmt, "rm");

    if (tacc_asm_stmt_is_reg(to_op)) {
        tacc_target_asm_emit_rr(
            0, tacc_asm_stmt_get_reg(to_op), 0x0F90 | cc, state);
    } else if (tacc_asm_stmt_is_sib(to_op)) {
        tacc_target_asm_emit_sib_r(to_op, 0, 0x0F90 | cc, state);
    } else {
        tacc_assert(ASSERT_ICE, 0, "I don't know this kind of modrm");
    }
}

static void tacc_target_asm_emit_imm_r_sib(struct tacc_asm_statement *stmt,
                                           struct tacc_asm_state *state,
                                           uint8_t op,
                                           uint32_t width_flags,
                                           uint32_t reg_op) {
    struct tacc_asm_symbol *from_op;
    struct tacc_asm_statement *to_op;

    from_op = tacc_asm_stmt_get_symbol(stmt, "imm");
    to_op = tacc_asm_stmt_get_sub(stmt, "rm");

    if (tacc_asm_stmt_is_sib(to_op)) {
        tacc_target_asm_emit_sib_r(to_op, (uint8_t) reg_op, op, state);
    } else {
        tacc_target_asm_emit_rr(
            reg_op, tacc_asm_stmt_get_reg(to_op), op, state);
    }
    tacc_target_asm_out_le(state, width_flags, from_op);
}

static void tacc_target_asm_emit_mov_imm(struct tacc_asm_statement *stmt,
                                         struct tacc_asm_state *state,
                                         uint32_t width_flags,
                                         uint8_t op_mask) {
    struct tacc_asm_symbol *from_op;
    struct tacc_asm_statement *to_op;
    uint8_t op;
    enum tacc_target_asm_reg to_reg;

    from_op = tacc_asm_stmt_get_symbol(stmt, "imm");
    to_op = tacc_asm_stmt_get_sub(stmt, "rm");

    if (tacc_asm_stmt_is_reg(to_op)) {
        to_reg = tacc_asm_stmt_get_reg(to_op);

        op = 0xB0 | (uint8_t) (op_mask << 3);

        tacc_asm_out8(state, (uint8_t) (op + to_reg));
        tacc_target_asm_out_le(state, width_flags, from_op);
        return;
    }
    tacc_target_asm_emit_imm_r_sib(stmt, state, 0xC6 | op_mask, width_flags, 0);
}

static void tacc_target_asm_emit_pushpop_reg(struct tacc_asm_statement *stmt,
                                             struct tacc_asm_state *state,
                                             tacc_bool is_pop) {
    uint32_t pushed_reg;
    struct tacc_asm_statement *operand;

    operand = tacc_asm_stmt_get_sub(stmt, "rm");
    if (tacc_asm_stmt_is_sib(operand)) {
        if (is_pop) {
            tacc_target_asm_emit_sib_r(operand, 0, 0x8F, state);
        } else {
            tacc_target_asm_emit_sib_r(operand, 6, 0xFF, state);
        }
        return;
    }
    pushed_reg = tacc_asm_stmt_get_reg(operand);
    if (is_pop) {
        tacc_asm_out8(state, 0x58 | (pushed_reg & 7));
    } else {
        tacc_asm_out8(state, 0x50 | (pushed_reg & 7));
    }
}

static void tacc_target_asm_emit_movx(struct tacc_asm_statement *stmt,
                                      struct tacc_asm_state *state) {
    uint32_t width_from;
    uint32_t op;
    tacc_bool is_sign_extend;
    struct tacc_asm_statement *op_from;
    struct tacc_asm_statement *op_to;

    op_from = tacc_asm_stmt_get_sub(stmt, "rm");
    op_to = tacc_asm_stmt_get_sub(stmt, "reg");
    width_from = tacc_asm_stmt_get_i32(stmt, "wfrom");
    is_sign_extend = tacc_asm_stmt_get_i32(stmt, "sext") != 0;

    op = 0x0FB6;
    if (is_sign_extend) {
        op = op | 8;
    }
    if (width_from > 8) {
        op = op | 1;
    }
    if (tacc_asm_stmt_is_sib(op_from)) {
        tacc_target_asm_emit_sib_r(
            op_from, (uint8_t) tacc_asm_stmt_get_reg(op_to), op, state);
        return;
    }
    tacc_target_asm_emit_rr(tacc_asm_stmt_get_reg(op_from),
                            (uint8_t) tacc_asm_stmt_get_reg(op_to),
                            op,
                            state);
}

static void tacc_target_asm_emit_call_indirect(struct tacc_asm_statement *stmt,
                                               struct tacc_asm_state *state) {
    struct tacc_asm_statement *operand;

    operand = tacc_asm_stmt_get_sub(stmt, "callee");
    if (tacc_asm_stmt_is_sib(operand)) {
        tacc_target_asm_emit_sib_r(operand, 2, 0xFF, state);
        return;
    }
    tacc_target_asm_emit_rr(2, tacc_asm_stmt_get_reg(operand), 0xFF, state);
}

static void tacc_target_asm_emit_push_imm(struct tacc_asm_statement *stmt,
                                          struct tacc_asm_state *state,
                                          uint32_t width_flags) {
    struct tacc_asm_symbol *immediate;

    immediate = tacc_asm_stmt_get_symbol(stmt, "imm");
    tacc_asm_out8(state, 0x68);
    tacc_target_asm_out_le(state, width_flags, immediate);
}

void tacc_target_asm_process_statement(struct tacc_asm_statement *stmt,
                                       struct tacc_asm_state *state) {
    uint32_t kind;
    uint32_t flags;
    uint32_t imm_flags;
    uint8_t op_mask;

    kind = tacc_asm_stmt_get_i32(stmt, "kind");
    flags = kind & INSTRFLAG_ALL;

    if ((flags & INSTRFLAG_66) != 0) {
        tacc_asm_out8(state, 0x66);
    }
    if ((flags & INSTRFLAG_ALT) != 0) {
        op_mask = 0;
    } else {
        op_mask = 1;
    }
    imm_flags = flags & INSTRFLAG_IMM_WIDTH;

    switch ((enum tacc_target_asm_stmt)(kind & ~flags)) {
    case INSTR_ADD_FROM:
    case INSTR_MOV_FROM:
    case INSTR_SUB_FROM:
    case INSTR_CMP_FROM:
    case INSTR_XOR_FROM:
    case INSTR_OR_FROM:
    case INSTR_AND_FROM:
        op_mask = op_mask | 2;
        break;
    default:
        break;
    }

    switch ((enum tacc_target_asm_stmt)(kind & ~flags)) {
    case INSTR_MOV_REG:
    case INSTR_MOV_FROM:
        tacc_target_asm_emit_modrm_rm(
            0x88 | op_mask,
            (uint8_t) tacc_asm_stmt_get_reg(tacc_asm_stmt_get_sub(stmt, "reg")),
            tacc_asm_stmt_get_sub(stmt, "rm"),
            state);
        break;
    case INSTR_MOVX:
        tacc_target_asm_emit_movx(stmt, state);
        break;
    case INSTR_ADD_REG:
    case INSTR_ADD_FROM:
        tacc_target_asm_emit_modrm_rm(
            0 | op_mask,
            (uint8_t) tacc_asm_stmt_get_reg(tacc_asm_stmt_get_sub(stmt, "reg")),
            tacc_asm_stmt_get_sub(stmt, "rm"),
            state);
        break;
    case INSTR_SUB_REG:
    case INSTR_SUB_FROM:
        tacc_target_asm_emit_modrm_rm(
            0x28 | op_mask,
            (uint8_t) tacc_asm_stmt_get_reg(tacc_asm_stmt_get_sub(stmt, "reg")),
            tacc_asm_stmt_get_sub(stmt, "rm"),
            state);
        break;
    case INSTR_XOR_REG:
    case INSTR_XOR_FROM:
        tacc_target_asm_emit_modrm_rm(
            0x30 | op_mask,
            (uint8_t) tacc_asm_stmt_get_reg(tacc_asm_stmt_get_sub(stmt, "reg")),
            tacc_asm_stmt_get_sub(stmt, "rm"),
            state);
        break;
    case INSTR_OR_REG:
    case INSTR_OR_FROM:
        tacc_target_asm_emit_modrm_rm(
            0x08 | op_mask,
            (uint8_t) tacc_asm_stmt_get_reg(tacc_asm_stmt_get_sub(stmt, "reg")),
            tacc_asm_stmt_get_sub(stmt, "rm"),
            state);
        break;
    case INSTR_AND_REG:
    case INSTR_AND_FROM:
        tacc_target_asm_emit_modrm_rm(
            0x20 | op_mask,
            (uint8_t) tacc_asm_stmt_get_reg(tacc_asm_stmt_get_sub(stmt, "reg")),
            tacc_asm_stmt_get_sub(stmt, "rm"),
            state);
        break;
    case INSTR_TEST_REG:
        tacc_target_asm_emit_modrm_rm(
            0x84 | op_mask,
            (uint8_t) tacc_asm_stmt_get_reg(tacc_asm_stmt_get_sub(stmt, "reg")),
            tacc_asm_stmt_get_sub(stmt, "rm"),
            state);
        break;
    case INSTR_CMP_REG:
    case INSTR_CMP_FROM:
        tacc_target_asm_emit_modrm_rm(
            0x38 | op_mask,
            (uint8_t) tacc_asm_stmt_get_reg(tacc_asm_stmt_get_sub(stmt, "reg")),
            tacc_asm_stmt_get_sub(stmt, "rm"),
            state);
        break;
    case INSTR_LEA:
        tacc_target_asm_emit_sib_r(
            tacc_asm_stmt_get_sub(stmt, "rm"),
            (uint8_t) tacc_asm_stmt_get_reg(tacc_asm_stmt_get_sub(stmt, "reg")),
            0x8D,
            state);
        break;
    case INSTR_MOV_IMM:
        tacc_target_asm_emit_mov_imm(stmt, state, imm_flags, op_mask);
        break;
    case INSTR_ADD_IMM:
        tacc_target_asm_emit_imm_r_sib(
            stmt, state, 0x80 | op_mask, imm_flags, 0);
        break;
    case INSTR_SUB_IMM:
        tacc_target_asm_emit_imm_r_sib(
            stmt, state, 0x80 | op_mask, imm_flags, 5);
        break;
    case INSTR_XOR_IMM:
        tacc_target_asm_emit_imm_r_sib(
            stmt, state, 0x80 | op_mask, imm_flags, 6);
        break;
    case INSTR_OR_IMM:
        tacc_target_asm_emit_imm_r_sib(
            stmt, state, 0x80 | op_mask, imm_flags, 1);
        break;
    case INSTR_AND_IMM:
        tacc_target_asm_emit_imm_r_sib(
            stmt, state, 0x80 | op_mask, imm_flags, 4);
        break;
    case INSTR_CMP_IMM:
        tacc_target_asm_emit_imm_r_sib(
            stmt, state, 0x80 | op_mask, imm_flags, 7);
        break;
    case INSTR_PUSH_REG:
        tacc_target_asm_emit_pushpop_reg(stmt, state, 0);
        break;
    case INSTR_POP:
        tacc_target_asm_emit_pushpop_reg(stmt, state, 1);
        break;
    case INSTR_CALL_INDIRECT:
        tacc_target_asm_emit_call_indirect(stmt, state);
        break;
    case INSTR_PUSH_IMM:
        tacc_target_asm_emit_push_imm(stmt, state, imm_flags);
        break;
    case INSTR_TEST_IMM:
        tacc_target_asm_emit_imm_r_sib(
            stmt, state, 0xF6 | op_mask, imm_flags, 1);
        break;
    case INSTR_JUMP_CC:
        tacc_asm_out8(state, 0x0F);
        tacc_asm_out8(state, 0x80 | (tacc_asm_stmt_get_i32(stmt, "cc") & 0xFF));
        tacc_target_asm_emit_pcrel32(state,
                                     tacc_asm_stmt_get_symbol(stmt, "imm"));
        break;
    case INSTR_SET_CC:
        tacc_target_asm_emit_setcc(stmt, state);
        break;
    case INSTR_JUMP:
        tacc_asm_out8(state, 0xE9);
        tacc_target_asm_emit_pcrel32(state,
                                     tacc_asm_stmt_get_symbol(stmt, "imm"));
        break;
    case INSTR_RET:
        tacc_asm_out8(state, 0xC3);
        break;
    case INSTR_SEXT:
        tacc_asm_out8(state, 0x99);
        break;
    case INSTR_IMUL_AX:
        tacc_target_asm_emit_modrm_rm(
            0xF6 | op_mask, 5, tacc_asm_stmt_get_sub(stmt, "rm"), state);
        break;
    case INSTR_MUL_AX:
        tacc_target_asm_emit_modrm_rm(
            0xF6 | op_mask, 4, tacc_asm_stmt_get_sub(stmt, "rm"), state);
        break;
    case INSTR_IDIV:
        tacc_target_asm_emit_modrm_rm(
            0xF6 | op_mask, 7, tacc_asm_stmt_get_sub(stmt, "rm"), state);
        break;
    case INSTR_DIV:
        tacc_target_asm_emit_modrm_rm(
            0xF6 | op_mask, 6, tacc_asm_stmt_get_sub(stmt, "rm"), state);
        break;
    case INSTR_NEG:
        tacc_target_asm_emit_modrm_rm(
            0xF6 | op_mask, 3, tacc_asm_stmt_get_sub(stmt, "rm"), state);
        break;
    case INSTR_NOT:
        tacc_target_asm_emit_modrm_rm(
            0xF6 | op_mask, 2, tacc_asm_stmt_get_sub(stmt, "rm"), state);
        break;
    case INSTR_IMUL_REG2:
        if ((flags & INSTRFLAG_ALT) != 0) {
            tacc_target_asm_emit_modrm_rm(
                0x0FAF,
                (uint8_t) tacc_asm_stmt_get_reg(
                    tacc_asm_stmt_get_sub(stmt, "rm")),
                tacc_asm_stmt_get_sub(stmt, "reg"),
                state);
        } else {
            tacc_target_asm_emit_modrm_rm(
                0x0FAF,
                (uint8_t) tacc_asm_stmt_get_reg(
                    tacc_asm_stmt_get_sub(stmt, "reg")),
                tacc_asm_stmt_get_sub(stmt, "rm"),
                state);
        }
        break;
    case INSTR_SHIFT:
        tacc_target_asm_emit_modrm_rm(
            0xD2 | op_mask,
            (uint8_t) (tacc_asm_stmt_get_i32(stmt, "reg")),
            tacc_asm_stmt_get_sub(stmt, "rm"),
            state);
        break;
    case INSTR_SHIFT_IMM:
        tacc_target_asm_emit_modrm_rm(
            0xC0 | op_mask,
            (uint8_t) (tacc_asm_stmt_get_i32(stmt, "reg")),
            tacc_asm_stmt_get_sub(stmt, "rm"),
            state);
        tacc_target_asm_out_le(
            state, imm_flags, tacc_asm_stmt_get_symbol(stmt, "imm"));
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "I don't know this instruction...");
        break;
    }
}

tacc_bool tacc_target_asm_part_match(struct tacc_asm_statement *stmt,
                                     struct tacc_asm_match_action *action,
                                     struct tacc_file_iter *iter,
                                     struct tacc_asm_state *state) {
    TACC_UNUSED(stmt);
    TACC_UNUSED(action);
    TACC_UNUSED(iter);
    TACC_UNUSED(state);

    tacc_assert(ASSERT_TODO, 0, "asm part match");
}

void tacc_target_asm_statement_part_free(
    struct tacc_target_asm_statement_part *part) {
    TACC_UNUSED(part);

    tacc_assert(ASSERT_TODO, 0, "asm statement part free");
}

void tacc_target_asm_match_action_free(
    struct tacc_target_asm_match_action *action) {
    TACC_UNUSED(action);
}

static void tacc_target_asm_form_2(struct tacc_asm_matcher *matcher,
                                   const char *key_suffixed,
                                   const char *key_unsuffixed,
                                   const char *template,
                                   ...) {
    va_list va;
    va_start(va, template);

    tacc_asm_vform(matcher, key_suffixed, template, va);

    va_end(va);

    va_start(va, template);

    tacc_asm_vform(matcher, key_unsuffixed, template, va);

    va_end(va);
}

static void tacc_target_asm_form_bwlq_rr(struct tacc_asm_matcher *matcher,
                                         uint32_t insn,
                                         uint32_t width,
                                         const char *key,
                                         const char *key_b,
                                         const char *key_w,
                                         const char *key_l) {
    if ((width & ASM_WIDTH_B) != 0) {
        tacc_target_asm_form_2(matcher,
                               key_b,
                               key,
                               "%dkind %?reg, %?rm",
                               insn | INSTRFLAG_ALT,
                               "@reg8",
                               "@reg8");
    }
    if ((width & ASM_WIDTH_W) != 0) {
        tacc_target_asm_form_2(matcher,
                               key_w,
                               key,
                               "%dkind %?reg, %?rm",
                               insn | INSTRFLAG_66,
                               "@reg16",
                               "@reg16");
    }
    if ((width & ASM_WIDTH_L) != 0) {
        tacc_target_asm_form_2(matcher,
                               key_l,
                               key,
                               "%dkind %?reg, %?rm",
                               insn,
                               "@reg32",
                               "@reg32");
    }
}
static void tacc_target_asm_form_bwlq_r(struct tacc_asm_matcher *matcher,
                                        uint32_t insn,
                                        uint32_t width,
                                        const char *key,
                                        const char *key_b,
                                        const char *key_w,
                                        const char *key_l) {
    if ((width & ASM_WIDTH_B) != 0) {
        tacc_target_asm_form_2(
            matcher, key_b, key, "%dkind %?rm", insn | INSTRFLAG_ALT, "@reg8");
    }
    if ((width & ASM_WIDTH_W) != 0) {
        tacc_target_asm_form_2(
            matcher, key_w, key, "%dkind %?rm", insn | INSTRFLAG_66, "@reg16");
    }
    if ((width & ASM_WIDTH_L) != 0) {
        tacc_target_asm_form_2(
            matcher, key_l, key, "%dkind %?rm", insn, "@reg32");
    }
}
static void tacc_target_asm_form_bwlq_r_sib(struct tacc_asm_matcher *matcher,
                                            uint32_t insn,
                                            uint32_t width,
                                            const char *key,
                                            const char *key_b,
                                            const char *key_w,
                                            const char *key_l) {
    if ((width & ASM_WIDTH_B) != 0) {
        tacc_target_asm_form_2(matcher,
                               key_b,
                               key,
                               "%dkind %?reg, %?rm",
                               insn | INSTRFLAG_ALT,
                               "@reg8",
                               "@sib");
    }
    if ((width & ASM_WIDTH_W) != 0) {
        tacc_target_asm_form_2(matcher,
                               key_w,
                               key,
                               "%dkind %?reg, %?rm",
                               insn | INSTRFLAG_66,
                               "@reg16",
                               "@sib");
    }
    if ((width & ASM_WIDTH_L) != 0) {
        tacc_target_asm_form_2(
            matcher, key_l, key, "%dkind %?reg, %?rm", insn, "@reg32", "@sib");
    }
}
static void tacc_target_asm_form_bwlq_imm_r(struct tacc_asm_matcher *matcher,
                                            uint32_t insn,
                                            uint32_t width,
                                            const char *key,
                                            const char *key_b,
                                            const char *key_w,
                                            const char *key_l) {
    if ((width & ASM_WIDTH_B) != 0) {
        tacc_target_asm_form_2(matcher,
                               key_b,
                               key,
                               "%dkind $ %Eimm, %?rm",
                               insn | INSTRFLAG_IMM8 | INSTRFLAG_ALT,
                               "@reg8");
    }
    if ((width & ASM_WIDTH_W) != 0) {
        tacc_target_asm_form_2(matcher,
                               key_w,
                               key,
                               "%dkind $ %Eimm, %?rm",
                               insn | INSTRFLAG_IMM16 | INSTRFLAG_66,
                               "@reg16");
    }
    if ((width & ASM_WIDTH_L) != 0) {
        tacc_target_asm_form_2(matcher,
                               key_l,
                               key,
                               "%dkind $ %Eimm, %?rm",
                               insn | INSTRFLAG_IMM32,
                               "@reg32");
    }
}
static void tacc_target_asm_form_bwlq_imm_sib(struct tacc_asm_matcher *matcher,
                                              uint32_t insn,
                                              uint32_t width,
                                              const char *key,
                                              const char *key_b,
                                              const char *key_w,
                                              const char *key_l) {
    TACC_UNUSED(key);
    /*
     * don't make use of non-suffixed form the instr; GNU assembly doesn't allow
     * that because it's ambiguous
     */

    if ((width & ASM_WIDTH_B) != 0) {
        tacc_asm_form(matcher,
                      key_b,
                      "%dkind $ %Eimm, %?rm",
                      insn | INSTRFLAG_IMM8 | INSTRFLAG_ALT,
                      "@sib");
    }
    if ((width & ASM_WIDTH_W) != 0) {
        tacc_asm_form(matcher,
                      key_w,
                      "%dkind $ %Eimm, %?rm",
                      insn | INSTRFLAG_66 | INSTRFLAG_IMM16,
                      "@sib");
    }
    if ((width & ASM_WIDTH_L) != 0) {
        tacc_asm_form(matcher,
                      key_l,
                      "%dkind $ %Eimm, %?rm",
                      insn | INSTRFLAG_IMM32,
                      "@sib");
    }
}
static void tacc_target_asm_form_bwlq_sib_r(struct tacc_asm_matcher *matcher,
                                            uint32_t insn,
                                            uint32_t width,
                                            const char *key,
                                            const char *key_b,
                                            const char *key_w,
                                            const char *key_l) {
    if ((width & ASM_WIDTH_B) != 0) {
        tacc_target_asm_form_2(matcher,
                               key_b,
                               key,
                               "%dkind %?rm, %?reg",
                               insn | INSTRFLAG_ALT,
                               "@sib",
                               "@reg8");
    }
    if ((width & ASM_WIDTH_W) != 0) {
        tacc_target_asm_form_2(matcher,
                               key_w,
                               key,
                               "%dkind %?rm, %?reg",
                               insn | INSTRFLAG_66,
                               "@sib",
                               "@reg16");
    }
    if ((width & ASM_WIDTH_L) != 0) {
        tacc_target_asm_form_2(
            matcher, key_l, key, "%dkind %?rm, %?reg", insn, "@sib", "@reg32");
    }
}

static void tacc_target_asm_form_bwlq_sib(struct tacc_asm_matcher *matcher,
                                          uint32_t insn,
                                          uint32_t width,
                                          const char *key,
                                          const char *key_b,
                                          const char *key_w,
                                          const char *key_l) {
    TACC_UNUSED(key);
    if ((width & ASM_WIDTH_B) != 0) {
        tacc_asm_form(
            matcher, key_b, "%dkind %?rm", insn | INSTRFLAG_ALT, "@sib");
    }
    if ((width & ASM_WIDTH_W) != 0) {
        tacc_asm_form(
            matcher, key_w, "%dkind %?rm", insn | INSTRFLAG_66, "@sib");
    }
    if ((width & ASM_WIDTH_L) != 0) {
        tacc_asm_form(matcher, key_l, "%dkind %?rm", insn, "@sib");
    }
}

static void tacc_target_asm_produce_shifts(struct tacc_asm_matcher *matcher,
                                           uint32_t reg_op,
                                           const char *key,
                                           const char *key_b,
                                           const char *key_w,
                                           const char *key_l) {
    tacc_asm_form(matcher,
                  key_b,
                  "%dkind %dreg %% cl, %?rm",
                  INSTR_SHIFT | INSTRFLAG_ALT,
                  reg_op,
                  "@sib");
    tacc_target_asm_form_2(matcher,
                           key_b,
                           key,
                           "%dkind %dreg %% cl, %?rm",
                           INSTR_SHIFT | INSTRFLAG_ALT,
                           reg_op,
                           "@reg8");
    tacc_asm_form(matcher,
                  key_w,
                  "%dkind %dreg %% cl, %?rm",
                  INSTR_SHIFT | INSTRFLAG_66,
                  reg_op,
                  "@sib");
    tacc_target_asm_form_2(matcher,
                           key_w,
                           key,
                           "%dkind %dreg %% cl, %?rm",
                           INSTR_SHIFT | INSTRFLAG_66,
                           reg_op,
                           "@reg16");
    tacc_asm_form(matcher,
                  key_l,
                  "%dkind %dreg %% cl, %?rm",
                  INSTR_SHIFT,
                  reg_op,
                  "@sib");
    tacc_target_asm_form_2(matcher,
                           key_l,
                           key,
                           "%dkind %dreg %% cl, %?rm",
                           INSTR_SHIFT,
                           reg_op,
                           "@reg32");

    tacc_asm_form(matcher,
                  key_b,
                  "%dkind %dreg $ %Eimm, %?rm",
                  INSTR_SHIFT_IMM | INSTRFLAG_ALT | INSTRFLAG_IMM8,
                  reg_op,
                  "@sib");
    tacc_target_asm_form_2(matcher,
                           key_b,
                           key,
                           "%dkind %dreg $ %Eimm, %?rm",
                           INSTR_SHIFT_IMM | INSTRFLAG_ALT | INSTRFLAG_IMM8,
                           reg_op,
                           "@reg8");
    tacc_asm_form(matcher,
                  key_w,
                  "%dkind %dreg $ %Eimm, %?rm",
                  INSTR_SHIFT_IMM | INSTRFLAG_66 | INSTRFLAG_IMM8,
                  reg_op,
                  "@sib");
    tacc_target_asm_form_2(matcher,
                           key_w,
                           key,
                           "%dkind %dreg $ %Eimm, %?rm",
                           INSTR_SHIFT_IMM | INSTRFLAG_66 | INSTRFLAG_IMM8,
                           reg_op,
                           "@reg16");
    tacc_asm_form(matcher,
                  key_l,
                  "%dkind %dreg $ %Eimm, %?rm",
                  INSTR_SHIFT_IMM | INSTRFLAG_IMM8,
                  reg_op,
                  "@sib");
    tacc_target_asm_form_2(matcher,
                           key_l,
                           key,
                           "%dkind %dreg $ %Eimm, %?rm",
                           INSTR_SHIFT_IMM | INSTRFLAG_IMM8,
                           reg_op,
                           "@reg32");
}

#define GEN_BWLS(base_name)                                \
    base_name, base_name "b", base_name "w", base_name "l"

static void tacc_target_asm_init_regs(struct tacc_asm_matcher *matcher,
                                      char *name_8,
                                      char *name_16,
                                      char *name_32,
                                      int i) {
    tacc_asm_form(matcher, "@reg8", "%% %s %dform %dreg", name_8, FORM_REG, i);
    tacc_asm_form(
        matcher, "@reg16", "%% %s %dform %dreg", name_16, FORM_REG, i);
    tacc_asm_form(
        matcher, "@reg32", "%% %s %dform %dreg", name_32, FORM_REG, i);
}

static char *
tacc_target_asm_width_to_form_name(enum tacc_target_asm_width width) {
    switch (width) {
    case ASM_WIDTH_B:
        return "@reg8";
    case ASM_WIDTH_W:
        return "@reg16";
    case ASM_WIDTH_L:
        return "@reg32";
    default:
        return "";
    }
}

static void tacc_target_asm_produce_exts(struct tacc_asm_matcher *matcher,
                                         char *suffixed,
                                         char *unsuffixed,
                                         uint32_t in_width,
                                         uint32_t out_width,
                                         tacc_bool is_sign_extend) {
    char *in_width_str;
    char *out_width_str;
    uint32_t instr;

    in_width_str = tacc_target_asm_width_to_form_name(in_width);
    out_width_str = tacc_target_asm_width_to_form_name(out_width);

    instr = INSTR_MOVX;
    if (out_width == 16) {
        instr = instr | INSTRFLAG_66;
    }

    tacc_target_asm_form_2(matcher,
                           suffixed,
                           unsuffixed,
                           "%dkind %?rm, %?reg %dwfrom %dwto %dsext",
                           instr,
                           in_width_str,
                           out_width_str,
                           in_width,
                           out_width,
                           is_sign_extend);
    tacc_target_asm_form_2(matcher,
                           suffixed,
                           unsuffixed,
                           "%dkind %?rm, %?reg %dwfrom %dwto %dsext",
                           instr,
                           "@sib",
                           out_width_str,
                           in_width,
                           out_width,
                           is_sign_extend);
}

void tacc_target_asm_init_matchers(struct tacc_asm_matcher *matcher) {
    tacc_target_asm_init_regs(matcher, "al", "ax", "eax", 0);
    tacc_target_asm_init_regs(matcher, "cl", "cx", "ecx", 1);
    tacc_target_asm_init_regs(matcher, "dl", "dx", "edx", 2);
    tacc_target_asm_init_regs(matcher, "bl", "bx", "ebx", 3);
    tacc_target_asm_init_regs(matcher, "ah", "sp", "esp", 4);
    tacc_target_asm_init_regs(matcher, "ch", "bp", "ebp", 5);
    tacc_target_asm_init_regs(matcher, "dh", "si", "esi", 6);
    tacc_target_asm_init_regs(matcher, "bh", "di", "edi", 7);

    tacc_asm_form(
        matcher, "@sib", "%dform %edisp(%?base)", SIB_BASE, 0, "@reg32");
    tacc_asm_form(matcher,
                  "@sib",
                  "%dform %edisp(%?base,%?index) %dscale",
                  SIB_BASE_INDEX,
                  0,
                  "@reg32",
                  "@reg32",
                  1);
    tacc_asm_form(matcher,
                  "@sib",
                  "%dform %edisp(%?base,%?index,%escale)",
                  SIB_BASE_INDEX,
                  0,
                  "@reg32",
                  "@reg32",
                  1);
    tacc_asm_form(matcher,
                  "@sib",
                  "%dform %edisp(,%?index,%escale)",
                  SIB_ABS_INDEX,
                  0,
                  "@reg32",
                  1);
    tacc_asm_form(matcher, "@sib", "%dform %Edisp", SIB_ABS);

    tacc_target_asm_form_bwlq_rr(
        matcher, INSTR_MOV_REG, ASM_WIDTH_BWL, GEN_BWLS("mov"));
    tacc_target_asm_form_bwlq_r_sib(
        matcher, INSTR_MOV_REG, ASM_WIDTH_BWL, GEN_BWLS("mov"));
    tacc_target_asm_form_bwlq_sib_r(
        matcher, INSTR_MOV_FROM, ASM_WIDTH_BWL, GEN_BWLS("mov"));
    tacc_target_asm_form_bwlq_rr(
        matcher, INSTR_ADD_REG, ASM_WIDTH_BWL, GEN_BWLS("add"));
    tacc_target_asm_form_bwlq_r_sib(
        matcher, INSTR_ADD_REG, ASM_WIDTH_BWL, GEN_BWLS("add"));
    tacc_target_asm_form_bwlq_sib_r(
        matcher, INSTR_ADD_FROM, ASM_WIDTH_BWL, GEN_BWLS("add"));
    tacc_target_asm_form_bwlq_rr(
        matcher, INSTR_SUB_REG, ASM_WIDTH_BWL, GEN_BWLS("sub"));
    tacc_target_asm_form_bwlq_r_sib(
        matcher, INSTR_SUB_REG, ASM_WIDTH_BWL, GEN_BWLS("sub"));
    tacc_target_asm_form_bwlq_sib_r(
        matcher, INSTR_SUB_FROM, ASM_WIDTH_BWL, GEN_BWLS("sub"));
    tacc_target_asm_form_bwlq_rr(
        matcher, INSTR_XOR_REG, ASM_WIDTH_BWL, GEN_BWLS("xor"));
    tacc_target_asm_form_bwlq_r_sib(
        matcher, INSTR_XOR_REG, ASM_WIDTH_BWL, GEN_BWLS("xor"));
    tacc_target_asm_form_bwlq_sib_r(
        matcher, INSTR_XOR_FROM, ASM_WIDTH_BWL, GEN_BWLS("xor"));
    tacc_target_asm_form_bwlq_rr(
        matcher, INSTR_OR_REG, ASM_WIDTH_BWL, GEN_BWLS("or"));
    tacc_target_asm_form_bwlq_r_sib(
        matcher, INSTR_OR_REG, ASM_WIDTH_BWL, GEN_BWLS("or"));
    tacc_target_asm_form_bwlq_sib_r(
        matcher, INSTR_OR_FROM, ASM_WIDTH_BWL, GEN_BWLS("or"));
    tacc_target_asm_form_bwlq_rr(
        matcher, INSTR_AND_REG, ASM_WIDTH_BWL, GEN_BWLS("and"));
    tacc_target_asm_form_bwlq_r_sib(
        matcher, INSTR_AND_REG, ASM_WIDTH_BWL, GEN_BWLS("and"));
    tacc_target_asm_form_bwlq_sib_r(
        matcher, INSTR_AND_FROM, ASM_WIDTH_BWL, GEN_BWLS("and"));
    tacc_target_asm_form_bwlq_imm_r(
        matcher, INSTR_MOV_IMM, ASM_WIDTH_BWL, GEN_BWLS("mov"));
    tacc_target_asm_form_bwlq_imm_sib(
        matcher, INSTR_MOV_IMM, ASM_WIDTH_BWL, GEN_BWLS("mov"));
    tacc_target_asm_form_bwlq_imm_r(
        matcher, INSTR_ADD_IMM, ASM_WIDTH_BWL, GEN_BWLS("add"));
    tacc_target_asm_form_bwlq_imm_sib(
        matcher, INSTR_ADD_IMM, ASM_WIDTH_BWL, GEN_BWLS("add"));
    tacc_target_asm_form_bwlq_imm_r(
        matcher, INSTR_SUB_IMM, ASM_WIDTH_BWL, GEN_BWLS("sub"));
    tacc_target_asm_form_bwlq_imm_sib(
        matcher, INSTR_SUB_IMM, ASM_WIDTH_BWL, GEN_BWLS("sub"));
    tacc_target_asm_form_bwlq_imm_r(
        matcher, INSTR_XOR_IMM, ASM_WIDTH_BWL, GEN_BWLS("xor"));
    tacc_target_asm_form_bwlq_imm_sib(
        matcher, INSTR_XOR_IMM, ASM_WIDTH_BWL, GEN_BWLS("xor"));
    tacc_target_asm_form_bwlq_imm_r(
        matcher, INSTR_OR_IMM, ASM_WIDTH_BWL, GEN_BWLS("or"));
    tacc_target_asm_form_bwlq_imm_sib(
        matcher, INSTR_OR_IMM, ASM_WIDTH_BWL, GEN_BWLS("or"));
    tacc_target_asm_form_bwlq_imm_r(
        matcher, INSTR_AND_IMM, ASM_WIDTH_BWL, GEN_BWLS("and"));
    tacc_target_asm_form_bwlq_imm_sib(
        matcher, INSTR_AND_IMM, ASM_WIDTH_BWL, GEN_BWLS("and"));

    tacc_target_asm_form_bwlq_rr(
        matcher, INSTR_TEST_REG, ASM_WIDTH_BWL, GEN_BWLS("test"));
    tacc_target_asm_form_bwlq_r_sib(
        matcher, INSTR_TEST_REG, ASM_WIDTH_BWL, GEN_BWLS("test"));
    tacc_target_asm_form_bwlq_sib_r(
        matcher, INSTR_TEST_REG, ASM_WIDTH_BWL, GEN_BWLS("test"));
    tacc_target_asm_form_bwlq_imm_r(
        matcher, INSTR_TEST_IMM, ASM_WIDTH_BWL, GEN_BWLS("test"));
    tacc_target_asm_form_bwlq_imm_sib(
        matcher, INSTR_TEST_IMM, ASM_WIDTH_BWL, GEN_BWLS("test"));
    tacc_target_asm_form_bwlq_rr(
        matcher, INSTR_CMP_REG, ASM_WIDTH_BWL, GEN_BWLS("cmp"));
    tacc_target_asm_form_bwlq_r_sib(
        matcher, INSTR_CMP_REG, ASM_WIDTH_BWL, GEN_BWLS("cmp"));
    tacc_target_asm_form_bwlq_sib_r(
        matcher, INSTR_CMP_FROM, ASM_WIDTH_BWL, GEN_BWLS("cmp"));
    tacc_target_asm_form_bwlq_imm_r(
        matcher, INSTR_CMP_IMM, ASM_WIDTH_BWL, GEN_BWLS("cmp"));
    tacc_target_asm_form_bwlq_imm_sib(
        matcher, INSTR_CMP_IMM, ASM_WIDTH_BWL, GEN_BWLS("cmp"));

    tacc_target_asm_form_bwlq_sib_r(
        matcher, INSTR_LEA, ASM_WIDTH_WL, GEN_BWLS("lea"));

    tacc_target_asm_form_bwlq_r(
        matcher, INSTR_PUSH_REG, ASM_WIDTH_WL, GEN_BWLS("push"));
    tacc_target_asm_form_bwlq_sib(
        matcher, INSTR_PUSH_REG, ASM_WIDTH_WL, GEN_BWLS("push"));
    tacc_target_asm_form_bwlq_r(
        matcher, INSTR_POP, ASM_WIDTH_WL, GEN_BWLS("pop"));
    tacc_target_asm_form_bwlq_sib(
        matcher, INSTR_POP, ASM_WIDTH_WL, GEN_BWLS("pop"));

    tacc_asm_form(
        matcher, "pushl", "%dkind $ %Eimm", INSTR_PUSH_IMM | INSTRFLAG_IMM32);
    tacc_asm_form(matcher,
                  "pushw",
                  "%dkind $ %Eimm",
                  INSTR_PUSH_IMM | INSTRFLAG_66 | INSTRFLAG_IMM16);

    tacc_target_asm_form_2(matcher,
                           "calll",
                           "call",
                           "%dkind * %?callee",
                           INSTR_CALL_INDIRECT,
                           "@sib");
    tacc_target_asm_form_2(matcher,
                           "calll",
                           "call",
                           "%dkind * %?callee",
                           INSTR_CALL_INDIRECT,
                           "@reg32");

    tacc_asm_form(
        matcher, "setb", "%dkind %dcc %?rm", INSTR_SET_CC, 2, "@reg8");
    tacc_asm_form(matcher, "setb", "%dkind %dcc %?rm", INSTR_SET_CC, 2, "@sib");
    tacc_asm_form(
        matcher, "setae", "%dkind %dcc %?rm", INSTR_SET_CC, 3, "@reg8");
    tacc_asm_form(
        matcher, "setae", "%dkind %dcc %?rm", INSTR_SET_CC, 3, "@sib");
    tacc_asm_form(
        matcher, "sete", "%dkind %dcc %?rm", INSTR_SET_CC, 4, "@reg8");
    tacc_asm_form(matcher, "sete", "%dkind %dcc %?rm", INSTR_SET_CC, 4, "@sib");
    tacc_asm_form(
        matcher, "sete", "%dkind %dcc %?rm", INSTR_SET_CC, 4, "@reg8");
    tacc_asm_form(matcher, "sete", "%dkind %dcc %?rm", INSTR_SET_CC, 4, "@sib");
    tacc_asm_form(
        matcher, "setne", "%dkind %dcc %?rm", INSTR_SET_CC, 5, "@reg8");
    tacc_asm_form(
        matcher, "setne", "%dkind %dcc %?rm", INSTR_SET_CC, 5, "@sib");
    tacc_asm_form(
        matcher, "setbe", "%dkind %dcc %?rm", INSTR_SET_CC, 6, "@reg8");
    tacc_asm_form(
        matcher, "setbe", "%dkind %dcc %?rm", INSTR_SET_CC, 6, "@sib");
    tacc_asm_form(
        matcher, "seta", "%dkind %dcc %?rm", INSTR_SET_CC, 7, "@reg8");
    tacc_asm_form(matcher, "seta", "%dkind %dcc %?rm", INSTR_SET_CC, 7, "@sib");
    tacc_asm_form(
        matcher, "setl", "%dkind %dcc %?rm", INSTR_SET_CC, 12, "@reg8");
    tacc_asm_form(
        matcher, "setl", "%dkind %dcc %?rm", INSTR_SET_CC, 12, "@sib");
    tacc_asm_form(
        matcher, "setge", "%dkind %dcc %?rm", INSTR_SET_CC, 13, "@reg8");
    tacc_asm_form(
        matcher, "setge", "%dkind %dcc %?rm", INSTR_SET_CC, 13, "@sib");
    tacc_asm_form(
        matcher, "setle", "%dkind %dcc %?rm", INSTR_SET_CC, 14, "@reg8");
    tacc_asm_form(
        matcher, "setle", "%dkind %dcc %?rm", INSTR_SET_CC, 14, "@sib");
    tacc_asm_form(
        matcher, "setg", "%dkind %dcc %?rm", INSTR_SET_CC, 15, "@reg8");
    tacc_asm_form(
        matcher, "setg", "%dkind %dcc %?rm", INSTR_SET_CC, 15, "@sib");

    tacc_asm_form(matcher, "jae", "%dkind %dcc %Eimm", INSTR_JUMP_CC, 3);
    tacc_asm_form(matcher, "je", "%dkind %dcc %Eimm", INSTR_JUMP_CC, 4);
    tacc_asm_form(matcher, "jz", "%dkind %dcc %Eimm", INSTR_JUMP_CC, 4);
    tacc_asm_form(matcher, "jne", "%dkind %dcc %Eimm", INSTR_JUMP_CC, 5);
    tacc_asm_form(matcher, "jnz", "%dkind %dcc %Eimm", INSTR_JUMP_CC, 5);
    tacc_asm_form(matcher, "jmp", "%dkind %Eimm", INSTR_JUMP);

    tacc_asm_form(matcher, "ret", "%dkind", INSTR_RET);

    tacc_asm_form(matcher, "cwtd", "%dkind", INSTR_SEXT | INSTRFLAG_66);
    tacc_asm_form(matcher, "cltd", "%dkind", INSTR_SEXT);

    tacc_target_asm_produce_exts(matcher, "movzbw", "movzb", 8, 16, 0);
    tacc_target_asm_produce_exts(matcher, "movsbw", "movsb", 8, 16, 1);
    tacc_target_asm_produce_exts(matcher, "movzbl", "movzb", 8, 32, 0);
    tacc_target_asm_produce_exts(matcher, "movsbl", "movsb", 8, 32, 1);
    tacc_target_asm_produce_exts(matcher, "movzwl", "movzw", 16, 32, 0);
    tacc_target_asm_produce_exts(matcher, "movswl", "movsw", 16, 32, 1);

    tacc_target_asm_form_bwlq_r(
        matcher, INSTR_MUL_AX, ASM_WIDTH_BWL, GEN_BWLS("mul"));
    tacc_target_asm_form_bwlq_sib(
        matcher, INSTR_MUL_AX, ASM_WIDTH_BWL, GEN_BWLS("mul"));
    tacc_target_asm_form_bwlq_r(
        matcher, INSTR_IMUL_AX, ASM_WIDTH_BWL, GEN_BWLS("imul"));
    tacc_target_asm_form_bwlq_sib(
        matcher, INSTR_IMUL_AX, ASM_WIDTH_BWL, GEN_BWLS("imul"));
    tacc_target_asm_form_bwlq_r(
        matcher, INSTR_DIV, ASM_WIDTH_BWL, GEN_BWLS("div"));
    tacc_target_asm_form_bwlq_sib(
        matcher, INSTR_DIV, ASM_WIDTH_BWL, GEN_BWLS("div"));
    tacc_target_asm_form_bwlq_r(
        matcher, INSTR_IDIV, ASM_WIDTH_BWL, GEN_BWLS("idiv"));
    tacc_target_asm_form_bwlq_sib(
        matcher, INSTR_IDIV, ASM_WIDTH_BWL, GEN_BWLS("idiv"));
    tacc_target_asm_form_bwlq_rr(matcher,
                                 INSTR_IMUL_REG2 | INSTRFLAG_ALT,
                                 ASM_WIDTH_WL,
                                 GEN_BWLS("imul"));
    tacc_target_asm_form_bwlq_sib_r(
        matcher, INSTR_IMUL_REG2, ASM_WIDTH_WL, GEN_BWLS("imul"));

    tacc_target_asm_produce_shifts(matcher, 4, GEN_BWLS("shl"));
    tacc_target_asm_produce_shifts(matcher, 5, GEN_BWLS("shr"));
    tacc_target_asm_produce_shifts(matcher, 6, GEN_BWLS("sal"));
    tacc_target_asm_produce_shifts(matcher, 7, GEN_BWLS("sar"));

    tacc_target_asm_form_bwlq_r(
        matcher, INSTR_NOT, ASM_WIDTH_BWL, GEN_BWLS("not"));
    tacc_target_asm_form_bwlq_sib(
        matcher, INSTR_NOT, ASM_WIDTH_BWL, GEN_BWLS("not"));
    tacc_target_asm_form_bwlq_r(
        matcher, INSTR_NEG, ASM_WIDTH_BWL, GEN_BWLS("neg"));
    tacc_target_asm_form_bwlq_sib(
        matcher, INSTR_NEG, ASM_WIDTH_BWL, GEN_BWLS("neg"));
}
