#include "target/asm.h"
#include "file_iter.h"
#include "soft_u64.h"
#include "taas.h"

struct tacc_asm_target *tacc_asm_target_new(void) {
    struct tacc_asm_target *target;

    target = tacc_malloc(sizeof(struct tacc_asm_target));
    target->at_comments = 0;
    target->hash_comments = 1;
    target->hash_comments_bol = 1;

    return target;
}

enum tacc_target_asm_reloc_spec {
    RELOCSPEC_LO = 1,
    RELOCSPEC_HI = 2,
};

struct tacc_asm_symbol *
tacc_target_asm_parse_expr(struct tacc_file_iter *iter) {
    char *saved_src;
    enum tacc_target_asm_reloc_spec reloc;
    struct tacc_asm_symbol *sym;

    saved_src = iter->src;
    if (!tacc_file_iter_accept_ch(iter, '%')) {
        return NULL;
    }
    tacc_file_iter_eat_ws_no_newlines(iter);
    if (tacc_file_iter_accept_tok(iter, "lo")) {
        reloc = RELOCSPEC_LO;
    } else if (tacc_file_iter_accept_tok(iter, "hi")) {
        reloc = RELOCSPEC_HI;
    } else {
        iter->src = saved_src;
        return NULL;
    }
    tacc_file_iter_eat_ws_no_newlines(iter);
    if (!tacc_file_iter_accept_ch(iter, '(')) {
        iter->src = saved_src;
        return NULL;
    }
    sym = tacc_asm_match_expr(iter);
    if (sym == NULL) {
        iter->src = saved_src;
        return NULL;
    }
    tacc_file_iter_eat_ws_no_newlines(iter);
    if (!tacc_file_iter_accept_ch(iter, ')')) {
        iter->src = saved_src;
        return NULL;
    }
    sym->relocation_spec = reloc;

    return sym;
}

#define RISCV_OP(opcode, funct3) ((opcode) | ((funct3) << 12))
#define RISCV_FUNCT7(funct7) (((uint32_t) funct7) << 25)

enum tacc_target_asm_encoding {
    RISCVENC_S,
    RISCVENC_R,
    RISCVENC_I,
    RISCVENC_U,
    RISCVENC_J,
    RISCVENC_B,

    RISCVENC_PSEUDO_LI,
    RISCVENC_PSEUDO_LA,
    RISCVENC_PSEUDO_FMV,
};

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
    tacc_asm_emit_reloc_a(state, symbol, 0, 2 /* R_RISCV_64 */);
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
        return;
    }
    tacc_asm_emit_reloc_a(state, symbol, 0, 1 /* R_RISCV_32 */);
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

static uint32_t
tacc_target_asm_stmt_get_smallimm(struct tacc_asm_state *state,
                                  struct tacc_asm_statement *stmt,
                                  const char *name,
                                  tacc_bool is_s) {
    struct tacc_asm_symbol *sym;
    uint32_t checked_imm;

    if (!tacc_asm_stmt_is_symbol(stmt, name)) {
        return tacc_asm_stmt_get_i32(stmt, name);
    }
    sym = tacc_asm_stmt_get_symbol(stmt, name);
    if (sym->name != NULL) {
        tacc_assert(ASSERT_DIAG,
                    sym->relocation_spec != 0,
                    "12-bit immediate requires relocation specifier");
        tacc_assert(ASSERT_DIAG,
                    sym->relocation_spec == RELOCSPEC_LO,
                    "bad relocation specifier");
        if (is_s) {
            tacc_asm_emit_reloc_a(state, sym, 0, 28 /* R_RISCV_LO12_S */);
        } else {
            tacc_asm_emit_reloc_a(state, sym, 0, 27 /* R_RISCV_LO12_I */);
        }
        return 0;
    }
    tacc_assert(ASSERT_DIAG,
                tacc_u64_is_sexted_32(sym->offset),
                "immediate out of range");
    if (sym->offset->low >= 4096) {
        checked_imm = sym->offset->low + 4096;
        tacc_assert(ASSERT_DIAG, checked_imm < 4096, "immediate out of range");
    }
    return sym->offset->low;
}

static void tacc_target_asm_encode_s(struct tacc_asm_statement *stmt,
                                     struct tacc_asm_state *state) {
    uint32_t opcode;
    uint32_t rs1;
    uint32_t rs2;
    uint32_t encoded;
    uint32_t imm;

    opcode = tacc_asm_stmt_get_i32(stmt, "op");
    rs2 = tacc_target_asm_stmt_get_reg(stmt, "rs2");
    imm = tacc_target_asm_stmt_get_smallimm(state, stmt, "imm", 1);
    rs1 = tacc_target_asm_stmt_get_reg(stmt, "rs1");

    encoded = opcode;
    encoded = encoded | ((imm & 0x1F) << 7);
    encoded = encoded | (rs1 << 15);
    encoded = encoded | (rs2 << 20);
    encoded = encoded | ((imm >> 5) << 25);

    tacc_target_asm_out32_le(state, encoded);
}

static void tacc_target_asm_encode_i(struct tacc_asm_statement *stmt,
                                     struct tacc_asm_state *state) {
    uint32_t opcode;
    uint32_t rs1;
    uint32_t rd;
    uint32_t encoded;
    uint32_t imm;

    opcode = tacc_asm_stmt_get_i32(stmt, "op");
    rd = tacc_target_asm_stmt_get_reg(stmt, "rd");
    imm = tacc_target_asm_stmt_get_smallimm(state, stmt, "imm", 0);
    rs1 = tacc_target_asm_stmt_get_reg(stmt, "rs1");

    encoded = opcode;
    encoded = encoded | (rs1 << 15);
    encoded = encoded | (rd << 7);
    encoded = encoded | (imm << 20);

    tacc_target_asm_out32_le(state, encoded);
}

static void tacc_target_asm_encode_u(struct tacc_asm_statement *stmt,
                                     struct tacc_asm_state *state) {
    uint32_t opcode;
    uint32_t rd;
    uint32_t encoded;
    struct tacc_asm_symbol *imm;

    opcode = tacc_asm_stmt_get_i32(stmt, "op");
    rd = tacc_target_asm_stmt_get_reg(stmt, "rd");
    imm = tacc_asm_stmt_get_symbol(stmt, "imm");

    encoded = opcode;
    encoded = encoded | (rd << 7);
    encoded = encoded | (imm->offset->high << 20);

    if (imm->relocation_spec != 0) {
        tacc_assert(
            ASSERT_DIAG,
            imm->relocation_spec == RELOCSPEC_HI,
            "bad relocation specifier on U-mode instruction (perhaps TODO?)");
        tacc_asm_emit_reloc_a(state, imm, 0, 26 /* R_RISCV_HI20 */);
    } else {
        tacc_assert(
            ASSERT_DIAG,
            imm->name == NULL,
            "cannot use symbol on U-mode instruction without relocatino specifier");
    }

    tacc_target_asm_out32_le(state, encoded);
}

static void tacc_target_asm_encode_j(struct tacc_asm_statement *stmt,
                                     struct tacc_asm_state *state) {
    uint32_t opcode;
    uint32_t rd;
    uint32_t encoded;
    struct tacc_asm_symbol *imm;

    opcode = tacc_asm_stmt_get_i32(stmt, "op");
    rd = tacc_target_asm_stmt_get_reg(stmt, "rd");
    imm = tacc_asm_stmt_get_symbol(stmt, "imm");

    encoded = opcode;
    encoded = encoded | (rd << 7);

    tacc_assert(ASSERT_DIAG,
                imm->relocation_spec == 0 && imm->name != NULL,
                "need symbol expression for J encoding");

    tacc_asm_emit_reloc_a(state, imm, 0, 17 /* R_RISCV_JAL */);
    tacc_target_asm_out32_le(state, encoded);
}

static void tacc_target_asm_encode_b(struct tacc_asm_statement *stmt,
                                     struct tacc_asm_state *state) {
    uint32_t opcode;
    uint32_t rs1;
    uint32_t rs2;
    uint32_t encoded;
    struct tacc_asm_symbol *imm;

    opcode = tacc_asm_stmt_get_i32(stmt, "op");
    rs1 = tacc_target_asm_stmt_get_reg(stmt, "rs1");
    rs2 = tacc_target_asm_stmt_get_reg(stmt, "rs2");
    imm = tacc_asm_stmt_get_symbol(stmt, "imm");

    /*
     * Tather than emitting the requested B instruction, unrelax into b<!cc> +8;
     * j <imm>. This avoids going out of range for longer jumps (> +/-4k).
     */

    /* flip condition */
    encoded = opcode ^ (1 << 12);
    encoded = encoded | (rs1 << 15);
    encoded = encoded | (rs2 << 20);
    /* b +8 */
    encoded = encoded | (8 << 7);
    tacc_target_asm_out32_le(state, encoded);

    tacc_assert(ASSERT_DIAG,
                imm->relocation_spec == 0 && imm->name != NULL,
                "need symbol expression for B encoding");
    encoded = 0x6F /* jal x0, ... */;
    tacc_asm_emit_reloc_a(state, imm, 0, 17 /* R_RISCV_JAL */);
    tacc_target_asm_out32_le(state, encoded);
}

static void tacc_target_asm_encode_r(struct tacc_asm_statement *stmt,
                                     struct tacc_asm_state *state) {
    uint32_t opcode;
    uint32_t rs1;
    uint32_t rs2;
    uint32_t rd;
    uint32_t encoded;

    opcode = tacc_asm_stmt_get_i32(stmt, "op");
    rd = tacc_target_asm_stmt_get_reg(stmt, "rd");
    rs1 = tacc_target_asm_stmt_get_reg(stmt, "rs1");
    rs2 = tacc_target_asm_stmt_get_reg(stmt, "rs2");

    encoded = opcode;
    encoded = encoded | (rs1 << 15);
    encoded = encoded | (rs2 << 20);
    encoded = encoded | (rd << 7);

    tacc_target_asm_out32_le(state, encoded);
}

static void tacc_target_asm_encode_pseudo_fmv(struct tacc_asm_statement *stmt,
                                              struct tacc_asm_state *state) {
    uint32_t opcode;
    uint32_t rs1;
    uint32_t rs2;
    uint32_t rd;
    uint32_t encoded;

    opcode = tacc_asm_stmt_get_i32(stmt, "op");
    rd = tacc_target_asm_stmt_get_reg(stmt, "rd");
    rs1 = tacc_target_asm_stmt_get_reg(stmt, "rs1");
    rs2 = rs1;

    encoded = opcode;
    encoded = encoded | (rs1 << 15);
    encoded = encoded | (rs2 << 20);
    encoded = encoded | (rd << 7);

    tacc_target_asm_out32_le(state, encoded);
}

static void tacc_target_asm_encode_pseudo_la(struct tacc_asm_statement *stmt,
                                             struct tacc_asm_state *state) {
    struct tacc_asm_symbol *imm;
    uint32_t rd;

    rd = tacc_target_asm_stmt_get_reg(stmt, "rd");
    imm = tacc_asm_stmt_get_symbol(stmt, "imm");

    tacc_assert(
        ASSERT_DIAG, imm->name != NULL, "la cannot take non-address operand");
    tacc_assert(ASSERT_DIAG,
                imm->relocation_spec == 0,
                "la cannot take non-address operand");

    /* lui rd, %hi(sym) */
    tacc_asm_emit_reloc_a(state, imm, 0, 26 /* R_RISCV_HI20 */);
    tacc_target_asm_out32_le(state, 0x37 | (rd << 7));

    /* addi rd, rd, %lo(sym) */
    tacc_asm_emit_reloc_a(state, imm, 0, 27 /* R_RISCV_LO12_I */);
    tacc_target_asm_out32_le(state, RISCV_OP(0x13, 0) | (rd << 7) | (rd << 15));
}

static void tacc_target_asm_encode_pseudo_li(struct tacc_asm_statement *stmt,
                                             struct tacc_asm_state *state) {
    uint32_t low;
    uint32_t checked_imm;
    struct tacc_asm_symbol *imm;
    struct tacc_u64 imm_frag;
    uint32_t rd;
    int i;

    rd = tacc_target_asm_stmt_get_reg(stmt, "rd");
    imm = tacc_asm_stmt_get_symbol(stmt, "imm");

    tacc_assert(
        ASSERT_DIAG, imm->name == NULL, "li cannot take address operand");
    low = imm->offset->low;
    if (tacc_u64_is_sexted_32(imm->offset)) {
        checked_imm = low + 2048;
        if (low <= 2047 || checked_imm <= 2047) {
            /* addi rd, zero, low */
            tacc_target_asm_out32_le(
                state, RISCV_OP(0x13, 0) | (rd << 7) | (low << 20));
            return;
        }
        /* lui rd, %hi(low) */
        tacc_target_asm_out32_le(
            state, 0x37 | (rd << 7) | (((low + 0x800) >> 12) << 12));
        /* addi rd, rd, %lo(low) */
        tacc_target_asm_out32_le(
            state, RISCV_OP(0x13, 0) | (rd << 7) | (rd << 15) | (low << 20));
        return;
    }

    /* li rd, 0 */
    tacc_target_asm_out32_le(state, RISCV_OP(0x13, 0) | (rd << 7));
    for (i = 0; i < 8; i = i + 1) {
        tacc_u64_rsh_n(&imm_frag, imm->offset, (56 - i * 8));
        /* slli rd, rd, 8 */
        tacc_target_asm_out32_le(
            state, RISCV_OP(0x13, 1) | (rd << 7) | (rd << 15) | (8 << 20));
        /* addi rd, rd, low & 0xFF */
        tacc_target_asm_out32_le(state,
                                 RISCV_OP(0x13, 0) | (rd << 7) | (rd << 15) |
                                     ((imm_frag.low & 0xFF) << 20));
    }
}

void tacc_target_asm_process_statement(struct tacc_asm_statement *stmt,
                                       struct tacc_asm_state *state) {
    uint32_t kind;

    kind = tacc_asm_stmt_get_i32(stmt, "kind");
    switch ((enum tacc_target_asm_encoding) kind) {
    case RISCVENC_S:
        tacc_target_asm_encode_s(stmt, state);
        break;
    case RISCVENC_I:
        tacc_target_asm_encode_i(stmt, state);
        break;
    case RISCVENC_R:
        tacc_target_asm_encode_r(stmt, state);
        break;
    case RISCVENC_U:
        tacc_target_asm_encode_u(stmt, state);
        break;
    case RISCVENC_J:
        tacc_target_asm_encode_j(stmt, state);
        break;
    case RISCVENC_B:
        tacc_target_asm_encode_b(stmt, state);
        break;
    case RISCVENC_PSEUDO_LI:
        tacc_target_asm_encode_pseudo_li(stmt, state);
        break;
    case RISCVENC_PSEUDO_LA:
        tacc_target_asm_encode_pseudo_la(stmt, state);
        break;
    case RISCVENC_PSEUDO_FMV:
        tacc_target_asm_encode_pseudo_fmv(stmt, state);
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
}

static void tacc_target_asm_init_regs(struct tacc_asm_matcher *matcher,
                                      char *name_n,
                                      char *name_alias,
                                      int i) {
    tacc_asm_form(matcher, "@reg", "%s %dreg", name_n, i);
    tacc_asm_form(matcher, "@reg", "%s %dreg", name_alias, i);
}
static void tacc_target_asm_init_float_regs(struct tacc_asm_matcher *matcher,
                                            char *name_n,
                                            char *name_alias,
                                            int i) {
    tacc_asm_form(matcher, "@freg", "%s %dreg", name_n, i);
    tacc_asm_form(matcher, "@freg", "%s %dreg", name_alias, i);
}

void tacc_target_asm_init_matchers(struct tacc_asm_matcher *matcher) {
    tacc_target_asm_init_regs(matcher, "x0", "zero", 0);
    tacc_target_asm_init_regs(matcher, "x1", "ra", 1);
    tacc_target_asm_init_regs(matcher, "x2", "sp", 2);
    tacc_target_asm_init_regs(matcher, "x3", "gp", 3);
    tacc_target_asm_init_regs(matcher, "x4", "tp", 4);
    tacc_target_asm_init_regs(matcher, "x5", "t0", 5);
    tacc_target_asm_init_regs(matcher, "x6", "t1", 6);
    tacc_target_asm_init_regs(matcher, "x7", "t2", 7);
    tacc_target_asm_init_regs(matcher, "x8", "s0", 8);
    tacc_target_asm_init_regs(matcher, "x9", "s1", 9);
    tacc_target_asm_init_regs(matcher, "x10", "a0", 10);
    tacc_target_asm_init_regs(matcher, "x11", "a1", 11);
    tacc_target_asm_init_regs(matcher, "x12", "a2", 12);
    tacc_target_asm_init_regs(matcher, "x13", "a3", 13);
    tacc_target_asm_init_regs(matcher, "x14", "a4", 14);
    tacc_target_asm_init_regs(matcher, "x15", "a5", 15);
    tacc_target_asm_init_regs(matcher, "x16", "a6", 16);
    tacc_target_asm_init_regs(matcher, "x17", "a7", 17);
    tacc_target_asm_init_regs(matcher, "x18", "s2", 18);
    tacc_target_asm_init_regs(matcher, "x19", "s3", 19);
    tacc_target_asm_init_regs(matcher, "x20", "s4", 20);
    tacc_target_asm_init_regs(matcher, "x21", "s5", 21);
    tacc_target_asm_init_regs(matcher, "x22", "s6", 22);
    tacc_target_asm_init_regs(matcher, "x23", "s7", 23);
    tacc_target_asm_init_regs(matcher, "x24", "s8", 24);
    tacc_target_asm_init_regs(matcher, "x25", "s9", 25);
    tacc_target_asm_init_regs(matcher, "x26", "s10", 26);
    tacc_target_asm_init_regs(matcher, "x27", "s11", 27);
    tacc_target_asm_init_regs(matcher, "x28", "t3", 28);
    tacc_target_asm_init_regs(matcher, "x29", "t4", 29);
    tacc_target_asm_init_regs(matcher, "x30", "t5", 30);
    tacc_target_asm_init_regs(matcher, "x31", "t6", 31);

    tacc_target_asm_init_float_regs(matcher, "f0", "ft0", 0);
    tacc_target_asm_init_float_regs(matcher, "f1", "ft1", 1);
    tacc_target_asm_init_float_regs(matcher, "f2", "ft2", 2);
    tacc_target_asm_init_float_regs(matcher, "f3", "ft3", 3);
    tacc_target_asm_init_float_regs(matcher, "f4", "ft4", 4);
    tacc_target_asm_init_float_regs(matcher, "f5", "ft5", 5);
    tacc_target_asm_init_float_regs(matcher, "f6", "ft6", 6);
    tacc_target_asm_init_float_regs(matcher, "f7", "ft7", 7);
    tacc_target_asm_init_float_regs(matcher, "f8", "fs0", 8);
    tacc_target_asm_init_float_regs(matcher, "f9", "fs1", 9);
    tacc_target_asm_init_float_regs(matcher, "f10", "fa0", 10);
    tacc_target_asm_init_float_regs(matcher, "f11", "fa1", 11);
    tacc_target_asm_init_float_regs(matcher, "f12", "fa2", 12);
    tacc_target_asm_init_float_regs(matcher, "f13", "fa3", 13);
    tacc_target_asm_init_float_regs(matcher, "f14", "fa4", 14);
    tacc_target_asm_init_float_regs(matcher, "f15", "fa5", 15);
    tacc_target_asm_init_float_regs(matcher, "f16", "fa6", 16);
    tacc_target_asm_init_float_regs(matcher, "f17", "fa7", 17);
    tacc_target_asm_init_float_regs(matcher, "f18", "fs2", 18);
    tacc_target_asm_init_float_regs(matcher, "f19", "fs3", 19);
    tacc_target_asm_init_float_regs(matcher, "f20", "fs4", 20);
    tacc_target_asm_init_float_regs(matcher, "f21", "fs5", 21);
    tacc_target_asm_init_float_regs(matcher, "f22", "fs6", 22);
    tacc_target_asm_init_float_regs(matcher, "f23", "fs7", 23);
    tacc_target_asm_init_float_regs(matcher, "f24", "fs8", 24);
    tacc_target_asm_init_float_regs(matcher, "f25", "fs9", 25);
    tacc_target_asm_init_float_regs(matcher, "f26", "fs10", 26);
    tacc_target_asm_init_float_regs(matcher, "f27", "fs11", 27);
    tacc_target_asm_init_float_regs(matcher, "f28", "ft8", 28);
    tacc_target_asm_init_float_regs(matcher, "f29", "ft9", 29);
    tacc_target_asm_init_float_regs(matcher, "f30", "ft10", 30);
    tacc_target_asm_init_float_regs(matcher, "f31", "ft11", 31);

    /*
     * Load/store syntax is locally ambiguous. First try parsing as offset-0,
     * then fall back to parsing an offset expression.
     */
    tacc_asm_form(matcher,
                  "sd",
                  "%dkind %dop %?rs2, %dimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x23, 3),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "sd",
                  "%dkind %dop %?rs2, %Eimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x23, 3),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "fsd",
                  "%dkind %dop %?rs2, %dimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x27, 3),
                  "@freg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "fsd",
                  "%dkind %dop %?rs2, %Eimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x27, 3),
                  "@freg",
                  "@reg");
    tacc_asm_form(matcher,
                  "ld",
                  "%dkind %dop %?rd, %dimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 3),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "ld",
                  "%dkind %dop %?rd, %Eimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 3),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "fld",
                  "%dkind %dop %?rd, %dimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x7, 3),
                  "@freg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "fld",
                  "%dkind %dop %?rd, %Eimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x7, 3),
                  "@freg",
                  "@reg");
    tacc_asm_form(matcher,
                  "sw",
                  "%dkind %dop %?rs2, %dimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x23, 2),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "sw",
                  "%dkind %dop %?rs2, %Eimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x23, 2),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "fsw",
                  "%dkind %dop %?rs2, %dimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x27, 2),
                  "@freg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "fsw",
                  "%dkind %dop %?rs2, %Eimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x27, 2),
                  "@freg",
                  "@reg");
    tacc_asm_form(matcher,
                  "lw",
                  "%dkind %dop %?rd, %dimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 2),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "lw",
                  "%dkind %dop %?rd, %Eimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 2),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "flw",
                  "%dkind %dop %?rd, %dimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x7, 2),
                  "@freg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "flw",
                  "%dkind %dop %?rd, %Eimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x7, 2),
                  "@freg",
                  "@reg");
    tacc_asm_form(matcher,
                  "sh",
                  "%dkind %dop %?rs2, %dimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x23, 1),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "sh",
                  "%dkind %dop %?rs2, %Eimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x23, 1),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "lh",
                  "%dkind %dop %?rd, %dimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 1),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "lh",
                  "%dkind %dop %?rd, %Eimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 1),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "lhu",
                  "%dkind %dop %?rd, %dimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 5),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "lhu",
                  "%dkind %dop %?rd, %Eimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 5),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "sb",
                  "%dkind %dop %?rs2, %dimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x23, 0),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "sb",
                  "%dkind %dop %?rs2, %Eimm(%?rs1)",
                  RISCVENC_S,
                  RISCV_OP(0x23, 0),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "lb",
                  "%dkind %dop %?rd, %dimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 0),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "lb",
                  "%dkind %dop %?rd, %Eimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 0),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "lbu",
                  "%dkind %dop %?rd, %dimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 4),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "lbu",
                  "%dkind %dop %?rd, %Eimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x3, 4),
                  "@reg",
                  "@reg");

    tacc_asm_form(matcher,
                  "addi",
                  "%dkind %dop %?rd, %?rs1, %Eimm",
                  RISCVENC_I,
                  RISCV_OP(0x13, 0),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "addiw",
                  "%dkind %dop %?rd, %?rs1, %Eimm",
                  RISCVENC_I,
                  RISCV_OP(0x1B, 0),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "slli",
                  "%dkind %dop %?rd, %?rs1, %Eimm",
                  RISCVENC_I,
                  RISCV_OP(0x13, 1) | RISCV_FUNCT7(0),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "srli",
                  "%dkind %dop %?rd, %?rs1, %Eimm",
                  RISCVENC_I,
                  RISCV_OP(0x13, 5) | RISCV_FUNCT7(0),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "srai",
                  "%dkind %dop %?rd, %?rs1, %Eimm",
                  RISCVENC_I,
                  RISCV_OP(0x13, 5) | RISCV_FUNCT7(0x20),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "jalr",
                  "%dkind %dop %?rd, %Eimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x67, 0),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "jalr",
                  "%dkind %dop %?rd, %dimm(%?rs1)",
                  RISCVENC_I,
                  RISCV_OP(0x67, 0),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "jalr",
                  "%dkind %dop %?rd, %dimm %?rs1",
                  RISCVENC_I,
                  RISCV_OP(0x67, 0),
                  "@reg",
                  0,
                  "@reg");
    tacc_asm_form(matcher,
                  "jalr",
                  "%dkind %dop %?rs1 %dimm %drd",
                  RISCVENC_I,
                  RISCV_OP(0x67, 0),
                  "@reg",
                  0,
                  1 /* ra */);
    tacc_asm_form(matcher, "j", "%dkind %dop %drd %Eimm", RISCVENC_J, 0x6F, 0);
    tacc_asm_form(matcher,
                  "add",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 0),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "sub",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 0) | RISCV_FUNCT7(0x20),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "mul",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 0) | RISCV_FUNCT7(1),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "sll",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 1),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "srl",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 5),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "sra",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 5) | RISCV_FUNCT7(0x20),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "divu",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 5) | RISCV_FUNCT7(1),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "rem",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 6) | RISCV_FUNCT7(1),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "remu",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 7) | RISCV_FUNCT7(1),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "addw",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x3B, 0),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "subw",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x3B, 0) | RISCV_FUNCT7(0x20),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "mulw",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x3B, 0) | RISCV_FUNCT7(1),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "divw",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x3B, 4) | RISCV_FUNCT7(1),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "divuw",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x3B, 5) | RISCV_FUNCT7(1),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "remw",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x3B, 6) | RISCV_FUNCT7(1),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "remuw",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x3B, 7) | RISCV_FUNCT7(1),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "sllw",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x3B, 1),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "srlw",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x3B, 5),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "sraw",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x3B, 5) | RISCV_FUNCT7(0x20),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "xor",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 4),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "or",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 6),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "and",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 7),
                  "@reg",
                  "@reg",
                  "@reg");

    tacc_asm_form(matcher,
                  "fadd.s",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 7) | RISCV_FUNCT7(0),
                  "@freg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fadd.d",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 7) | RISCV_FUNCT7(1),
                  "@freg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fsub.s",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 7) | RISCV_FUNCT7(0x4),
                  "@freg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fsub.d",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 7) | RISCV_FUNCT7(0x5),
                  "@freg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fmul.s",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 7) | RISCV_FUNCT7(0x8),
                  "@freg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fmul.d",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 7) | RISCV_FUNCT7(0x9),
                  "@freg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fdiv.s",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 7) | RISCV_FUNCT7(0xC),
                  "@freg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fdiv.d",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 7) | RISCV_FUNCT7(0xD),
                  "@freg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "feq.s",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 2) | RISCV_FUNCT7(0x50),
                  "@reg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "feq.d",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 2) | RISCV_FUNCT7(0x51),
                  "@reg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "flt.s",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 1) | RISCV_FUNCT7(0x50),
                  "@reg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "flt.d",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 1) | RISCV_FUNCT7(0x51),
                  "@reg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fle.s",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 0) | RISCV_FUNCT7(0x50),
                  "@reg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fle.d",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 0) | RISCV_FUNCT7(0x51),
                  "@reg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fcvt.s.d",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 7) | RISCV_FUNCT7(0x20),
                  "@freg",
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fcvt.d.s",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x53, 7) | RISCV_FUNCT7(0x21),
                  "@freg",
                  "@freg",
                  "@freg");

    tacc_asm_form(matcher,
                  "lui",
                  "%dkind %dop %?rd, %Eimm",
                  RISCVENC_U,
                  RISCV_OP(0x37, 0),
                  "@reg");

    tacc_asm_form(matcher,
                  "slt",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 2),
                  "@reg",
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "sltu",
                  "%dkind %dop %?rd, %?rs1, %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 3),
                  "@reg",
                  "@reg",
                  "@reg");

    /* sltu rd, zero, rs2 */
    tacc_asm_form(matcher,
                  "snez",
                  "%dkind %dop %?rd, %drs1 %?rs2",
                  RISCVENC_R,
                  RISCV_OP(0x33, 3),
                  "@reg",
                  0,
                  "@reg");
    /* sltiu rd, rs2, 1 */
    tacc_asm_form(matcher,
                  "seqz",
                  "%dkind %dop %?rd, %?rs1 %dimm",
                  RISCVENC_I,
                  RISCV_OP(0x13, 3),
                  "@reg",
                  "@reg",
                  1);

    tacc_asm_form(matcher,
                  "beq",
                  "%dkind %dop %?rs1, %?rs2, %Eimm",
                  RISCVENC_B,
                  RISCV_OP(0x63, 0),
                  "@reg",
                  "@reg");
    tacc_asm_form(matcher,
                  "bne",
                  "%dkind %dop %?rs1, %?rs2, %Eimm",
                  RISCVENC_B,
                  RISCV_OP(0x63, 1),
                  "@reg",
                  "@reg");

    tacc_asm_form(
        matcher, "li", "%dkind %?rd, %Eimm", RISCVENC_PSEUDO_LI, "@reg");
    tacc_asm_form(
        matcher, "la", "%dkind %?rd, %Eimm", RISCVENC_PSEUDO_LA, "@reg");
    tacc_asm_form(matcher,
                  "mv",
                  "%dkind %dop %?rd, %?rs1 %dimm",
                  RISCVENC_I,
                  RISCV_OP(0x13, 0),
                  "@reg",
                  "@reg",
                  0);
    tacc_asm_form(matcher,
                  "fmv.s",
                  "%dkind %dop %?rd, %?rs1",
                  RISCVENC_PSEUDO_FMV,
                  RISCV_OP(0x53, 0) | RISCV_FUNCT7(0x10),
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "fmv.d",
                  "%dkind %dop %?rd, %?rs1",
                  RISCVENC_PSEUDO_FMV,
                  RISCV_OP(0x53, 0) | RISCV_FUNCT7(0x11),
                  "@freg",
                  "@freg");
    tacc_asm_form(matcher,
                  "ret",
                  "%dkind %dop %drd %dimm %drs1",
                  RISCVENC_I,
                  RISCV_OP(0x67, 0),
                  0,
                  0,
                  1 /* rs1=ra */);
}
