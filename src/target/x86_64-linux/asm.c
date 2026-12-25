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

static void tacc_target_asm_out64_le(struct tacc_asm_state *state,
                                     struct tacc_asm_symbol *symbol) {
    if (symbol->name == NULL) {
        tacc_asm_out8(state, (uint8_t) (symbol->offset->low));
        tacc_asm_out8(state, (uint8_t) (symbol->offset->low >> 8));
        tacc_asm_out8(state, (uint8_t) (symbol->offset->low >> 16));
        tacc_asm_out8(state, (uint8_t) (symbol->offset->low >> 24));
        tacc_asm_out8(state, (uint8_t) (symbol->offset->high));
        tacc_asm_out8(state, (uint8_t) (symbol->offset->high >> 8));
        tacc_asm_out8(state, (uint8_t) (symbol->offset->high >> 16));
        tacc_asm_out8(state, (uint8_t) (symbol->offset->high >> 24));
        return;
    }
    tacc_asm_emit_reloc_a(state, symbol, 0, 1 /* R_X86_64_64 */);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
}

static void tacc_target_asm_out32_le(struct tacc_asm_state *state,
                                     struct tacc_asm_symbol *symbol) {
    if (symbol->name == NULL) {
        tacc_asm_out8(state, (uint8_t) (symbol->offset->low));
        tacc_asm_out8(state, (uint8_t) (symbol->offset->low >> 8));
        tacc_asm_out8(state, (uint8_t) (symbol->offset->low >> 16));
        tacc_asm_out8(state, (uint8_t) (symbol->offset->low >> 24));
        return;
    }
    tacc_asm_emit_reloc_a(state, symbol, 0, 11 /* R_X86_64_32S */);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
}

void tacc_target_asm_output_8byte(struct tacc_asm_state *state,
                                  struct tacc_asm_symbol *sym) {
    tacc_target_asm_out64_le(state, sym);
}
void tacc_target_asm_output_4byte(struct tacc_asm_state *state,
                                  struct tacc_asm_symbol *sym) {
    tacc_target_asm_out32_le(state, sym);
}

static void tacc_target_asm_out16_le(struct tacc_asm_state *state,
                                     struct tacc_asm_symbol *symbol) {
    if (symbol->name == NULL) {
        tacc_asm_out8(state, (uint8_t) (symbol->offset->low));
        tacc_asm_out8(state, (uint8_t) (symbol->offset->low >> 8));
        return;
    }
    /* Unofficial relocation */
    tacc_asm_emit_reloc_a(state, symbol, 0, 12 /* R_X86_64_16 */);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
}

enum tacc_target_asm_stmt {
    INSTR_SIMPLE,
    INSTR_MODRM,
    INSTR_OP_PLUS_REG,

    INSTRFLAG_F2 = 0x400000,
    INSTRFLAG_F3 = 0x800000,
    INSTRFLAG_66 = 0x1000000,
    INSTRFLAG_REXW = 0x2000000,
    INSTRFLAG_OR1 = 0x4000000,
    INSTRFLAG_IMM8 = 0x8000000,
    INSTRFLAG_IMM16 = 0x10000000,
    INSTRFLAG_IMM32 = 0x18000000,
    INSTRFLAG_IMM64 = 0x20000000,
    INSTRFLAG_IMM_PCREL = 0x40000000,
    INSTRFLAG_IMM_FLAGS = 0x78000000,
    INSTRFLAG_ALL = 0x7FC00000
};

static void tacc_target_asm_emit_pcrel32(struct tacc_asm_state *state,
                                         struct tacc_asm_symbol *symbol) {
    tacc_assert(ASSERT_DIAG,
                symbol->name != NULL,
                "pc-relative relocation without target");
    tacc_asm_emit_reloc_a(state, symbol, -4, 2 /* R_X86_64_PC32 */);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
}

static void tacc_target_asm_out_le(struct tacc_asm_state *state,
                                   uint32_t imm_flags,
                                   struct tacc_asm_symbol *symbol) {
    switch (imm_flags) {
    case INSTRFLAG_IMM8:
        if (symbol->name != NULL) {
            /* Unofficial relocation */
            tacc_asm_emit_reloc_a(state, symbol, 0, 14 /* R_X86_64_8 */);
            tacc_asm_out8(state, 0);
        } else {
            tacc_asm_out8(state, (uint8_t) (symbol->offset->low));
        }
        break;
    case INSTRFLAG_IMM16:
        tacc_target_asm_out16_le(state, symbol);
        break;
    case INSTRFLAG_IMM32:
        tacc_target_asm_out32_le(state, symbol);
        break;
    case 0x58000000:
        tacc_target_asm_emit_pcrel32(state, symbol);
        break;
    case INSTRFLAG_IMM64:
        tacc_target_asm_out64_le(state, symbol);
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

enum tacc_target_asm_width {
    ASM_WIDTH_B = 0x8,
    ASM_WIDTH_W = 0x10,
    ASM_WIDTH_L = 0x20,
    ASM_WIDTH_Q = 0x40,
    ASM_WIDTH_X = 0x100,
    ASM_WIDTH_BWLQ = 0x78,
    ASM_WIDTH_BWL = 0x38,
    ASM_WIDTH_WLQ = 0x70,
    ASM_WIDTH_WQ = 0x50,
};

enum tacc_target_asm_operand_form {
    FORM_REG,

    SIB_ABS,
    SIB_ABS_INDEX,
    SIB_PCREL,
    SIB_BASE,
    SIB_BASE_INDEX,
    SIB_ABS_INDEX_32,
    SIB_PCREL_32,
    SIB_BASE_32,
    SIB_BASE_INDEX_32,
};

enum tacc_target_asm_reg {
    ASM_REG_RAX,
    ASM_REG_RBX,
    ASM_REG_RCX,
    ASM_REG_RDX,
    ASM_REG_RSP,
    ASM_REG_RBP,
    ASM_REG_RSI,
    ASM_REG_RDI,
    ASM_REG_R8,
    ASM_REG_R9,
    ASM_REG_R10,
    ASM_REG_R11,
    ASM_REG_R12,
    ASM_REG_R13,
    ASM_REG_R14,
    ASM_REG_R15,
};

enum tacc_target_asm_reg8_flags {
    ASM_REGFLAG_SETS_REXBIT = 8,
    ASM_REGFLAG_NEEDS_REX = 0x20,
    ASM_REGFLAG_NEEDS_NO_REX = 0x40,
};

static tacc_bool tacc_target_asm_needs_no_rex(uint32_t reg_id) {
    return (reg_id & ASM_REGFLAG_NEEDS_NO_REX) != 0;
}
static tacc_bool tacc_target_asm_needs_rex(uint32_t reg_id) {
    return (reg_id & ASM_REGFLAG_NEEDS_REX) != 0;
}
static tacc_bool tacc_target_asm_needs_rex_bit(uint32_t reg_id) {
    return (reg_id & ASM_REGFLAG_SETS_REXBIT) != 0;
}

static tacc_bool tacc_asm_stmt_is_reg(struct tacc_asm_statement *stmt) {
    return tacc_asm_stmt_get_i32(stmt, "form") == FORM_REG;
}

static enum tacc_target_asm_reg
tacc_asm_stmt_get_reg(struct tacc_asm_statement *stmt) {
    tacc_assert(
        ASSERT_ICE, tacc_asm_stmt_is_reg(stmt), "not a register operand");
    return tacc_asm_stmt_get_i32(stmt, "reg");
}

static uint8_t tacc_asm_stmt_get_reg_field(struct tacc_asm_statement *stmt) {
    if (tacc_asm_stmt_is_sub(stmt, "reg")) {
        return tacc_asm_stmt_get_reg_field(tacc_asm_stmt_get_sub(stmt, "reg"));
    }
    return (uint8_t) tacc_asm_stmt_get_i32(stmt, "reg");
}

static tacc_bool tacc_asm_stmt_is_sib(struct tacc_asm_statement *stmt) {
    return tacc_asm_stmt_get_i32(stmt, "form") >= SIB_ABS &&
           tacc_asm_stmt_get_i32(stmt, "form") <= SIB_BASE_INDEX_32;
}

static void tacc_target_asm_output_rex(struct tacc_asm_state *state,
                                       uint8_t rex) {
    if ((rex & 0x80) != 0) {
        tacc_assert(
            ASSERT_DIAG, (rex & 0x7F) == 0, "cannot use REX prefix here");
        return;
    }
    if (rex == 0) {
        return;
    }
    tacc_asm_out8(state, rex);
}

static uint8_t tacc_target_asm_normalize_reg(uint8_t reg_in,
                                             uint8_t *rex,
                                             uint8_t rex_bit) {
    uint8_t reg;

    reg = reg_in;

    if (tacc_target_asm_needs_no_rex(reg)) {
        *rex = 0x80;
    }
    if (tacc_target_asm_needs_rex(reg)) {
        *rex = *rex | 0x40;
        *rex = *rex | 0x40;
    }
    if (tacc_target_asm_needs_rex_bit(reg)) {
        *rex = *rex | 0x40 | rex_bit;
    }

    reg = reg & 7;

    return reg;
}

static void tacc_target_asm_emit_mem_op(uint8_t rex_in,
                                        struct tacc_asm_statement *rm_op,
                                        uint32_t reg_field,
                                        uint32_t base_op,
                                        struct tacc_asm_state *state) {
    uint32_t reg;
    struct tacc_asm_symbol *displacement;
    uint32_t mod;
    uint32_t rm;
    uint8_t rex;
    struct tacc_asm_symbol *sib_scale;
    uint32_t sib_scale_enc;
    uint32_t sib_index;
    uint32_t sib_base;
    enum tacc_target_asm_operand_form sib_form;
    tacc_bool is_addr_32;
    tacc_bool encode_sib;
    tacc_bool is_zero_disp;

    rex = rex_in;
    is_addr_32 = 0;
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
        rm = ASM_REG_RSP;
        sib_scale = NULL;
        sib_base = ASM_REG_RBP;
        sib_index = ASM_REG_RSP;
        break;

    case SIB_ABS_INDEX_32:
        is_addr_32 = 1;
        /* fallthrough */
    case SIB_ABS_INDEX:
        mod = 0;
        rm = ASM_REG_RSP;
        sib_base = ASM_REG_RBP;
        sib_index = (uint8_t) tacc_asm_stmt_get_reg(
            tacc_asm_stmt_get_sub(rm_op, "index"));
        tacc_assert(
            ASSERT_DIAG, sib_index != ASM_REG_RSP, "cannot use rsp as index");
        sib_scale = tacc_asm_stmt_get_symbol(rm_op, "scale");
        break;

    case SIB_PCREL_32:
        is_addr_32 = 1;
        /* fallthrough */
    case SIB_PCREL:
        mod = 0;
        rm = ASM_REG_RBP;
        encode_sib = 0;
        break;

    case SIB_BASE_32:
        is_addr_32 = 1;
        /* fallthrough */
    case SIB_BASE:
        rm = (uint8_t) tacc_asm_stmt_get_reg(
            tacc_asm_stmt_get_sub(rm_op, "base"));
        if (rm == ASM_REG_RBP || rm == ASM_REG_R13 || !is_zero_disp) {
            mod = 2;
        } else if (is_zero_disp) {
            mod = 0;
            displacement = NULL;
        }
        if (rm == ASM_REG_R12 || rm == ASM_REG_RSP) {
            sib_base = rm;
            sib_index = ASM_REG_RSP;
            sib_scale = NULL;
            /* transform to SIB form rather than rm form */
            rm = ASM_REG_RSP;
        } else {
            encode_sib = 0;
        }
        break;

    case SIB_BASE_INDEX_32:
        is_addr_32 = 1;
        /* fallthrough */
    case SIB_BASE_INDEX:
        sib_base = (uint8_t) tacc_asm_stmt_get_reg(
            tacc_asm_stmt_get_sub(rm_op, "base"));

        if (sib_base == ASM_REG_RBP || sib_base == ASM_REG_R13 ||
            !is_zero_disp) {
            mod = 2;
        } else if (is_zero_disp) {
            mod = 0;
            displacement = NULL;
        }

        rm = ASM_REG_RSP;
        sib_index = (uint8_t) tacc_asm_stmt_get_reg(
            tacc_asm_stmt_get_sub(rm_op, "index"));
        tacc_assert(
            ASSERT_DIAG, sib_index != ASM_REG_RSP, "cannot use rsp as index");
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

    if (is_addr_32) {
        /* address size override */
        tacc_asm_out8(state, 0x67);
    }

    if (encode_sib) {
        tacc_assert(ASSERT_DIAG,
                    !tacc_target_asm_needs_rex_bit(rm),
                    "cannot extend both rm and sib_base");
        if (tacc_target_asm_needs_rex_bit(sib_index)) {
            rex = rex | 0x42;
        }
        if (tacc_target_asm_needs_rex_bit(sib_base)) {
            rex = rex | 0x41;
        }
    } else if (tacc_target_asm_needs_rex_bit(rm)) {
        rex = rex | 0x41;
    }

    tacc_target_asm_output_rex(state, rex);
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
                                    uint8_t rex_in,
                                    struct tacc_asm_state *state) {
    uint32_t from;
    uint32_t to;
    uint8_t rex;
    uint8_t modrm;

    from = reg_op;
    to = rm_op;
    rex = rex_in;

    from = tacc_target_asm_normalize_reg((uint8_t) from, &rex, 4);
    to = tacc_target_asm_normalize_reg((uint8_t) to, &rex, 1);
    tacc_target_asm_output_rex(state, rex);
    tacc_target_asm_out_multiop(state, op);
    modrm = (uint8_t) (0xc0 | (to & 7) | ((from & 7) << 3));
    tacc_asm_out8(state, modrm);
}

static void tacc_target_asm_emit_sib_r(struct tacc_asm_statement *rm_op,
                                       uint8_t reg_field,
                                       uint32_t base_op,
                                       uint8_t rex_in,
                                       struct tacc_asm_state *state) {
    uint32_t reg;
    uint8_t rex;

    rex = rex_in;
    reg = tacc_target_asm_normalize_reg(reg_field, &rex, 4);
    tacc_target_asm_emit_mem_op(rex, rm_op, reg, base_op, state);
}

static void tacc_target_asm_emit_modrm_rm(uint32_t base_op,
                                          uint8_t reg,
                                          struct tacc_asm_statement *rm_op,
                                          uint8_t rex_init,
                                          struct tacc_asm_state *state) {
    uint8_t rex;

    rex = rex_init;

    if (tacc_asm_stmt_is_reg(rm_op)) {
        tacc_target_asm_emit_rr(
            reg, tacc_asm_stmt_get_reg(rm_op), base_op, rex, state);
    } else if (tacc_asm_stmt_is_sib(rm_op)) {
        tacc_target_asm_emit_sib_r(rm_op, reg, base_op, rex, state);
    } else {
        tacc_assert(ASSERT_ICE, 0, "I don't know this kind of modrm");
    }
}

void tacc_target_asm_process_statement(struct tacc_asm_statement *stmt,
                                       struct tacc_asm_state *state) {
    uint32_t kind;
    uint32_t flags;
    uint32_t imm_flags;
    uint8_t rex_init;
    uint8_t op_mask;

    kind = tacc_asm_stmt_get_i32(stmt, "kind");
    flags = kind & INSTRFLAG_ALL;

    if ((flags & INSTRFLAG_66) != 0) {
        tacc_asm_out8(state, 0x66);
    }
    if ((flags & INSTRFLAG_F2) != 0) {
        tacc_asm_out8(state, 0xF2);
    }
    if ((flags & INSTRFLAG_F3) != 0) {
        tacc_asm_out8(state, 0xF3);
    }
    if ((flags & INSTRFLAG_REXW) != 0) {
        rex_init = 0x48;
    } else {
        rex_init = 0;
    }
    if ((flags & INSTRFLAG_OR1) != 0) {
        op_mask = 1;
    } else {
        op_mask = 0;
    }
    imm_flags = flags & INSTRFLAG_IMM_FLAGS;

    switch ((enum tacc_target_asm_stmt)(kind & ~flags)) {
    case INSTR_SIMPLE:
        tacc_target_asm_output_rex(state, rex_init);
        tacc_target_asm_out_multiop(
            state, tacc_asm_stmt_get_i32(stmt, "opcode") | op_mask);
        break;
    case INSTR_MODRM:
        tacc_target_asm_emit_modrm_rm(tacc_asm_stmt_get_i32(stmt, "opcode") |
                                          op_mask,
                                      tacc_asm_stmt_get_reg_field(stmt),
                                      tacc_asm_stmt_get_sub(stmt, "rm"),
                                      rex_init,
                                      state);
        break;
    case INSTR_OP_PLUS_REG:
        op_mask = tacc_target_asm_normalize_reg(
            tacc_asm_stmt_get_reg_field(stmt), &rex_init, 1);
        tacc_target_asm_output_rex(state, rex_init);
        tacc_target_asm_out_multiop(
            state, tacc_asm_stmt_get_i32(stmt, "opcode") | op_mask);
        break;
    default:
        tacc_assert(ASSERT_ICE, 0, "I don't know this instruction...");
        break;
    }

    if (imm_flags != 0) {
        tacc_target_asm_out_le(
            state, imm_flags, tacc_asm_stmt_get_symbol(stmt, "imm"));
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

static void tacc_target_asm_form_rm_reg(struct tacc_asm_matcher *matcher,
                                        uint32_t insn,
                                        uint32_t flags,
                                        const char *key,
                                        const char *key_prefixed,
                                        const char *reg) {
    tacc_target_asm_form_2(matcher,
                           key_prefixed,
                           key,
                           "%dkind %dopcode %?rm, %?reg",
                           INSTR_MODRM | flags,
                           insn,
                           reg,
                           reg);
    tacc_target_asm_form_2(matcher,
                           key_prefixed,
                           key,
                           "%dkind %dopcode %?rm, %?reg",
                           INSTR_MODRM | flags,
                           insn,
                           "@sib",
                           reg);
}
static void tacc_target_asm_form_rm_reg_1(struct tacc_asm_matcher *matcher,
                                          uint32_t insn,
                                          uint32_t flags,
                                          const char *key,
                                          const char *reg) {
    tacc_asm_form(matcher,
                  key,
                  "%dkind %dopcode %?rm, %?reg",
                  INSTR_MODRM | flags,
                  insn,
                  reg,
                  reg);
    tacc_asm_form(matcher,
                  key,
                  "%dkind %dopcode %?rm, %?reg",
                  INSTR_MODRM | flags,
                  insn,
                  "@sib",
                  reg);
}
static void tacc_target_asm_form_reg_rm(struct tacc_asm_matcher *matcher,
                                        uint32_t insn,
                                        uint32_t flags,
                                        const char *key,
                                        const char *key_prefixed,
                                        const char *reg) {
    tacc_target_asm_form_2(matcher,
                           key_prefixed,
                           key,
                           "%dkind %dopcode %?reg, %?rm",
                           INSTR_MODRM | flags,
                           insn,
                           reg,
                           reg);
    tacc_target_asm_form_2(matcher,
                           key_prefixed,
                           key,
                           "%dkind %dopcode %?reg, %?rm",
                           INSTR_MODRM | flags,
                           insn,
                           reg,
                           "@sib");
}
static void tacc_target_asm_form_reg_rm_1(struct tacc_asm_matcher *matcher,
                                          uint32_t insn,
                                          uint32_t flags,
                                          const char *key,
                                          const char *reg) {
    tacc_asm_form(matcher,
                  key,
                  "%dkind %dopcode %?reg, %?rm",
                  INSTR_MODRM | flags,
                  insn,
                  reg,
                  reg);
    tacc_asm_form(matcher,
                  key,
                  "%dkind %dopcode %?reg, %?rm",
                  INSTR_MODRM | flags,
                  insn,
                  reg,
                  "@sib");
}
static void tacc_target_asm_form_imm_rm(struct tacc_asm_matcher *matcher,
                                        uint32_t insn,
                                        uint32_t reg_op,
                                        uint32_t flags,
                                        const char *key,
                                        const char *key_prefixed,
                                        const char *reg) {
    tacc_target_asm_form_2(matcher,
                           key_prefixed,
                           key,
                           "%dkind %dopcode %dreg $%Eimm, %?rm",
                           INSTR_MODRM | flags,
                           insn,
                           reg_op,
                           reg,
                           reg);
    tacc_target_asm_form_2(matcher,
                           key_prefixed,
                           key,
                           "%dkind %dopcode %dreg $%Eimm, %?rm",
                           INSTR_MODRM | flags,
                           insn,
                           reg_op,
                           "@sib",
                           reg);
}

static void tacc_target_asm_form_rm(struct tacc_asm_matcher *matcher,
                                    uint32_t insn,
                                    uint32_t reg_op,
                                    uint32_t flags,
                                    const char *key,
                                    const char *key_prefixed,
                                    const char *reg) {
    tacc_target_asm_form_2(matcher,
                           key_prefixed,
                           key,
                           "%dkind %dopcode %dreg %?rm",
                           INSTR_MODRM | flags,
                           insn,
                           reg_op,
                           reg);
    tacc_target_asm_form_2(matcher,
                           key_prefixed,
                           key,
                           "%dkind %dopcode %dreg %?rm",
                           INSTR_MODRM | flags,
                           insn,
                           reg_op,
                           "@sib");
}

static void tacc_target_asm_form_rm_1(struct tacc_asm_matcher *matcher,
                                      uint32_t insn,
                                      uint32_t reg_op,
                                      uint32_t flags,
                                      const char *key,
                                      const char *reg) {
    if (reg != NULL) {
        tacc_asm_form(matcher,
                      key,
                      "%dkind %dopcode %dreg %?rm",
                      INSTR_MODRM | flags,
                      insn,
                      reg_op,
                      reg);
    }
    tacc_asm_form(matcher,
                  key,
                  "%dkind %dopcode %dreg %?rm",
                  INSTR_MODRM | flags,
                  insn,
                  reg_op,
                  "@sib");
}

static void tacc_target_asm_produce_shifts(struct tacc_asm_matcher *matcher,
                                           uint32_t reg_op,
                                           uint32_t flags,
                                           const char *key,
                                           const char *key_prefixed,
                                           const char *reg) {
    uint32_t immflags;

    immflags = flags | INSTRFLAG_IMM8;

    tacc_asm_form(matcher,
                  key_prefixed,
                  "%dkind %dopcode %dreg %% cl, %?rm",
                  INSTR_MODRM | flags,
                  0xD2,
                  reg_op,
                  "@sib");
    tacc_target_asm_form_2(matcher,
                           key_prefixed,
                           key,
                           "%dkind %dopcode %dreg %% cl, %?rm",
                           INSTR_MODRM | flags,
                           0xD2,
                           reg_op,
                           reg);

    tacc_asm_form(matcher,
                  key_prefixed,
                  "%dkind %dopcode %dreg $ %Eimm, %?rm",
                  INSTR_MODRM | immflags,
                  0xC0,
                  reg_op,
                  "@sib");
    tacc_asm_form(matcher,
                  key_prefixed,
                  "%dkind %dopcode %dreg $ %Eimm, %?rm",
                  INSTR_MODRM | immflags,
                  0xC0,
                  reg_op,
                  reg);
}

#define GEN_BWLQS(base_name)                                              \
    base_name, base_name "b", base_name "w", base_name "l", base_name "q"
#define GEN_CC(cc) "j" cc, "jn" cc, "set" cc, "setn" cc

static void tacc_target_asm_init_regs(struct tacc_asm_matcher *matcher,
                                      char *name_8,
                                      char *name_16,
                                      char *name_32,
                                      char *name_64,
                                      char *name_xmm,
                                      int i,
                                      int reg8_flags) {
    tacc_asm_form(matcher,
                  "@reg8",
                  "%% %s %dform %dreg",
                  name_8,
                  FORM_REG,
                  i | reg8_flags);
    tacc_asm_form(
        matcher, "@reg16", "%% %s %dform %dreg", name_16, FORM_REG, i);
    tacc_asm_form(
        matcher, "@reg32", "%% %s %dform %dreg", name_32, FORM_REG, i);
    tacc_asm_form(
        matcher, "@reg64", "%% %s %dform %dreg", name_64, FORM_REG, i);
    tacc_asm_form(
        matcher, "@regxmm", "%% %s %dform %dreg", name_xmm, FORM_REG, i);
}

static void tacc_target_asm_gen_cc(struct tacc_asm_matcher *matcher,
                                   const char *jcc,
                                   const char *jncc,
                                   const char *setcc,
                                   const char *setncc,
                                   uint8_t cc_id) {
    tacc_asm_form(matcher,
                  jcc,
                  "%dkind %dopcode %Eimm",
                  INSTR_SIMPLE | INSTRFLAG_IMM32 | INSTRFLAG_IMM_PCREL,
                  0x0F80 | cc_id);
    tacc_asm_form(matcher,
                  jncc,
                  "%dkind %dopcode %Eimm",
                  INSTR_SIMPLE | INSTRFLAG_IMM32 | INSTRFLAG_IMM_PCREL,
                  0x0F80 | (cc_id ^ 1));

    tacc_asm_form(matcher,
                  setcc,
                  "%dkind %dopcode %dreg %?rm",
                  INSTR_MODRM,
                  0x0F90 | cc_id,
                  0,
                  "@reg8");
    tacc_asm_form(matcher,
                  setcc,
                  "%dkind %dopcode %dreg %?rm",
                  INSTR_MODRM,
                  0x0F90 | cc_id,
                  0,
                  "@sib");

    tacc_asm_form(matcher,
                  setncc,
                  "%dkind %dopcode %dreg %?rm",
                  INSTR_MODRM,
                  0x0F90 | (cc_id ^ 1),
                  0,
                  "@reg8");
    tacc_asm_form(matcher,
                  setncc,
                  "%dkind %dopcode %dreg %?rm",
                  INSTR_MODRM,
                  0x0F90 | (cc_id ^ 1),
                  0,
                  "@sib");
}

static const char *tacc_target_asm_pick(uint32_t width,
                                        const char *b,
                                        const char *w,
                                        const char *l,
                                        const char *q) {
    switch (width) {
    case 8:
        return b;
    case 16:
        return w;
    case 32:
        return l;
    case 64:
        return q;
    default:
        tacc_assert(ASSERT_ICE, 0, "bad width");
    }
}

#define WPICK(str)                                                       \
    str, tacc_target_asm_pick(width, str "b", str "w", str "l", str "q")

void tacc_target_asm_init_matchers(struct tacc_asm_matcher *matcher) {
    const char *reg;
    uint32_t width;
    uint32_t flags;
    uint32_t immflags;

    tacc_asm_form(matcher, "@st", "%dreg %%st(0)", 0);
    tacc_asm_form(matcher, "@st", "%dreg %%st(1)", 1);
    tacc_asm_form(matcher, "@st", "%dreg %%st(2)", 2);
    tacc_asm_form(matcher, "@st", "%dreg %%st(3)", 3);
    tacc_asm_form(matcher, "@st", "%dreg %%st(4)", 4);
    tacc_asm_form(matcher, "@st", "%dreg %%st(5)", 5);
    tacc_asm_form(matcher, "@st", "%dreg %%st(6)", 6);
    tacc_asm_form(matcher, "@st", "%dreg %%st(7)", 7);

    tacc_target_asm_init_regs(matcher, "al", "ax", "eax", "rax", "xmm0", 0, 0);
    tacc_target_asm_init_regs(matcher, "cl", "cx", "ecx", "rcx", "xmm1", 1, 0);
    tacc_target_asm_init_regs(matcher, "dl", "dx", "edx", "rdx", "xmm2", 2, 0);
    tacc_target_asm_init_regs(matcher, "bl", "bx", "ebx", "rbx", "xmm3", 3, 0);
    tacc_target_asm_init_regs(
        matcher, "spl", "sp", "esp", "rsp", "xmm4", 4, ASM_REGFLAG_NEEDS_REX);
    tacc_target_asm_init_regs(
        matcher, "bpl", "bp", "ebp", "rbp", "xmm5", 5, ASM_REGFLAG_NEEDS_REX);
    tacc_target_asm_init_regs(
        matcher, "sil", "si", "esi", "rsi", "xmm6", 6, ASM_REGFLAG_NEEDS_REX);
    tacc_target_asm_init_regs(
        matcher, "dil", "di", "edi", "rdi", "xmm7", 7, ASM_REGFLAG_NEEDS_REX);
    tacc_target_asm_init_regs(matcher, "r8b", "r8w", "r8d", "r8", "xmm8", 8, 0);
    tacc_target_asm_init_regs(matcher, "r9b", "r9w", "r9d", "r9", "xmm9", 9, 0);
    tacc_target_asm_init_regs(
        matcher, "r10b", "r10w", "r10d", "r10", "xmm10", 10, 0);
    tacc_target_asm_init_regs(
        matcher, "r11b", "r11w", "r11d", "r11", "xmm11", 11, 0);
    tacc_target_asm_init_regs(
        matcher, "r12b", "r12w", "r12d", "r12", "xmm12", 12, 0);
    tacc_target_asm_init_regs(
        matcher, "r13b", "r13w", "r13d", "r13", "xmm13", 13, 0);
    tacc_target_asm_init_regs(
        matcher, "r14b", "r14w", "r14d", "r14", "xmm14", 14, 0);
    tacc_target_asm_init_regs(
        matcher, "r15b", "r15w", "r15d", "r15", "xmm15", 15, 0);
    tacc_asm_form(matcher,
                  "@reg8",
                  "%% ah %dform %dreg",
                  FORM_REG,
                  4 | ASM_REGFLAG_NEEDS_NO_REX);
    tacc_asm_form(matcher,
                  "@reg8",
                  "%% ch %dform %dreg",
                  FORM_REG,
                  5 | ASM_REGFLAG_NEEDS_NO_REX);
    tacc_asm_form(matcher,
                  "@reg8",
                  "%% dh %dform %dreg",
                  FORM_REG,
                  6 | ASM_REGFLAG_NEEDS_NO_REX);
    tacc_asm_form(matcher,
                  "@reg8",
                  "%% bh %dform %dreg",
                  FORM_REG,
                  7 | ASM_REGFLAG_NEEDS_NO_REX);

    tacc_asm_form(
        matcher, "@sib", "%dform %edisp ( %?base )", SIB_BASE, 0, "@reg64");
    tacc_asm_form(
        matcher, "@sib", "%dform %edisp ( %?base )", SIB_BASE_32, 0, "@reg32");
    tacc_asm_form(matcher,
                  "@sib",
                  "%dform %edisp (%?base, %?index) %dscale",
                  SIB_BASE_INDEX,
                  0,
                  "@reg64",
                  "@reg64",
                  1);
    tacc_asm_form(matcher,
                  "@sib",
                  "%dform %edisp (%?base,%?index) %dscale",
                  SIB_BASE_INDEX_32,
                  0,
                  "@reg32",
                  "@reg32",
                  1);
    tacc_asm_form(matcher,
                  "@sib",
                  "%dform %edisp(%?base,%?index,%escale)",
                  SIB_BASE_INDEX,
                  0,
                  "@reg64",
                  "@reg64",
                  1);
    tacc_asm_form(matcher,
                  "@sib",
                  "%dform %edisp(%?base,%?index,%escale)",
                  0,
                  SIB_BASE_INDEX_32,
                  "@reg64",
                  "@reg64",
                  1);
    tacc_asm_form(matcher,
                  "@sib",
                  "%dform %edisp(,%?index,%escale)",
                  SIB_ABS_INDEX,
                  0,
                  "@reg64",
                  1);
    tacc_asm_form(matcher,
                  "@sib",
                  "%dform %edisp(,%?index,%escale)",
                  SIB_ABS_INDEX_32,
                  0,
                  "@reg32",
                  1);
    tacc_asm_form(matcher, "@sib", "%dform %edisp(%% rip)", SIB_PCREL, 0);
    tacc_asm_form(matcher, "@sib", "%dform %edisp(%% eip)", SIB_PCREL_32, 0);
    tacc_asm_form(matcher,
                  "@sib",
                  "%dform %edisp(,%?index,%escale)",
                  SIB_ABS_INDEX_32,
                  0,
                  "@reg32",
                  1);
    tacc_asm_form(matcher, "@sib", "%dform %Edisp", SIB_ABS);

    for (width = 8; width <= 64; width = width * 2) {
        if (width == 8) {
            reg = "@reg8";
            flags = 0;
            immflags = flags | INSTRFLAG_IMM8;
        } else if (width == 16) {
            reg = "@reg16";
            flags = INSTRFLAG_66 | INSTRFLAG_OR1;
            immflags = flags | INSTRFLAG_IMM16;
        } else if (width == 32) {
            reg = "@reg32";
            flags = INSTRFLAG_OR1;
            immflags = flags | INSTRFLAG_IMM32;
        } else if (width == 64) {
            reg = "@reg64";
            flags = INSTRFLAG_REXW | INSTRFLAG_OR1;
            immflags = flags | INSTRFLAG_IMM32;
        }
        tacc_target_asm_form_rm_reg(matcher, 0x8A, flags, WPICK("mov"), reg);
        tacc_target_asm_form_reg_rm(matcher, 0x88, flags, WPICK("mov"), reg);
        tacc_target_asm_form_rm_reg(matcher, 0x02, flags, WPICK("add"), reg);
        tacc_target_asm_form_reg_rm(matcher, 0x00, flags, WPICK("add"), reg);
        tacc_target_asm_form_rm_reg(matcher, 0x2A, flags, WPICK("sub"), reg);
        tacc_target_asm_form_reg_rm(matcher, 0x28, flags, WPICK("sub"), reg);
        tacc_target_asm_form_rm_reg(matcher, 0x32, flags, WPICK("xor"), reg);
        tacc_target_asm_form_reg_rm(matcher, 0x08, flags, WPICK("xor"), reg);
        tacc_target_asm_form_rm_reg(matcher, 0x0A, flags, WPICK("or"), reg);
        tacc_target_asm_form_reg_rm(matcher, 0x08, flags, WPICK("or"), reg);
        tacc_target_asm_form_rm_reg(matcher, 0x22, flags, WPICK("and"), reg);
        tacc_target_asm_form_reg_rm(matcher, 0x20, flags, WPICK("and"), reg);
        tacc_target_asm_form_imm_rm(
            matcher, 0x80, 0, immflags, WPICK("add"), reg);
        tacc_target_asm_form_imm_rm(
            matcher, 0x80, 5, immflags, WPICK("sub"), reg);
        tacc_target_asm_form_imm_rm(
            matcher, 0x80, 6, immflags, WPICK("xor"), reg);
        tacc_target_asm_form_imm_rm(
            matcher, 0x80, 1, immflags, WPICK("or"), reg);
        tacc_target_asm_form_imm_rm(
            matcher, 0x80, 4, immflags, WPICK("and"), reg);

        if (width != 64) {
            tacc_target_asm_form_imm_rm(
                matcher, 0xC6, 0, immflags, WPICK("mov"), reg);
        }

        /* Order is insignificant, but we must generate 0x84 opcode. */
        tacc_target_asm_form_rm_reg(matcher, 0x84, flags, WPICK("test"), reg);
        tacc_target_asm_form_reg_rm(matcher, 0x84, flags, WPICK("test"), reg);
        tacc_target_asm_form_imm_rm(
            matcher, 0xF6, 0, immflags, WPICK("test"), reg);
        tacc_target_asm_form_rm_reg(matcher, 0x3A, flags, WPICK("cmp"), reg);
        tacc_target_asm_form_reg_rm(matcher, 0x38, flags, WPICK("cmp"), reg);
        tacc_target_asm_form_imm_rm(
            matcher, 0x80, 7, immflags, WPICK("cmp"), reg);

        if (width != 8) {
            tacc_target_asm_form_2(matcher,
                                   WPICK("lea"),
                                   "%dkind %dopcode %?rm, %?reg",
                                   INSTR_MODRM |
                                       (flags & (uint32_t) ~INSTRFLAG_OR1),
                                   0x8D,
                                   "@sib",
                                   reg);
        }

        if (width != 8 && width != 32) {
            tacc_target_asm_form_2(matcher,
                                   WPICK("push"),
                                   "%dkind %dopcode %?reg",
                                   INSTR_OP_PLUS_REG | (flags & INSTRFLAG_66),
                                   0x50,
                                   reg);
            tacc_target_asm_form_2(matcher,
                                   WPICK("pop"),
                                   "%dkind %dopcode %?reg",
                                   INSTR_OP_PLUS_REG | (flags & INSTRFLAG_66),
                                   0x58,
                                   reg);
            tacc_target_asm_form_rm(
                matcher, 0xFF, 6, flags & INSTRFLAG_66, WPICK("push"), reg);
            tacc_target_asm_form_rm(
                matcher, 0x8F, 0, flags & INSTRFLAG_66, WPICK("pop"), reg);
        }

        if (width > 8) {
            tacc_target_asm_form_2(matcher,
                                   WPICK("movzb"),
                                   "%dkind %dopcode %?rm, %?reg",
                                   INSTR_MODRM |
                                       (flags & (uint32_t) ~INSTRFLAG_OR1),
                                   0x0FB6,
                                   "@reg8",
                                   reg);
            tacc_target_asm_form_2(matcher,
                                   WPICK("movzb"),
                                   "%dkind %dopcode %?rm, %?reg",
                                   INSTR_MODRM |
                                       (flags & (uint32_t) ~INSTRFLAG_OR1),
                                   0x0FB6,
                                   "@sib",
                                   reg);
            tacc_target_asm_form_2(matcher,
                                   WPICK("movsb"),
                                   "%dkind %dopcode %?rm, %?reg",
                                   INSTR_MODRM |
                                       (flags & (uint32_t) ~INSTRFLAG_OR1),
                                   0x0FBE,
                                   "@reg8",
                                   reg);
            tacc_target_asm_form_2(matcher,
                                   WPICK("movsb"),
                                   "%dkind %dopcode %?rm, %?reg",
                                   INSTR_MODRM |
                                       (flags & (uint32_t) ~INSTRFLAG_OR1),
                                   0x0FBE,
                                   "@sib",
                                   reg);
        }
        if (width > 16) {
            tacc_target_asm_form_2(matcher,
                                   WPICK("movzw"),
                                   "%dkind %dopcode %?rm, %?reg",
                                   INSTR_MODRM | flags,
                                   0x0FB6,
                                   "@reg16",
                                   reg);
            tacc_target_asm_form_2(matcher,
                                   WPICK("movzw"),
                                   "%dkind %dopcode %?rm, %?reg",
                                   INSTR_MODRM | flags,
                                   0x0FB6,
                                   "@sib",
                                   reg);
            tacc_target_asm_form_2(matcher,
                                   WPICK("movsw"),
                                   "%dkind %dopcode %?rm, %?reg",
                                   INSTR_MODRM | flags,
                                   0x0FBE,
                                   "@reg16",
                                   reg);
            tacc_target_asm_form_2(matcher,
                                   WPICK("movsw"),
                                   "%dkind %dopcode %?rm, %?reg",
                                   INSTR_MODRM | flags,
                                   0x0FBE,
                                   "@sib",
                                   reg);
        }

        tacc_target_asm_form_rm(matcher, 0xF6, 4, flags, WPICK("mul"), reg);
        tacc_target_asm_form_rm(matcher, 0xF6, 5, flags, WPICK("imul"), reg);
        tacc_target_asm_form_rm(matcher, 0xF6, 6, flags, WPICK("div"), reg);
        tacc_target_asm_form_rm(matcher, 0xF6, 7, flags, WPICK("idiv"), reg);
        if (width > 8) {
            tacc_target_asm_form_rm_reg(matcher,
                                        0x0FAF,
                                        flags & (uint32_t) ~INSTRFLAG_OR1,
                                        WPICK("imul"),
                                        reg);
        }

        tacc_target_asm_produce_shifts(matcher, 4, flags, WPICK("shl"), reg);
        tacc_target_asm_produce_shifts(matcher, 5, flags, WPICK("shr"), reg);
        tacc_target_asm_produce_shifts(matcher, 6, flags, WPICK("sal"), reg);
        tacc_target_asm_produce_shifts(matcher, 7, flags, WPICK("sar"), reg);

        tacc_target_asm_form_rm(matcher, 0xF6, 2, flags, WPICK("not"), reg);
        tacc_target_asm_form_rm(matcher, 0xF6, 3, flags, WPICK("neg"), reg);
    }
    tacc_target_asm_form_2(matcher,
                           "movabsq",
                           "movabs",
                           "%dkind %dopcode $ %Eimm, %?reg",
                           INSTR_OP_PLUS_REG | INSTRFLAG_IMM64 | INSTRFLAG_REXW,
                           0xB8,
                           "@reg64");
    tacc_target_asm_form_2(matcher,
                           "movq",
                           "mov",
                           "%dkind %dopcode $ %Eimm, %?reg",
                           INSTR_OP_PLUS_REG | INSTRFLAG_IMM64 | INSTRFLAG_REXW,
                           0xB8,
                           "@reg64");
    tacc_asm_form(matcher,
                  "pushq",
                  "%dkind %dopcode $ %Eimm",
                  INSTR_SIMPLE | INSTRFLAG_IMM32,
                  0x68);
    tacc_asm_form(matcher,
                  "pushw",
                  "%dkind %dopcode $ %Eimm",
                  INSTR_SIMPLE | INSTRFLAG_66 | INSTRFLAG_IMM16,
                  0x68);
    tacc_target_asm_form_2(matcher,
                           "callq",
                           "call",
                           "%dkind %dopcode %dreg * %?rm",
                           INSTR_MODRM,
                           0xFF,
                           2,
                           "@sib");
    tacc_target_asm_form_2(matcher,
                           "callq",
                           "call",
                           "%dkind %dopcode %dreg * %?rm",
                           INSTR_MODRM,
                           0xFF,
                           2,
                           "@reg64");
    tacc_target_asm_gen_cc(matcher, GEN_CC("o"), 0);
    tacc_target_asm_gen_cc(matcher, GEN_CC("b"), 2);
    tacc_target_asm_gen_cc(matcher, GEN_CC("c"), 2);
    tacc_target_asm_gen_cc(matcher, GEN_CC("ae"), 3);
    tacc_target_asm_gen_cc(matcher, GEN_CC("z"), 4);
    tacc_target_asm_gen_cc(matcher, GEN_CC("e"), 4);
    tacc_target_asm_gen_cc(matcher, GEN_CC("be"), 6);
    tacc_target_asm_gen_cc(matcher, GEN_CC("a"), 7);
    tacc_target_asm_gen_cc(matcher, GEN_CC("s"), 8);
    tacc_target_asm_gen_cc(matcher, GEN_CC("p"), 10);
    tacc_target_asm_gen_cc(matcher, "jpe", "jpo", "setpe", "setpo", 10);
    tacc_target_asm_gen_cc(matcher, GEN_CC("l"), 12);
    tacc_target_asm_gen_cc(matcher, GEN_CC("ge"), 13);
    tacc_target_asm_gen_cc(matcher, GEN_CC("le"), 14);
    tacc_target_asm_gen_cc(matcher, GEN_CC("g"), 15);
    tacc_asm_form(matcher,
                  "jmp",
                  "%dkind %dopcode %Eimm",
                  INSTR_SIMPLE | INSTRFLAG_IMM32 | INSTRFLAG_IMM_PCREL,
                  0xE9);

    tacc_asm_form(matcher, "ret", "%dkind %dopcode", INSTR_SIMPLE, 0xC3);

    tacc_asm_form(
        matcher, "cwtd", "%dkind %dopcode", INSTR_SIMPLE | INSTRFLAG_66, 0x99);
    tacc_asm_form(matcher, "cltd", "%dkind %dopcode", INSTR_SIMPLE, 0x99);
    tacc_asm_form(matcher,
                  "cqto",
                  "%dkind %dopcode",
                  INSTR_SIMPLE | INSTRFLAG_REXW,
                  0x99);

    tacc_target_asm_form_rm_1(matcher, 0xD9, 0, 0, "flds", NULL);
    tacc_target_asm_form_rm_1(matcher, 0xD9, 2, 0, "fsts", NULL);
    tacc_target_asm_form_rm_1(matcher, 0xD9, 3, 0, "fstps", NULL);
    tacc_target_asm_form_rm_1(matcher, 0xDD, 0, 0, "fldl", NULL);
    tacc_target_asm_form_rm_1(matcher, 0xDD, 2, 0, "fstl", NULL);
    tacc_target_asm_form_rm_1(matcher, 0xDD, 3, 0, "fstpl", NULL);
    tacc_target_asm_form_rm_1(matcher, 0xDB, 5, 0, "fldt", NULL);
    tacc_target_asm_form_rm_1(matcher, 0xDB, 7, 0, "fstpt", NULL);

    tacc_asm_form(matcher,
                  "faddp",
                  "%dkind %dopcode %?reg",
                  INSTR_OP_PLUS_REG,
                  0xDEC0,
                  "@st");
    tacc_asm_form(matcher,
                  "fmulp",
                  "%dkind %dopcode %?reg",
                  INSTR_OP_PLUS_REG,
                  0xDEC8,
                  "@st");
    tacc_asm_form(matcher,
                  "fsubp",
                  "%dkind %dopcode %?reg",
                  INSTR_OP_PLUS_REG,
                  0xDEE0,
                  "@st");
    tacc_asm_form(matcher,
                  "fdivp",
                  "%dkind %dopcode %?reg",
                  INSTR_OP_PLUS_REG,
                  0xDEF0,
                  "@st");
    tacc_asm_form(matcher,
                  "fxch",
                  "%dkind %dopcode %?reg",
                  INSTR_OP_PLUS_REG,
                  0xDFC8,
                  "@st");
    tacc_asm_form(matcher,
                  "fstp",
                  "%dkind %dopcode %?reg",
                  INSTR_OP_PLUS_REG,
                  0xDFD0,
                  "@st");
    tacc_asm_form(matcher,
                  "fucomip",
                  "%dkind %dopcode %?reg",
                  INSTR_OP_PLUS_REG,
                  0xDFE8,
                  "@st");
    tacc_asm_form(matcher,
                  "fucomip",
                  "%dkind %dopcode %dreg",
                  INSTR_OP_PLUS_REG,
                  0xDFE8,
                  1);
    tacc_asm_form(matcher,
                  "fcomip",
                  "%dkind %dopcode %dreg",
                  INSTR_OP_PLUS_REG,
                  0xDFF0,
                  1);

    tacc_target_asm_form_rm_reg_1(matcher, 0x0F10, 0, "movups", "@regxmm");
    tacc_target_asm_form_reg_rm_1(matcher, 0x0F11, 0, "movups", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F10, INSTRFLAG_66, "movupd", "@regxmm");
    tacc_target_asm_form_reg_rm_1(
        matcher, 0x0F11, INSTRFLAG_66, "movupd", "@regxmm");
    tacc_target_asm_form_rm_reg_1(matcher, 0x0F28, 0, "movaps", "@regxmm");
    tacc_target_asm_form_reg_rm_1(matcher, 0x0F29, 0, "movaps", "@regxmm");
    tacc_target_asm_form_rm_reg_1(matcher, 0x0F2F, 0, "comiss", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F2F, INSTRFLAG_66, "comisd", "@regxmm");
    tacc_target_asm_form_rm_reg_1(matcher, 0x0F2E, 0, "ucomiss", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F2E, INSTRFLAG_66, "ucomisd", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F10, INSTRFLAG_F3, "movss", "@regxmm");
    tacc_target_asm_form_reg_rm_1(
        matcher, 0x0F11, INSTRFLAG_F3, "movss", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F58, INSTRFLAG_F3, "addss", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F59, INSTRFLAG_F3, "mulss", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F5C, INSTRFLAG_F3, "subss", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F5E, INSTRFLAG_F3, "divss", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F10, INSTRFLAG_F2, "movsd", "@regxmm");
    tacc_target_asm_form_reg_rm_1(
        matcher, 0x0F11, INSTRFLAG_F2, "movsd", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F58, INSTRFLAG_F2, "addsd", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F59, INSTRFLAG_F2, "mulsd", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F5C, INSTRFLAG_F2, "subsd", "@regxmm");
    tacc_target_asm_form_rm_reg_1(
        matcher, 0x0F5E, INSTRFLAG_F2, "divsd", "@regxmm");
    tacc_target_asm_form_2(matcher,
                           "movslq",
                           "movsl",
                           "%dkind %dopcode %?rm, %?reg",
                           INSTR_MODRM | INSTRFLAG_REXW,
                           0x63,
                           "@reg32",
                           "@reg64");
    tacc_target_asm_form_2(matcher,
                           "movslq",
                           "movsl",
                           "%dkind %dopcode %?rm, %?reg",
                           INSTR_MODRM | INSTRFLAG_REXW,
                           0x63,
                           "@sib",
                           "@reg64");
}
