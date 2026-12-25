#include "target/asm.h"
#include "soft_u64.h"
#include "taas.h"

enum tacc_target_asm_op {
    ASMOP_ADRP,
    ASMOP_B,
    ASMOP_BCC,
    ASMOP_BLR,
    ASMOP_MOVIMM,
    ASMOP_MOV16,
    ASMOP_ADDSUBIMM,
    ASMOP_ADDSUB_SHREG,
    ASMOP_BITWISE_SHREG,
    ASMOP_MEM_PAIR,
    ASMOP_MEM_LDST,
    ASMOP_CSINC,
    ASMOP_RET,
    ASMOP_BFX,
    ASMOP_MADDSUB,
    ASMOP_SHREG_V,
    ASMOP_DIV,
    ASMOP_FMOV,
    ASMOP_FOP,
};

enum tacc_target_asm_reloc_spec {
    RELOCSPEC_LO12 = 1,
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
    char *saved_src;
    enum tacc_target_asm_reloc_spec reloc;
    struct tacc_asm_symbol *sym;

    saved_src = iter->src;
    tacc_file_iter_eat_ws_no_newlines(iter);
    if (!tacc_file_iter_accept_ch(iter, ':')) {
        return NULL;
    }
    tacc_file_iter_eat_ws_no_newlines(iter);
    if (tacc_file_iter_accept_tok(iter, "lo12")) {
        reloc = RELOCSPEC_LO12;
    } else {
        iter->src = saved_src;
        return NULL;
    }
    tacc_file_iter_eat_ws_no_newlines(iter);
    if (!tacc_file_iter_accept_ch(iter, ':')) {
        iter->src = saved_src;
        return NULL;
    }
    sym = tacc_asm_match_expr(iter);
    if (sym == NULL) {
        iter->src = saved_src;
        return NULL;
    }
    sym->relocation_spec = reloc;

    return sym;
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

static uint32_t tacc_target_asm_stmt_get_imm(struct tacc_asm_statement *stmt) {
    struct tacc_asm_symbol *sym;
    uint32_t low;

    if (tacc_asm_stmt_is_sub(stmt, "imm")) {
        return tacc_target_asm_stmt_get_imm(tacc_asm_stmt_get_sub(stmt, "imm"));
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

    return low;
}

static uint32_t tacc_target_asm_check_imm_bounds(uint32_t imm,
                                                 uint32_t width,
                                                 uint32_t shift,
                                                 tacc_bool is_signed) {
    uint32_t mask;
    uint32_t inv_mask;

    tacc_assert(ASSERT_DIAG,
                (imm & (((uint32_t) 1 << shift) - 1)) == 0,
                "low bits of immediate set");

    mask = (((uint32_t) 1) << (shift + width)) - 1;
    if (is_signed) {
        inv_mask = ~mask;
        tacc_assert(ASSERT_DIAG,
                    ((imm & inv_mask) == 0) || ((imm & inv_mask) == inv_mask),
                    "immediate out of bounds");
    } else {
        tacc_assert(ASSERT_DIAG, imm <= mask, "immediate out of bounds");
    }

    return (imm >> shift) & mask;
}

static uint32_t tacc_target_asm_stmt_get_sh(struct tacc_asm_statement *stmt) {
    struct tacc_asm_statement *sub;
    uint32_t imm;

    sub = tacc_asm_stmt_get_sub(stmt, "sh");
    if (!tacc_asm_stmt_is_sub(sub, "imm")) {
        /* shift given as i32; from this we know it to be hardcoded 0 */
        return 0;
    }
    imm = tacc_target_asm_stmt_get_imm(sub);
    tacc_assert(
        ASSERT_DIAG, imm == 0 || imm == 12, "invalid lsl immediate: %u", imm);
    return imm == 12;
}

static uint32_t tacc_target_asm_stmt_get_hw(struct tacc_asm_statement *stmt,
                                            uint32_t sf) {
    struct tacc_asm_statement *sub;
    uint32_t imm;

    sub = tacc_asm_stmt_get_sub(stmt, "hw");
    if (!tacc_asm_stmt_is_sub(sub, "imm")) {
        /* shift given as i32; from this we know it to be hardcoded 0 */
        return 0;
    }
    imm = tacc_target_asm_stmt_get_imm(sub);
    switch (imm) {
    case 0:
        return 0;
    case 16:
        return 1;
    case 32:
        tacc_assert(ASSERT_DIAG, sf != 0, "lsl shift too large");
        return 2;
    case 48:
        tacc_assert(ASSERT_DIAG, sf != 0, "lsl shift too large");
        return 3;
    default:
        tacc_assert(ASSERT_DIAG, 0, "invalid shift for hw field");
        return 0;
    }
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

static uint32_t
tacc_target_asm_maybe_reloc_lo12(struct tacc_asm_state *state,
                                 struct tacc_asm_statement *stmt,
                                 uint32_t reloc) {
    struct tacc_asm_symbol *imm;

    if (tacc_asm_stmt_is_sub(stmt, "imm")) {
        return tacc_target_asm_maybe_reloc_lo12(
            state, tacc_asm_stmt_get_sub(stmt, "imm"), reloc);
    }
    if (!tacc_asm_stmt_is_symbol(stmt, "imm")) {
        return tacc_asm_stmt_get_i32(stmt, "imm");
    }
    imm = tacc_asm_stmt_get_symbol(stmt, "imm");
    if (imm->name == NULL) {
        tacc_assert(ASSERT_DIAG,
                    tacc_u64_is_sexted_32(imm->offset),
                    "immediate out of range");
        return imm->offset->low;
    }
    tacc_assert(ASSERT_DIAG,
                imm->relocation_spec == RELOCSPEC_LO12,
                "need lo12 relocation specifier");
    tacc_asm_emit_reloc_a(state, imm, 0, reloc);
    return 0;
}

static void tacc_target_asm_encode_bfm(struct tacc_asm_statement *stmt,
                                       struct tacc_asm_state *state,
                                       uint32_t immr,
                                       uint32_t imms) {
    uint32_t sf;

    sf = tacc_asm_stmt_get_i32(stmt, "sf");
    tacc_target_asm_out32_le(
        state,
        (sf << 31) | (tacc_asm_stmt_get_i32(stmt, "opc") << 29) | (0x26 << 23) |
            (sf << 22) | (imms << 10) | (immr << 16) |
            (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) |
            tacc_target_asm_stmt_get_reg(stmt, "rd"));
}

void tacc_target_asm_process_statement(struct tacc_asm_statement *stmt,
                                       struct tacc_asm_state *state) {
    uint32_t kind;
    uint32_t op;
    uint32_t imm;
    uint32_t imm2;
    struct tacc_asm_statement *memref;

    kind = tacc_asm_stmt_get_i32(stmt, "kind");
    switch ((enum tacc_target_asm_op) kind) {
    case ASMOP_ADDSUBIMM:
        imm = tacc_target_asm_maybe_reloc_lo12(
            state, stmt, 277 /* R_AARCH64_ADD_ABS_LO12_NC */);
        imm = tacc_target_asm_check_imm_bounds(imm, 12, 0, 0);
        tacc_target_asm_out32_le(
            state,
            (0x22 << 23) | (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) | (imm << 10) |
                (tacc_target_asm_stmt_get_sh(stmt) << 22) |
                (tacc_asm_stmt_get_i32(stmt, "S") << 29) |
                (tacc_asm_stmt_get_i32(stmt, "op") << 30) |
                (tacc_asm_stmt_get_i32(stmt, "sf") << 31));
        break;
    case ASMOP_BITWISE_SHREG:
        imm =
            tacc_target_asm_stmt_get_imm(tacc_asm_stmt_get_sub(stmt, "shift"));
        imm = tacc_target_asm_check_imm_bounds(
            imm, 5 + tacc_asm_stmt_get_i32(stmt, "sf"), 0, 0);
        tacc_target_asm_out32_le(
            state,
            (0xA << 24) | (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) | (imm << 10) |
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
        imm = tacc_target_asm_stmt_get_imm(memref);
        imm = tacc_target_asm_check_imm_bounds(
            imm, 7, tacc_asm_stmt_get_i32(stmt, "immshift"), 1);
        tacc_target_asm_out32_le(
            state,
            (5 << 27) | (tacc_target_asm_stmt_get_reg(stmt, "rt")) |
                (tacc_target_asm_stmt_get_reg(memref, "rn") << 5) |
                (tacc_target_asm_stmt_get_reg(stmt, "rt2") << 10) |
                (imm << 15) | (tacc_asm_stmt_get_i32(stmt, "L") << 22) |
                (op << 23) | (tacc_asm_stmt_get_i32(stmt, "VR") << 26) |
                (tacc_asm_stmt_get_i32(stmt, "opc") << 30));
        break;
    case ASMOP_MEM_LDST:
        memref = tacc_asm_stmt_get_sub(stmt, "mem");
        imm = tacc_target_asm_stmt_get_imm(memref);
        if (tacc_asm_stmt_get_i32(memref, "kind") == MEMREF_PLAIN) {
            if (tacc_asm_stmt_get_i32(stmt, "VR") != 0) {
                if ((tacc_asm_stmt_get_i32(stmt, "opc") & 2) != 0) {
                    /* q-sized register */
                    imm2 = 4;
                } else {
                    imm2 = tacc_asm_stmt_get_i32(stmt, "size");
                }
            } else {
                imm2 = tacc_asm_stmt_get_i32(stmt, "size");
            }
            if (((imm >> 31) != 0) ||
                ((imm & (((uint32_t) 1 << imm2) - 1)) != 0)) {
                /* let's use unscaled form instead */
                op = (tacc_target_asm_check_imm_bounds(imm, 9, 0, 1) << 12);
            } else {
                op = (1 << 24) |
                     (tacc_target_asm_check_imm_bounds(imm, 12, imm2, 0) << 10);
            }
        } else if (tacc_asm_stmt_get_i32(memref, "kind") == MEMREF_POSTINDEX) {
            op = (1 << 10) | tacc_target_asm_check_imm_bounds(imm, 9, 0, 1);
        } else {
            op = (3 << 10) | tacc_target_asm_check_imm_bounds(imm, 9, 0, 1);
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
        tacc_target_asm_out32_le(
            state,
            (4 << 26) | (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (((uint32_t) 1) << 31));
        break;
    case ASMOP_BLR:
        tacc_target_asm_out32_le(
            state,
            0xD63F0000 | (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5));
        break;
    case ASMOP_B:
        tacc_asm_emit_reloc_a(
            state,
            tacc_asm_stmt_get_symbol(tacc_asm_stmt_get_sub(stmt, "imm"), "imm"),
            0,
            282 /* R_AARCH64_JUMP26 */);
        tacc_target_asm_out32_le(state, 5 << 26);
        break;
    case ASMOP_MOV16:
        imm = tacc_target_asm_stmt_get_imm(stmt);
        imm = tacc_target_asm_check_imm_bounds(imm, 16, 0, 0);
        op = tacc_asm_stmt_get_i32(stmt, "sf");
        tacc_target_asm_out32_le(
            state,
            (op << 31) | (tacc_asm_stmt_get_i32(stmt, "opc") << 29) |
                (0x25 << 23) | (tacc_target_asm_stmt_get_hw(stmt, op) << 21) |
                tacc_target_asm_stmt_get_reg(stmt, "rd") | (imm << 5));
        break;
    case ASMOP_ADDSUB_SHREG:
        imm =
            tacc_target_asm_stmt_get_imm(tacc_asm_stmt_get_sub(stmt, "shift"));
        imm = tacc_target_asm_check_imm_bounds(
            imm, 5 + tacc_asm_stmt_get_i32(stmt, "sf"), 0, 0);
        tacc_target_asm_out32_le(
            state,
            (0xB << 24) | (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) | (imm << 10) |
                (tacc_target_asm_stmt_get_reg(stmt, "rm") << 16) |
                (tacc_asm_stmt_get_i32(tacc_asm_stmt_get_sub(stmt, "shift"),
                                       "shift")
                 << 22) |
                (tacc_asm_stmt_get_i32(stmt, "S") << 29) |
                (tacc_asm_stmt_get_i32(stmt, "op") << 30) |
                (tacc_asm_stmt_get_i32(stmt, "sf") << 31));
        break;
    case ASMOP_CSINC:
        tacc_target_asm_out32_le(
            state,
            (0xD4 << 21) | (1 << 10) |
                (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) |
                (tacc_asm_stmt_get_i32(tacc_asm_stmt_get_sub(stmt, "cond"),
                                       "cond")
                 << 12) |
                (tacc_target_asm_stmt_get_reg(stmt, "rm") << 16) |
                (tacc_asm_stmt_get_i32(stmt, "S") << 29) |
                (tacc_asm_stmt_get_i32(stmt, "op") << 30) |
                (tacc_asm_stmt_get_i32(stmt, "sf") << 31));
        break;
    case ASMOP_BCC:
        tacc_asm_emit_reloc_a(
            state,
            tacc_asm_stmt_get_symbol(tacc_asm_stmt_get_sub(stmt, "imm"), "imm"),
            0,
            280 /* R_AARCH64_CONDBR19 */);
        tacc_target_asm_out32_le(
            state, (0x54 << 24) | tacc_asm_stmt_get_i32(stmt, "cond"));
        break;
    case ASMOP_RET:
        tacc_target_asm_out32_le(
            state,
            0xD65F0000 | (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5));
        break;
    case ASMOP_BFX:
        imm = tacc_target_asm_stmt_get_imm(tacc_asm_stmt_get_sub(stmt, "lsb"));
        imm2 =
            tacc_target_asm_stmt_get_imm(tacc_asm_stmt_get_sub(stmt, "width"));
        tacc_target_asm_encode_bfm(stmt, state, imm, imm2 + imm - 1);
        break;
    case ASMOP_MADDSUB:
        tacc_target_asm_out32_le(
            state,
            (0x1B << 24) | (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) |
                (tacc_target_asm_stmt_get_reg(stmt, "ra") << 10) |
                (tacc_asm_stmt_get_i32(stmt, "o0") << 15) |
                (tacc_target_asm_stmt_get_reg(stmt, "rm") << 16) |
                (tacc_asm_stmt_get_i32(stmt, "sf") << 31));
        break;
    case ASMOP_SHREG_V:
        tacc_target_asm_out32_le(
            state,
            (0xD6 << 21) | (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) |
                (tacc_asm_stmt_get_i32(stmt, "op2") << 10) | (2 << 12) |
                (tacc_target_asm_stmt_get_reg(stmt, "rm") << 16) |
                (tacc_asm_stmt_get_i32(stmt, "sf") << 31));
        break;
    case ASMOP_DIV:
        tacc_target_asm_out32_le(
            state,
            (0xD6 << 21) | (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) |
                (tacc_asm_stmt_get_i32(stmt, "o1") << 10) | (1 << 11) |
                (tacc_target_asm_stmt_get_reg(stmt, "rm") << 16) |
                (tacc_asm_stmt_get_i32(stmt, "sf") << 31));
        break;
    case ASMOP_FMOV:
        tacc_target_asm_out32_le(
            state,
            (0x1E << 24) | (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) | (0x10 << 10) |
                (0x10 << 17) | (tacc_asm_stmt_get_i32(stmt, "ftype") << 22));
        break;
    case ASMOP_FOP:
        tacc_target_asm_out32_le(
            state,
            (0x1E << 24) | (tacc_target_asm_stmt_get_reg(stmt, "rd")) |
                (tacc_target_asm_stmt_get_reg(stmt, "rn") << 5) |
                (tacc_asm_stmt_get_i32(stmt, "op") << 10) |
                (tacc_target_asm_stmt_get_reg(stmt, "rm") << 16) | (1 << 21) |
                (tacc_asm_stmt_get_i32(stmt, "ftype") << 22));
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
    tacc_asm_form(matcher, "@qreg", "q" str " %dreg", n);    \
    tacc_asm_form(matcher, "@sreg", "s" str " %dreg", n);    \
    tacc_asm_form(matcher, "@dreg", "d" str " %dreg", n)

#define MK_COND(n, str)                                                    \
    tacc_asm_form(matcher, "@cond", str " %dcond", n);                     \
    tacc_asm_form(matcher, "@invcond", str " %dcond", n ^ 1);              \
    tacc_asm_form(                                                         \
        matcher, "b." str, "%dkind %dcond %?imm", ASMOP_BCC, n, "@armimm")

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

    MK_COND(0, "eq");
    MK_COND(1, "ne");
    MK_COND(2, "cs");
    MK_COND(2, "hs");
    MK_COND(3, "cc");
    MK_COND(3, "lo");
    MK_COND(4, "mi");
    MK_COND(5, "pl");
    MK_COND(6, "vs");
    MK_COND(7, "vc");
    MK_COND(8, "hi");
    MK_COND(9, "ls");
    MK_COND(10, "ge");
    MK_COND(11, "lt");
    MK_COND(12, "gt");
    MK_COND(13, "le");
    MK_COND(14, "al");
    MK_COND(15, "nv");

    tacc_asm_form(matcher, "@lsl_opt", ", lsl %?imm", "@armimm");
    tacc_asm_form(matcher, "@lsl_opt", ", LSL %?imm", "@armimm");
    tacc_asm_form(matcher, "@lsl_opt", "%dimm", 0);

    tacc_asm_form(matcher, "@sh_opt", "%dshift , lsl %?imm", 0, "@armimm");
    tacc_asm_form(matcher, "@sh_opt", "%dshift , LSL %?imm", 0, "@armimm");
    tacc_asm_form(matcher, "@sh_opt", "%dshift , lsr %?imm", 1, "@armimm");
    tacc_asm_form(matcher, "@sh_opt", "%dshift , LSR %?imm", 1, "@armimm");
    tacc_asm_form(matcher, "@sh_opt", "%dshift , asr %?imm", 2, "@armimm");
    tacc_asm_form(matcher, "@sh_opt", "%dshift , ASR %?imm", 2, "@armimm");
    tacc_asm_form(matcher, "@sh_opt", "%dshift %dimm", 0, 0);

    tacc_asm_form(matcher, "@shror_opt", "%dshift , lsl %?imm", 0, "@armimm");
    tacc_asm_form(matcher, "@shror_opt", "%dshift , LSL %?imm", 0, "@armimm");
    tacc_asm_form(matcher, "@shror_opt", "%dshift , lsr %?imm", 1, "@armimm");
    tacc_asm_form(matcher, "@shror_opt", "%dshift , LSR %?imm", 1, "@armimm");
    tacc_asm_form(matcher, "@shror_opt", "%dshift , asr %?imm", 2, "@armimm");
    tacc_asm_form(matcher, "@shror_opt", "%dshift , ASR %?imm", 2, "@armimm");
    tacc_asm_form(matcher, "@shror_opt", "%dshift , ror %?imm", 3, "@armimm");
    tacc_asm_form(matcher, "@shror_opt", "%dshift , ROR %?imm", 3, "@armimm");
    tacc_asm_form(matcher, "@shror_opt", "%dshift %dimm", 0, 0);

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
                  "%dkind %dsf %dS %dop %?rd, %?rn, %?rm %?shift",
                  ASMOP_ADDSUB_SHREG,
                  1,
                  0,
                  0,
                  "@gpr",
                  "@gpr",
                  "@gpr",
                  "@sh_opt");
    tacc_asm_form(matcher,
                  "add",
                  "%dkind %dsf %dS %dop %?rd, %?rn, %?rm %?shift",
                  ASMOP_ADDSUB_SHREG,
                  0,
                  0,
                  0,
                  "@gpr32",
                  "@gpr32",
                  "@gpr32",
                  "@sh_opt");
    tacc_asm_form(matcher,
                  "sub",
                  "%dkind %dsf %dS %dop %?rd, %?rn, %?rm %?shift",
                  ASMOP_ADDSUB_SHREG,
                  1,
                  0,
                  1,
                  "@gpr",
                  "@gpr",
                  "@gpr",
                  "@sh_opt");
    tacc_asm_form(matcher,
                  "sub",
                  "%dkind %dsf %dS %dop %?rd, %?rn, %?rm %?shift",
                  ASMOP_ADDSUB_SHREG,
                  0,
                  0,
                  1,
                  "@gpr32",
                  "@gpr32",
                  "@gpr32",
                  "@sh_opt");
    tacc_asm_form(matcher,
                  "cmp",
                  "%dkind %dsf %dS %dop %drd %?rn, %?rm %?shift",
                  ASMOP_ADDSUB_SHREG,
                  1,
                  1,
                  1,
                  31,
                  "@gpr",
                  "@gpr",
                  "@sh_opt");
    tacc_asm_form(matcher,
                  "cmp",
                  "%dkind %dsf %dS %dop %drd %?rn, %?rm %?shift",
                  ASMOP_ADDSUB_SHREG,
                  0,
                  1,
                  1,
                  31,
                  "@gpr32",
                  "@gpr32",
                  "@sh_opt");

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
                  "@lsl_opt");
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
                  "@lsl_opt");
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
                  "@lsl_opt");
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
                  "@lsl_opt");
    tacc_asm_form(matcher,
                  "cmp",
                  "%dkind %dsf %dS %dop %drd %?rn, %?imm %?sh",
                  ASMOP_ADDSUBIMM,
                  1,
                  1,
                  1,
                  31,
                  "@gprsp",
                  "@armimm",
                  "@lsl_opt");
    tacc_asm_form(matcher,
                  "cmp",
                  "%dkind %dsf %dS %dop %drd %?rn, %?imm %?sh",
                  ASMOP_ADDSUBIMM,
                  0,
                  1,
                  1,
                  31,
                  "@gpr32sp",
                  "@armimm",
                  "@lsl_opt");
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
                  "ldp",
                  "%dkind %dopc %dL %dVR %dimmshift %?rt, %?rt2, %?mem",
                  ASMOP_MEM_PAIR,
                  2,
                  1,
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
                  1,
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
                  "strh",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  1,
                  0,
                  0,
                  "@gpr32",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "strb",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  0,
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
    tacc_asm_form(matcher,
                  "ldrh",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  1,
                  0,
                  1,
                  "@gpr32",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "ldrsh",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  1,
                  0,
                  3,
                  "@gpr",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "ldrsh",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  1,
                  0,
                  2,
                  "@gpr32",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "ldrb",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  0,
                  0,
                  1,
                  "@gpr32",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "ldrsb",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  0,
                  0,
                  3,
                  "@gpr",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "ldrsb",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  0,
                  0,
                  2,
                  "@gpr32",
                  "@memrefi");

    tacc_asm_form(matcher,
                  "str",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  0,
                  1,
                  2,
                  "@qreg",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "ldr",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  0,
                  1,
                  3,
                  "@qreg",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "str",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  3,
                  1,
                  0,
                  "@dreg",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "ldr",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  3,
                  1,
                  1,
                  "@dreg",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "str",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  2,
                  1,
                  0,
                  "@sreg",
                  "@memrefi");
    tacc_asm_form(matcher,
                  "ldr",
                  "%dkind %dsize %dVR %dopc %?rt, %?mem",
                  ASMOP_MEM_LDST,
                  2,
                  1,
                  1,
                  "@sreg",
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

    tacc_asm_form(matcher, "blr", "%dkind %?rn", ASMOP_BLR, "@gpr");
    tacc_asm_form(matcher, "b", "%dkind %?imm", ASMOP_B, "@armimm");

    tacc_asm_form(matcher,
                  "movz",
                  "%dkind %dsf %dopc %?rd, %?imm %?hw",
                  ASMOP_MOV16,
                  1,
                  2,
                  "@gpr" /* rd */,
                  "@armimm",
                  "@lsl_opt");
    tacc_asm_form(matcher,
                  "movz",
                  "%dkind %dsf %dopc %?rd, %?imm %?hw",
                  ASMOP_MOV16,
                  0,
                  2,
                  "@gpr32" /* rd */,
                  "@armimm",
                  "@lsl_opt");
    tacc_asm_form(matcher,
                  "movk",
                  "%dkind %dsf %dopc %?rd, %?imm %?hw",
                  ASMOP_MOV16,
                  1,
                  3,
                  "@gpr" /* rd */,
                  "@armimm",
                  "@lsl_opt");
    tacc_asm_form(matcher,
                  "movk",
                  "%dkind %dsf %dopc %?rd, %?imm %?hw",
                  ASMOP_MOV16,
                  0,
                  3,
                  "@gpr32" /* rd */,
                  "@armimm",
                  "@lsl_opt");

    tacc_asm_form(matcher,
                  "cset",
                  "%dkind %dsf %dop %dS %drn %drm %?rd, %?cond",
                  ASMOP_CSINC,
                  1,
                  0,
                  0,
                  31,
                  31,
                  "@gpr",
                  "@invcond");
    tacc_asm_form(matcher,
                  "cset",
                  "%dkind %dsf %dop %dS %drn %drm %?rd, %?cond",
                  ASMOP_CSINC,
                  0,
                  0,
                  0,
                  31,
                  31,
                  "@gpr32",
                  "@invcond");

    tacc_asm_form(matcher,
                  "tst",
                  "%dkind %dsf %dopc %dN %?rn, %?rm %drd %?shift",
                  ASMOP_BITWISE_SHREG,
                  1,      /* sf */
                  3,      /* opc */
                  0,      /* N */
                  "@gpr", /* rn */
                  "@gpr", /* rm */
                  31,     /* rd */
                  "@shror_opt");
    tacc_asm_form(matcher,
                  "tst",
                  "%dkind %dsf %dopc %dN %?rn, %?rm %drd %?shift",
                  ASMOP_BITWISE_SHREG,
                  0,        /* sf */
                  3,        /* opc */
                  0,        /* N */
                  "@gpr32", /* rn */
                  "@gpr32", /* rm */
                  31,       /* rd */
                  "@shror_opt");
    tacc_asm_form(matcher,
                  "eor",
                  "%dkind %dsf %dopc %dN %?rd, %?rn, %?rm %?shift",
                  ASMOP_BITWISE_SHREG,
                  1,      /* sf */
                  2,      /* opc */
                  0,      /* N */
                  "@gpr", /* rd */
                  "@gpr", /* rn */
                  "@gpr", /* rm */
                  "@shror_opt");
    tacc_asm_form(matcher,
                  "eor",
                  "%dkind %dsf %dopc %dN %?rd, %?rn, %?rm %?shift",
                  ASMOP_BITWISE_SHREG,
                  0,        /* sf */
                  2,        /* opc */
                  0,        /* N */
                  "@gpr32", /* rd */
                  "@gpr32", /* rn */
                  "@gpr32", /* rm */
                  "@shror_opt");
    tacc_asm_form(matcher,
                  "and",
                  "%dkind %dsf %dopc %dN %?rd, %?rn, %?rm %?shift",
                  ASMOP_BITWISE_SHREG,
                  1,      /* sf */
                  0,      /* opc */
                  0,      /* N */
                  "@gpr", /* rd */
                  "@gpr", /* rn */
                  "@gpr", /* rm */
                  "@shror_opt");
    tacc_asm_form(matcher,
                  "and",
                  "%dkind %dsf %dopc %dN %?rd, %?rn, %?rm %?shift",
                  ASMOP_BITWISE_SHREG,
                  0,        /* sf */
                  0,        /* opc */
                  0,        /* N */
                  "@gpr32", /* rd */
                  "@gpr32", /* rn */
                  "@gpr32", /* rm */
                  "@shror_opt");
    tacc_asm_form(matcher,
                  "orr",
                  "%dkind %dsf %dopc %dN %?rd, %?rn, %?rm %?shift",
                  ASMOP_BITWISE_SHREG,
                  1,      /* sf */
                  1,      /* opc */
                  0,      /* N */
                  "@gpr", /* rd */
                  "@gpr", /* rn */
                  "@gpr", /* rm */
                  "@shror_opt");
    tacc_asm_form(matcher,
                  "orr",
                  "%dkind %dsf %dopc %dN %?rd, %?rn, %?rm %?shift",
                  ASMOP_BITWISE_SHREG,
                  0,        /* sf */
                  1,        /* opc */
                  0,        /* N */
                  "@gpr32", /* rd */
                  "@gpr32", /* rn */
                  "@gpr32", /* rm */
                  "@shror_opt");

    tacc_asm_form(matcher, "ret", "%dkind %?rn", ASMOP_RET, "@gpr");
    tacc_asm_form(matcher, "ret", "%dkind %drn", ASMOP_RET, 30);

    tacc_asm_form(matcher,
                  "sbfx",
                  "%dkind %dsf %dopc %?rd, %?rn, %?lsb, %?width",
                  ASMOP_BFX,
                  1,
                  0,
                  "@gpr",
                  "@gpr",
                  "@armimm",
                  "@armimm");
    tacc_asm_form(matcher,
                  "sbfx",
                  "%dkind %dsf %dopc %?rd, %?rn, %?lsb, %?width",
                  ASMOP_BFX,
                  0,
                  0,
                  "@gpr32",
                  "@gpr32",
                  "@armimm",
                  "@armimm");
    tacc_asm_form(matcher,
                  "ubfx",
                  "%dkind %dsf %dopc %?rd, %?rn, %?lsb, %?width",
                  ASMOP_BFX,
                  1,
                  2,
                  "@gpr",
                  "@gpr",
                  "@armimm",
                  "@armimm");
    tacc_asm_form(matcher,
                  "ubfx",
                  "%dkind %dsf %dopc %?rd, %?rn, %?lsb, %?width",
                  ASMOP_BFX,
                  0,
                  2,
                  "@gpr32",
                  "@gpr32",
                  "@armimm",
                  "@armimm");

    tacc_asm_form(matcher,
                  "mul",
                  "%dkind %dsf %dra %do0 %?rd, %?rn, %?rm",
                  ASMOP_MADDSUB,
                  1,
                  31,
                  0,
                  "@gpr",
                  "@gpr",
                  "@gpr");
    tacc_asm_form(matcher,
                  "mul",
                  "%dkind %dsf %dra %do0 %?rd, %?rn, %?rm",
                  ASMOP_MADDSUB,
                  0,
                  31,
                  0,
                  "@gpr32",
                  "@gpr32",
                  "@gpr32");
    tacc_asm_form(matcher,
                  "msub",
                  "%dkind %dsf %do0 %?rd, %?rn, %?rm, %?ra",
                  ASMOP_MADDSUB,
                  1,
                  1,
                  "@gpr",
                  "@gpr",
                  "@gpr",
                  "@gpr");
    tacc_asm_form(matcher,
                  "msub",
                  "%dkind %dsf %do0 %?rd, %?rn, %?rm, %?ra",
                  ASMOP_MADDSUB,
                  0,
                  1,
                  "@gpr32",
                  "@gpr32",
                  "@gpr32",
                  "@gpr32");

    tacc_asm_form(matcher,
                  "lsl",
                  "%dkind %dsf %dop2 %?rd, %?rn, %?rm",
                  ASMOP_SHREG_V,
                  1,
                  0,
                  "@gpr",
                  "@gpr",
                  "@gpr");
    tacc_asm_form(matcher,
                  "lsl",
                  "%dkind %dsf %dop2 %?rd, %?rn, %?rm",
                  ASMOP_SHREG_V,
                  0,
                  0,
                  "@gpr32",
                  "@gpr32",
                  "@gpr32");
    tacc_asm_form(matcher,
                  "lsr",
                  "%dkind %dsf %dop2 %?rd, %?rn, %?rm",
                  ASMOP_SHREG_V,
                  1,
                  1,
                  "@gpr",
                  "@gpr",
                  "@gpr");
    tacc_asm_form(matcher,
                  "lsr",
                  "%dkind %dsf %dop2 %?rd, %?rn, %?rm",
                  ASMOP_SHREG_V,
                  0,
                  1,
                  "@gpr32",
                  "@gpr32",
                  "@gpr32");
    tacc_asm_form(matcher,
                  "asr",
                  "%dkind %dsf %dop2 %?rd, %?rn, %?rm",
                  ASMOP_SHREG_V,
                  1,
                  2,
                  "@gpr",
                  "@gpr",
                  "@gpr");
    tacc_asm_form(matcher,
                  "asr",
                  "%dkind %dsf %dop2 %?rd, %?rn, %?rm",
                  ASMOP_SHREG_V,
                  0,
                  2,
                  "@gpr32",
                  "@gpr32",
                  "@gpr32");

    tacc_asm_form(matcher,
                  "sdiv",
                  "%dkind %dsf %do1 %?rd, %?rn, %?rm",
                  ASMOP_DIV,
                  1,
                  1,
                  "@gpr",
                  "@gpr",
                  "@gpr");
    tacc_asm_form(matcher,
                  "sdiv",
                  "%dkind %dsf %do1 %?rd, %?rn, %?rm",
                  ASMOP_DIV,
                  0,
                  1,
                  "@gpr32",
                  "@gpr32",
                  "@gpr32");
    tacc_asm_form(matcher,
                  "udiv",
                  "%dkind %dsf %do1 %?rd, %?rn, %?rm",
                  ASMOP_DIV,
                  1,
                  0,
                  "@gpr",
                  "@gpr",
                  "@gpr");
    tacc_asm_form(matcher,
                  "udiv",
                  "%dkind %dsf %do1 %?rd, %?rn, %?rm",
                  ASMOP_DIV,
                  0,
                  0,
                  "@gpr32",
                  "@gpr32",
                  "@gpr32");

    tacc_asm_form(matcher,
                  "fmov",
                  "%dkind %dftype %?rd, %?rn",
                  ASMOP_FMOV,
                  1,
                  "@dreg",
                  "@dreg");
    tacc_asm_form(matcher,
                  "fmov",
                  "%dkind %dftype %?rd, %?rn",
                  ASMOP_FMOV,
                  0,
                  "@sreg",
                  "@sreg");
    tacc_asm_form(matcher,
                  "fadd",
                  "%dkind %dop %dftype %?rd, %?rn, %?rm",
                  ASMOP_FOP,
                  0xA,
                  1,
                  "@dreg",
                  "@dreg",
                  "@dreg");
    tacc_asm_form(matcher,
                  "fadd",
                  "%dkind %dop %dftype %?rd, %?rn, %?rm",
                  ASMOP_FOP,
                  0xA,
                  0,
                  "@sreg",
                  "@sreg",
                  "@sreg");
    tacc_asm_form(matcher,
                  "fsub",
                  "%dkind %dop %dftype %?rd, %?rn, %?rm",
                  ASMOP_FOP,
                  0xE,
                  1,
                  "@dreg",
                  "@dreg",
                  "@dreg");
    tacc_asm_form(matcher,
                  "fsub",
                  "%dkind %dop %dftype %?rd, %?rn, %?rm",
                  ASMOP_FOP,
                  0xE,
                  0,
                  "@sreg",
                  "@sreg",
                  "@sreg");
    tacc_asm_form(matcher,
                  "fmul",
                  "%dkind %dop %dftype %?rd, %?rn, %?rm",
                  ASMOP_FOP,
                  0x2,
                  1,
                  "@dreg",
                  "@dreg",
                  "@dreg");
    tacc_asm_form(matcher,
                  "fmul",
                  "%dkind %dop %dftype %?rd, %?rn, %?rm",
                  ASMOP_FOP,
                  0x2,
                  0,
                  "@sreg",
                  "@sreg",
                  "@sreg");
    tacc_asm_form(matcher,
                  "fdiv",
                  "%dkind %dop %dftype %?rd, %?rn, %?rm",
                  ASMOP_FOP,
                  0x6,
                  1,
                  "@dreg",
                  "@dreg",
                  "@dreg");
    tacc_asm_form(matcher,
                  "fdiv",
                  "%dkind %dop %dftype %?rd, %?rn, %?rm",
                  ASMOP_FOP,
                  0x6,
                  0,
                  "@sreg",
                  "@sreg",
                  "@sreg");
    tacc_asm_form(matcher,
                  "fcmp",
                  "%dkind %dop %dftype %drd %?rn, %?rm",
                  ASMOP_FOP,
                  0x8,
                  1,
                  0,
                  "@dreg",
                  "@dreg");
    tacc_asm_form(matcher,
                  "fcmp",
                  "%dkind %dop %dftype %drd %?rn, %?rm",
                  ASMOP_FOP,
                  0x8,
                  0,
                  0,
                  "@sreg",
                  "@sreg");
}
