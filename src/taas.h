#ifndef TACC_TAAS_H
#define TACC_TAAS_H

#include "dynarray.h"
#include "dynhash.h"
#include "file_iter.h"
#include "util.h"
#include <stdarg.h>
#include <stdio.h>

enum tacc_asm_match_action_kind {
    ASMACT_STRTOK,
    ASMACT_EXPR,
    ASMACT_EXPR_OPTIONAL,
    ASMACT_PUSH_IMM32,
    ASMACT_SUB_FORM,
    ASMACT_EXPECT_LINESEP,
    ASMACT_FIRST_TARGET_SPECIAL,
};

struct tacc_asm_match_action {
    enum tacc_asm_match_action_kind kind;

    tacc_bool extra_owned;
    union {
        /* STRTOK, SUB_FORM */
        const char *str_tok;

        /* PUSH_IMM32, EXPR_OPTIONAL */
        uint32_t imm32;

        /* TARGET_SPECIAL */
        struct tacc_target_asm_match_action *target_data;
    } extra;
};

DECL_DYNARRAY_OVER(tacc_asm_match_action_list,
                   tacc_asm_match_action_list_entry,
                   struct tacc_asm_match_action *,
                   tacc_asm_match_action_list_new,
                   tacc_asm_match_action_list_init,
                   tacc_asm_match_action_list_get,
                   tacc_asm_match_action_list_push,
                   tacc_asm_match_action_list_pop,
                   tacc_asm_match_action_list_len,
                   tacc_asm_match_action_list_free)

struct tacc_asm_candidate {
    struct tacc_asm_match_action_list *actions;
};

DECL_DYNARRAY_OVER(tacc_asm_candidate_list,
                   tacc_asm_candidate_list_entry,
                   struct tacc_asm_candidate *,
                   tacc_asm_candidate_list_new,
                   tacc_asm_candidate_list_init,
                   tacc_asm_candidate_list_get,
                   tacc_asm_candidate_list_push,
                   tacc_asm_candidate_list_pop,
                   tacc_asm_candidate_list_len,
                   tacc_asm_candidate_list_free)

struct tacc_asm_candidates {
    const char *key;
    struct tacc_asm_candidate_list *list;
};

struct tacc_asm_element_matcher {
    uint32_t key;
    struct tacc_asm_candidate_list *list;
};

DECL_DYNHASH_OVER(tacc_asm_candidates_map,
                  tacc_asm_candidates_map_entry,
                  struct tacc_asm_candidates *,
                  tacc_asm_candidates_map_new,
                  tacc_asm_candidates_map_init,
                  tacc_asm_candidates_map_get,
                  tacc_asm_candidates_map_insert,
                  tacc_asm_candidates_map_fill_count,
                  tacc_asm_candidates_map_free)

DECL_DYNHASH_OVER_U32(tacc_asm_element_matcher_map,
                      tacc_asm_element_matcher_map_entry,
                      struct tacc_asm_element_matcher *,
                      tacc_asm_element_matcher_map_new,
                      tacc_asm_element_matcher_map_init,
                      tacc_asm_element_matcher_map_get,
                      tacc_asm_element_matcher_map_insert,
                      tacc_asm_element_matcher_map_fill_count,
                      tacc_asm_element_matcher_map_free)

struct tacc_asm_matcher {
    struct tacc_asm_candidates_map *matchers;
    struct tacc_asm_element_matcher_map *elem_matchers;
};

enum tacc_asm_statement_part_kind {
    ASMPART_IMM32,
    ASMPART_SUB_ELEMENT,
    ASMPART_SYMBOL,
    ASMPART_TARGET,
};

struct tacc_asm_symbol {
    struct tacc_string *name;
    struct tacc_u64 *offset;
};

struct tacc_asm_statement_part {
    enum tacc_asm_statement_part_kind kind;

    union {
        uint32_t imm32;
        struct tacc_u64 *imm64;
        struct tacc_asm_statement *sub_element;
        struct tacc_asm_symbol *symbol;
        struct tacc_target_asm_statement_part *target_data;
    } extra;
};

DECL_DYNARRAY_OVER(tacc_asm_statement_part_list,
                   tacc_asm_statement_part_list_entry,
                   struct tacc_asm_statement_part *,
                   tacc_asm_statement_part_list_new,
                   tacc_asm_statement_part_list_init,
                   tacc_asm_statement_part_list_get,
                   tacc_asm_statement_part_list_push,
                   tacc_asm_statement_part_list_pop,
                   tacc_asm_statement_part_list_len,
                   tacc_asm_statement_part_list_free)

struct tacc_asm_statement {
    struct tacc_asm_statement_part_list *parts;
};

struct tacc_asm_state {
    struct tacc_elf *elf;
    struct tacc_elf_section *current_section;
    struct tacc_asm_matcher *matcher;
};

tacc_bool tacc_asm_part_match(struct tacc_asm_statement *stmt,
                              struct tacc_asm_match_action *action,
                              struct tacc_file_iter *iter,
                              struct tacc_asm_state *state);
uint32_t tacc_asm_stmt_get_i32(struct tacc_asm_statement *stmt, size_t index);
struct tacc_asm_statement *
tacc_asm_stmt_get_sub(struct tacc_asm_statement *stmt, size_t index);
struct tacc_asm_symbol *
tacc_asm_stmt_get_symbol(struct tacc_asm_statement *stmt, size_t index);

void tacc_asm_out8(struct tacc_asm_state *state, uint8_t data);

struct tacc_asm_statement *tacc_asm_statement_new(void);
void tacc_asm_statement_free(struct tacc_asm_statement *statement);
void tacc_asm_match_action_free(struct tacc_asm_match_action *action);
void tacc_asm_candidate_free(struct tacc_asm_candidate *candidate);
void tacc_asm_candidates_free(struct tacc_asm_candidates *candidates);
void tacc_asm_statement_part_free(struct tacc_asm_statement_part *part);
struct tacc_asm_statement_part *tacc_asm_statement_part_new(void);

void tacc_asm_form(struct tacc_asm_matcher *matcher,
                   const char *key,
                   const char *template,
                   ...);
void tacc_asm_vform(struct tacc_asm_matcher *matcher,
                    const char *key,
                    const char *template,
                    va_list parts);
struct tacc_asm_match_action *tacc_asm_match_action_new(void);
struct tacc_asm_match_action *tacc_asm_target_matcher(
    uint32_t kind, struct tacc_target_asm_match_action *target_data);
void taas_assemble(struct tacc_file *in_file, FILE *out_file);

#endif
