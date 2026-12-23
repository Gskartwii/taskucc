#include "target/asm.h"
#include "soft_u64.h"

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

void tacc_target_asm_process_statement(struct tacc_asm_statement *stmt,
                                       struct tacc_asm_state *state) {
    TACC_UNUSED(stmt);
    TACC_UNUSED(state);

    tacc_assert(ASSERT_TODO, 0, "asm process statement");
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
    tacc_asm_form(matcher, "@gpr32sp", "w" str " %dreg", n);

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
}
