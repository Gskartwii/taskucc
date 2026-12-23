#ifndef TACC_TARGET_ASM_H
#define TACC_TARGET_ASM_H

#include "file_iter.h"
#include "taas.h"
#include "util.h"

/* Target-specific ASM configuration. */
struct tacc_asm_target {
    /* If true, an '@' sign starts a comment. */
    tacc_bool at_comments;
    /*
     * If true, a '#' sign starts a comment (but not necessarily as the first
     * character on a line).
     */
    tacc_bool hash_comments;
    /*
     * If true, a '#' sign starts a comment, even if it is the first non-white
     * space character on the line.
     */
    tacc_bool hash_comments_bol;
};

struct tacc_asm_target *tacc_asm_target_new(void);
/*
 * Parse a target-specific asm form, described by target-specific parsing
 * instructions.
 */
tacc_bool tacc_target_asm_part_match(struct tacc_asm_statement *stmt,
                                     struct tacc_asm_match_action *action,
                                     struct tacc_file_iter *iter,
                                     struct tacc_asm_state *state);
/*
 * Parse a target-specific asm expression. This could be, for instance, an asm
 * relocation specifier. If no asm-specific expression is located at the cursor
 * position of iter, the function returns NULL and iter is left intact.
 */
struct tacc_asm_symbol *tacc_target_asm_parse_expr(struct tacc_file_iter *iter);
/* Process a parsed asm statement. */
void tacc_target_asm_process_statement(struct tacc_asm_statement *stmt,
                                       struct tacc_asm_state *state);

/*
 * Output the value of an expression in 8 bytes, potentially emitting a
 * relocation.
 */
void tacc_target_asm_output_8byte(struct tacc_asm_state *state,
                                  struct tacc_asm_symbol *sym);

/*
 * Output the value of an expression in 4 bytes, potentially emitting a
 * relocation.
 */
void tacc_target_asm_output_4byte(struct tacc_asm_state *state,
                                  struct tacc_asm_symbol *sym);

/* Declare parsing instructions for this target's instructions. */
void tacc_target_asm_init_matchers(struct tacc_asm_matcher *matcher);
void tacc_target_asm_statement_part_free(
    struct tacc_target_asm_statement_part *part);
void tacc_target_asm_match_action_free(
    struct tacc_target_asm_match_action *action);

#endif
