#include "target/asm.h"
#include "soft_u64.h"
#include "taas.h"

enum tacc_target_asm_op {
    ASMOP_ADRP,
    ASMOP_MOVIMM,
    ASMOP_ADDSUBIMM,
    ASMOP_BITWISE_SHREG,
    ASMOP_MEM_PAIR,
    ASMOP_MEM_LDST,
};

enum tacc_target_asm_memref_kind {
    MEMREF_PLAIN,
    MEMREF_POSTINDEX,
    MEMREF_PREINDEX,
};

struct tacc_asm_target *tacc_asm_target_new(void) {
    struct tacc_asm_target *target;

    target = tacc_malloc(sizeof(struct tacc_asm_target));
    target->at_comments = 0;
    target->hash_comments = 0;
    target->hash_comments_bol = 1;

    return target;
}

struct tacc_asm_symbol *
tacc_target_asm_parse_expr(struct tacc_file_iter *iter) {
    TACC_UNUSED(iter);
    return NULL;
}

static void tacc_target_asm_out32_le(struct tacc_asm_state *state,
                                     uint32_t val) {
    tacc_asm_out8(state, val & 0xFF);
    tacc_asm_out8(state, (val >> 8) & 0xFF);
    tacc_asm_out8(state, (val >> 16) & 0xFF);
    tacc_asm_out8(state, (val >> 24) & 0xFF);
}

void tacc_target_asm_output_8byte(struct tacc_asm_state *state,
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
    tacc_asm_emit_reloc_a(state, symbol, 0, 257 /* R_AARCH64_ABS64 */);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
}
void tacc_target_asm_output_4byte(struct tacc_asm_state *state,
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
    tacc_asm_emit_reloc_a(state, symbol, 0, 258 /* R_AARCH64_ABS32 */);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
    tacc_asm_out8(state, 0);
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

static uint32_t tacc_target_asm_stmt_get_reg(struct tacc_asm_statement *stmt,
                                             const char *name) {
    if (tacc_asm_stmt_is_sub(stmt, name)) {
        return tacc_asm_stmt_get_i32(tacc_asm_stmt_get_sub(stmt, name), "reg");
    }
    return tacc_asm_stmt_get_i32(stmt, name);
}

static uint32_t tacc_target_asm_stmt_get_imm(struct tacc_asm_statement *stmt,
                                             uint32_t width,
                                             uint32_t shift,
                                             tacc_bool is_signed) {
    struct tacc_asm_symbol *sym;
    uint32_t mask;
    uint32_t low;

    if (tacc_asm_stmt_is_sub(stmt, "imm")) {
        return tacc_target_asm_stmt_get_imm(
            tacc_asm_stmt_get_sub(stmt, "imm"), width, shift, is_signed);
    }

    if (tacc_asm_stmt_is_symbol(stmt, "imm")) {
        sym = tacc_asm_stmt_get_symbol(stmt, "imm");
        tacc_assert(
            ASSERT_DIAG, sym->name == NULL, "symbol not permitted here");
        tacc_assert(ASSERT_DIAG,
                    tacc_u64_is_sexted_32(sym->offset),
                    "immediate out of bounds");
        low = sym->offset->low;
    } else {
        low = tacc_asm_stmt_get_i32(stmt, "imm");
    }
    tacc_assert(ASSERT_DIAG,
                (low & (((uint32_t) 1 << shift) - 1)) == 0,
                "low bits of immediate set");

    mask = (((uint32_t) 1) << (shift + width)) - 1;
    if (is_signed) {
        tacc_assert(ASSERT_DIAG,
                    (low & ~mask) == 0 || (low & ~mask) == ~mask,
                    "immediate out of bounds");
    } else {
        tacc_assert(ASSERT_DIAG, low <= mask, "immediate out of bounds");
    }

    return (low >> shift) & mask;
}

static uint32_t tacc_target_asm_stmt_get_sh(struct tacc_asm_statement *stmt) {
    struct tacc_asm_statement *sub;
    uint32_t imm;

    sub = tacc_asm_stmt_get_sub(stmt, "sh");
    if (!tacc_asm_stmt_is_sub(sub, "imm")) {
        /* shift given as i32; from this we know it to be hardcode 0 */
        return 0;
    }
    imm = tacc_target_asm_stmt_get_imm(sub, 4, 0, 0);
    tacc_assert(ASSERT_DIAG, imm == 12, "invalid lsl immediate: %u", imm);
    return 1;
}

static void tacc_target_asm_movimm(struct tacc_asm_state *state,
                                   struct tacc_asm_statement *stmt) {
    uint32_t rd;
    uint32_t sf;
    uint32_t movk;
    uint32_t movz;
    uint32_t use_mov;
    struct tacc_asm_symbol *imm;

    rd = tacc_target_asm_stmt_get_reg(stmt, "rd");
    imm = tacc_asm_stmt_get_symbol(tacc_asm_stmt_get_sub(stmt, "imm"), "imm");
    sf = tacc_asm_stmt_get_i32(stmt, "sf") << 31;
    tacc_assert(
        ASSERT_DIAG, imm->name == NULL, "cannot use symbol with mov rd, #imm");

    movz = sf | (2 << 29) | (0x25 << 23) | rd;
    movk = movz | (3 << 29);
    use_mov = movz;

    if (sf == 0) {
        tacc_assert(ASSERT_DIAG,
                    tacc_u64_is_sexted_32(imm->offset),
                    "immediate out of range");
    } else if (imm->offset->high != 0) {
        if ((imm->offset->high >> 16) != 0) {
            tacc_target_asm_out32_le(
                state,
                use_mov | (((imm->offset->high >> 16) & 0xFFFF) << 5) |
                    (3 << 21));
            use_mov = movk;
        }
        if ((imm->offset->high & 0xFFFF) != 0) {
            tacc_target_asm_out32_le(
                state,
                use_mov | ((imm->offset->high & 0xFFFF) << 5) | (2 << 21));
            use_mov = movk;
        }
    }
    if ((imm->offset->low >> 16) != 0) {
        tacc_target_asm_out32_le(
            state,
            use_mov | (((imm->offset->low >> 16) & 0xFFFF) << 5) | (1 << 21));
        use_mov = movk;
    }
    if (((imm->offset->low & 0xFFFF) != 0) || use_mov == movz) {
        tacc_target_asm_out32_le(
            state, use_mov | ((imm->offset->low & 0xFFFF) << 5) | (0 << 21));
    }
}

void tacc_target_asm_process_statement(struct tacc_asm_statement *stmt,
                                       struct tacc_asm_state *state) {
    uint32_t kind;
    uint32_t op;
    struct tacc_asm_statement *memref;

    kind = tacc_asm_stmt_get_i32(stmt, "kind");
    switch ((enum tacc_target_asm_op) kind) {
    case ASMOP_ADDSUBIMM:
        tacc_target_asm_out32_le(
            state,
            (0x22 << 23) | (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) |
                (tacc_target_asm_stmt_get_imm(stmt, 12, 0, 0) << 10) |
                (tacc_target_asm_stmt_get_sh(stmt) << 22) |
                (tacc_asm_stmt_get_i32(stmt, "S") << 29) |
                (tacc_asm_stmt_get_i32(stmt, "sf") << 31));
        break;
    case ASMOP_BITWISE_SHREG:
        tacc_target_asm_out32_le(
            state,
            (0xA << 24) | (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) |
                (tacc_target_asm_stmt_get_imm(
                     tacc_asm_stmt_get_sub(stmt, "shift"),
                     5 + tacc_asm_stmt_get_i32(stmt, "sf"),
                     0,
                     0)
                 << 10) |
                (tacc_target_asm_stmt_get_reg(stmt, "rm") << 16) |
                (tacc_asm_stmt_get_i32(stmt, "N") << 21) |
                (tacc_asm_stmt_get_i32(tacc_asm_stmt_get_sub(stmt, "shift"),
                                       "shift")
                 << 22) |
                (tacc_asm_stmt_get_i32(stmt, "opc") << 29) |
                (tacc_asm_stmt_get_i32(stmt, "sf") << 31));
        break;
    case ASMOP_MEM_PAIR:
        memref = tacc_asm_stmt_get_sub(stmt, "mem");
        if (tacc_asm_stmt_get_i32(memref, "kind") == MEMREF_PLAIN) {
            op = 2;
        } else if (tacc_asm_stmt_get_i32(memref, "kind") == MEMREF_POSTINDEX) {
            op = 1;
        } else {
            op = 3;
        }
        tacc_target_asm_out32_le(
            state,
            (5 << 27) | (tacc_target_asm_stmt_get_reg(stmt, "rt")) |
                (tacc_target_asm_stmt_get_reg(memref, "rn") << 5) |
                (tacc_target_asm_stmt_get_reg(stmt, "rt2") << 10) |
                (tacc_target_asm_stmt_get_imm(
                     memref, 7, tacc_asm_stmt_get_i32(stmt, "immshift"), 1)
                 << 15) |
                (tacc_asm_stmt_get_i32(stmt, "L") << 22) | (op << 23) |
                (tacc_asm_stmt_get_i32(stmt, "VR") << 26) |
                (tacc_asm_stmt_get_i32(stmt, "opc") << 30));
        break;
    case ASMOP_MEM_LDST:
        memref = tacc_asm_stmt_get_sub(stmt, "mem");
        if (tacc_asm_stmt_get_i32(memref, "kind") == MEMREF_PLAIN) {
            op = (1 << 24) |
                 (tacc_target_asm_stmt_get_imm(
                      memref, 12, tacc_asm_stmt_get_i32(stmt, "size"), 0)
                  << 10);
        } else if (tacc_asm_stmt_get_i32(memref, "kind") == MEMREF_POSTINDEX) {
            op = (1 << 10) | tacc_target_asm_stmt_get_imm(memref, 9, 0, 1);
        } else {
            op = (3 << 10) | tacc_target_asm_stmt_get_imm(memref, 9, 0, 1);
        }
        tacc_target_asm_out32_le(
            state,
            (7 << 27) | (tacc_target_asm_stmt_get_reg(stmt, "rt")) |
                (tacc_target_asm_stmt_get_reg(memref, "rn") << 5) | op |
                (tacc_asm_stmt_get_i32(stmt, "opc") << 22) |
                (tacc_asm_stmt_get_i32(stmt, "VR") << 26) |
                (tacc_asm_stmt_get_i32(stmt, "size") << 30));
        break;
    case ASMOP_MOVIMM:
        tacc_target_asm_movimm(state, stmt);
        break;
    case ASMOP_ADRP:
        tacc_asm_emit_reloc_a(state,
                              tacc_asm_stmt_get_symbol(stmt, "imm"),
                              0,
                              275 /* R_AARCH64_ADR_PREL_PG_HI21 */);
        break;
    }
}

void tacc_target_asm_statement_part_free(
    struct tacc_target_asm_statement_part *part) {
    TACC_UNUSED(part);

    tacc_assert(ASSERT_TODO, 0, "asm statement part free");
}

void tacc_target_asm_match_action_free(
    struct tacc_target_asm_match_action *action) {
    TACC_UNUSED(action);

    tacc_assert(ASSERT_TODO, 0, "asm match action free");
}

#define MK_SP_REGS(n, str)                                   \
    tacc_asm_form(matcher, "@gpr", "x" str " %dreg", n);     \
    tacc_asm_form(matcher, "@gprsp", "x" str " %dreg", n);   \
    tacc_asm_form(matcher, "@gpr32", "w" str " %dreg", n);   \
    tacc_asm_form(matcher, "@gpr32sp", "w" str " %dreg", n); \
    tacc_asm_form(matcher, "@qreg", "q" str " %dreg", n);

void tacc_target_asm_init_matchers(struct tacc_asm_matcher *matcher) {
    MK_SP_REGS(0, "0");
    MK_SP_REGS(1, "1");
    MK_SP_REGS(2, "2");
    MK_SP_REGS(3, "3");
    MK_SP_REGS(4, "4");
    MK_SP_REGS(5, "5");
    MK_SP_REGS(6, "6");
    MK_SP_REGS(7, "7");
    MK_SP_REGS(8, "8");
    MK_SP_REGS(9, "9");
    MK_SP_REGS(10, "10");
    MK_SP_REGS(11, "11");
    MK_SP_REGS(12, "12");
    MK_SP_REGS(13, "13");
    MK_SP_REGS(14, "14");
    MK_SP_REGS(15, "15");
    MK_SP_REGS(16, "16");
    MK_SP_REGS(17, "17");
    MK_SP_REGS(18, "18");
    MK_SP_REGS(19, "19");
    MK_SP_REGS(20, "20");
    MK_SP_REGS(21, "21");
    MK_SP_REGS(22, "22");
    MK_SP_REGS(23, "23");
    MK_SP_REGS(24, "24");
    MK_SP_REGS(25, "25");
    MK_SP_REGS(26, "26");
    MK_SP_REGS(27, "27");
    MK_SP_REGS(28, "28");
    MK_SP_REGS(29, "29");
    MK_SP_REGS(30, "30");
    MK_SP_REGS(31, "31");
    tacc_asm_form(matcher, "@gpr", "fp %dreg", 29);
    tacc_asm_form(matcher, "@gprsp", "fp %dreg", 29);
    tacc_asm_form(matcher, "@gpr", "lr %dreg", 30);
    tacc_asm_form(matcher, "@gprsp", "lr %dreg", 30);
    tacc_asm_form(matcher, "@gpr", "xzr %dreg", 31);
    tacc_asm_form(matcher, "@gprsp", "sp %dreg", 31);
    tacc_asm_form(matcher, "@gpr32", "wzr %dreg", 31);
    tacc_asm_form(matcher, "@gpr32sp", "wsp %dreg", 31);

    tacc_asm_form(matcher, "@lsl12", ", lsl %?imm", "@armimm");
    tacc_asm_form(matcher, "@lsl12", ", LSL %?imm", "@armimm");
    tacc_asm_form(matcher, "@lsl12", "%dimm", 0);

    tacc_asm_form(matcher, "@lsl0", "%dshift %dimm", 0, 0);

    tacc_asm_form(matcher, "@armimm", "#%Eimm");
    tacc_asm_form(matcher, "@armimm", "%Eimm");

    tacc_asm_form(matcher,
                  "@memrefi",
                  "%dkind [%?rn, %?imm]!",
                  MEMREF_PREINDEX,
                  "@gprsp",
                  "@armimm");
    tacc_asm_form(matcher,
                  "@memrefi",
                  "%dkind [%?rn], %?imm",
                  MEMREF_POSTINDEX,
                  "@gprsp",
                  "@armimm");
    tacc_asm_form(
        matcher, "@memrefi", "%dkind [%?rn %dimm]", MEMREF_PLAIN, "@gprsp", 0);
    tacc_asm_form(matcher,
                  "@memrefi",
                  "%dkind [%?rn, %?imm]",
                  MEMREF_PLAIN,
                  "@gprsp",
                  "@armimm");

    tacc_asm_form(matcher,
                  "add",
                  "%dkind %dsf %dS %dop %?rd, %?rn, %?imm %?sh",
                  ASMOP_ADDSUBIMM,
                  1,
                  0,
                  0,
                  "@gprsp",
                  "@gprsp",
                  "@armimm",
                  "@lsl12");
    tacc_asm_form(matcher,
                  "add",
                  "%dkind %dsf %dS %dop %?rd, %?rn, %?imm %?sh",
                  ASMOP_ADDSUBIMM,
                  0,
                  0,
                  0,
                  "@gpr32sp",
                  "@gpr32sp",
                  "@armimm",
                  "@lsl12");
    tacc_asm_form(matcher,
                  "sub",
                  "%dkind %dsf %dS %dop %?rd, %?rn, %?imm %?sh",
                  ASMOP_ADDSUBIMM,
                  1,
                  0,
                  1,
                  "@gprsp",
                  "@gprsp",
                  "@armimm",
                  "@lsl12");
    tacc_asm_form(matcher,
                  "sub",
                  "%dkind %dsf %dS %dop %?rd, %?rn, %?imm %?sh",
                  ASMOP_ADDSUBIMM,
                  0,
                  0,
                  1,
                  "@gpr32sp",
                  "@gpr32sp",
                  "@armimm",
                  "@lsl12");
    tacc_asm_form(matcher,
                  "stp",
                  "%dkind %dopc %dL %dVR %dimmshift %?rt, %?rt2, %?mem",
                  ASMOP_MEM_PAIR,
                  2,
                  0,
                  0,
                  3,
                  "@gpr",
                  "@gpr",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "stp",
                  "%dkind %dopc %dL %dVR %dimmshift %?rt, %?rt2, %?mem",
                  ASMOP_MEM_PAIR,
                  0,
                  0,
                  0,
                  2,
                  "@gpr32",
                  "@gpr32",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "stp",
                  "%dkind %dopc %dL %dVR %dimmshift %?rt, %?rt2, %?mem",
                  ASMOP_MEM_PAIR,
                  2,
                  0,
                  1,
                  4,
                  "@qreg",
                  "@qreg",
                  "@memrefi");

    tacc_asm_form(matcher,
                  "str",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  3,
                  0,
                  0,
                  "@gpr",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "str",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  2,
                  0,
                  0,
                  "@gpr32",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "ldr",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  3,
                  0,
                  1,
                  "@gpr",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "ldr",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  2,
                  0,
                  1,
                  "@gpr32",
                  "@memrefi");

    tacc_asm_form(
        matcher, "adrp", "%dkind %?rd, %Eimm", ASMOP_ADRP, "@gpr" /* rd */);
    tacc_asm_form(matcher,
                  "mov",
                  "%dkind %dsf %dopc %?shift %dN %?rd, %drn %?rm",
                  ASMOP_BITWISE_SHREG,
                  1,       /* sf */
                  1,       /* opc */
                  "@lsl0", /* shift */
                  0,       /* N */
                  "@gpr",  /* rm */
                  31,      /* rn */
                  "@gpr" /* rd */);
    tacc_asm_form(matcher,
                  "mov",
                  "%dkind %dsf %dopc %?shift %dN %?rd, %drn %?rm",
                  ASMOP_BITWISE_SHREG,
                  0,        /* sf */
                  1,        /* opc */
                  "@lsl0",  /* shift */
                  0,        /* N */
                  "@gpr32", /* rm */
                  31,       /* rn */
                  "@gpr32" /* rd */);
    tacc_asm_form(matcher,
                  "mov",
                  "%dkind %dsf %dS %dop %?rd, %?rn %dimm %?sh",
                  ASMOP_ADDSUBIMM,
                  1,
                  0,
                  0,
                  "@gprsp",
                  "@gprsp",
                  0,
                  "@lsl0");
    tacc_asm_form(matcher,
                  "mov",
                  "%dkind %dsf %dS %dop %?rd, %?rn %dimm %?sh",
                  ASMOP_ADDSUBIMM,
                  0,
                  0,
                  0,
                  "@gpr32sp",
                  "@gpr32sp",
                  0,
                  "@lsl0");
    tacc_asm_form(matcher,
                  "mov",
                  "%dkind %dsf %?rd, %?imm",
                  ASMOP_MOVIMM,
                  1,
                  "@gpr" /* rd */,
                  "@armimm");
    tacc_asm_form(matcher,
                  "mov",
                  "%dkind %dsf %?rd, %?imm",
                  ASMOP_MOVIMM,
                  0,
                  "@gpr32" /* rd */,
                  "@armimm");
}
