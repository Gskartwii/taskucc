#ifndef TACC_TAAS_H
#define TACC_TAAS_H

#include "dynarray.h"
#include "dynhash.h"
#include "file_iter.h"
#include "util.h"
#include <stdarg.h>
#include <stdio.h>

/* Kind of action to try while matching an asm statement. */
enum tacc_asm_match_action_kind {
    /* Match a token specified as a string. */
    ASMACT_STRTOK,
    /* Match a non-empty expression. */
    ASMACT_EXPR,
    /*
     * Match an expression, or if no such expression can be matched, fall back
     * to a default value.
     */
    ASMACT_EXPR_OPTIONAL,
    /* Produce an immediate value. */
    ASMACT_SET_IMM32,
    /* Invoke the matcher for a specific sub-form. */
    ASMACT_SUB_FORM,
    /*
     * Match a line separator. Depending on the target architecture, this can
     * include `;`.
     */
    ASMACT_EXPECT_LINESEP,
    /* Target-specific matcher action. */
    ASMACT_FIRST_TARGET_SPECIAL,
};

/* Aaction to try while matching an asm statement. */
struct tacc_asm_match_action {
    /* The kind of action. */
    enum tacc_asm_match_action_kind kind;

    /* If true, the data in extra is owned. If false, it is borrowed. */
    tacc_bool extra_owned;

    const char *field_name;

    union {
        /*
         * For ASMACT_STRTOK, the substring to match. For ASMACT_SUB_FORM, the
         * name of the sub-form to match.
         */
        const char *str_tok;

        /*
         * For ASMACT_PUSH_IMM32, the immediate to push. For
         * ASMACT_EXPR_OPTIONAL, the default value.
         */
        uint32_t imm32;

        /* For ASMACT_TARGET_SPECIAL, target-specific parameters. */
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

/*
 * For matching asm statements, a candidate form that is parsed in a certain way
 * specified by its action list.
 */
struct tacc_asm_candidate {
    /*
     * The actions to take, in order. If one of them fails, this candidate is
     * discarded for parsing the current asm statement.
     */
    struct tacc_asm_match_action_list *match_actions;

    /*
     * If all match actions succeed, these further actions will be executed to
     * add identification fields to the parsed action.
     */
    struct tacc_asm_match_action_list *implicit_actions;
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

/*
 * For matching asm statements or sub-forms, the set of possible of ways to
 * parse a form corresponding to a key.
 */
struct tacc_asm_candidates {
    /*
     * For asm statement forms, the mnemonic to which this these parsing rules
     * apply. For sub-forms, the name of the sub-form, prefixed by '@'.
     */
    struct tacc_string *key;
    /* The different variants of this form, and how to parse them. */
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

/* Asm parsing driver. */
struct tacc_asm_matcher {
    /* Parsing instructions for all asm statements and sub-forms. */
    struct tacc_asm_candidates_map *matchers;
};

/* Kind of fragment of a parsed asm statement. */
enum tacc_asm_statement_part_kind {
    /*
     * Immediate, as hard-coded by the parser, for distinguishing different
     * sub-forms.
     */
    ASMPART_IMM32,
    /* A sub-form. */
    ASMPART_SUB_ELEMENT,
    /* The result of evaluating an expression. */
    ASMPART_SYMBOL,
    /* A target-specific fragment. */
    ASMPART_TARGET,
};

/* The result of evaluating an asm expression. */
struct tacc_asm_symbol {
    /*
     * If the asm expression is an offset from a symbol, the name of that
     * symbol. Otherwise, NULL.
     */
    struct tacc_string *name;

    uint32_t relocation_spec;

    /* The value of the expression, or the offset from the symbol in bytes. */
    struct tacc_u64 *offset;
};

/* Fragment of a parsed asm statement. */
struct tacc_asm_statement_part {
    /* The name within the surrounding form given for this part. */
    const char *part_name;

    /* The kind of fragment. */
    enum tacc_asm_statement_part_kind kind;

    union {
        /* For ASMPART_IMM32, the immediate value. */
        uint32_t imm32;
        /* For ASMPART_SUB_ELEMENT, the parsed sub-form. */
        struct tacc_asm_statement *sub_element;
        /* For ASMPART_SYMBOL, the value of the expression parsed. */
        struct tacc_asm_symbol *symbol;
        /* For ASMPART_TARGET, the target-specific data. */
        struct tacc_target_asm_statement_part *target_data;
    } extra;
};

DECL_DYNHASH_OVER(tacc_asm_statement_part_map,
                  tacc_asm_statement_part_map_entry,
                  struct tacc_asm_statement_part *,
                  tacc_asm_statement_part_map_new,
                  tacc_asm_statement_part_map_init,
                  tacc_asm_statement_part_map_get,
                  tacc_asm_statement_part_map_insert,
                  tacc_asm_statement_part_map_fill_count,
                  tacc_asm_statement_part_map_free)

/* Parsed asm statement. */
struct tacc_asm_statement {
    /* Fragments relating to this asm statement, as produced by the parser. */
    struct tacc_asm_statement_part_map *parts;
};

/* The state of a numeric label. */
struct tacc_asm_label_state {
    /* The name of the numeric label (1:, 2:, etc.) */
    uint32_t symbol_index;
    /* The latest claimed index for this numeric label. */
    uint32_t claimed;
};

DECL_DYNHASH_OVER_U32(tacc_asm_label_state_map,
                      tacc_asm_label_state_map_entry,
                      struct tacc_asm_label_state *,
                      tacc_asm_label_state_map_new,
                      tacc_asm_label_state_map_init,
                      tacc_asm_label_state_map_get,
                      tacc_asm_label_state_map_insert,
                      tacc_asm_label_state_map_fill_count,
                      tacc_asm_label_state_map_free)

/* State of the assembler. */
struct tacc_asm_state {
    /* The elf file being built. */
    struct tacc_elf *elf;
    /* The current section selected for output. Borrowed. */
    struct tacc_elf_section *current_section;
    /* The matcher that controls parsing. */
    struct tacc_asm_matcher *matcher;
    /* The state of label numeric labels. */
    struct tacc_asm_label_state_map *numeric_labels;
};

/*
 * If the sequence of characters at the iter cursor matches tok, return true and
 * skip the tokens in the iterator. Otherwise, return false and leave the
 * iterator intact.
 */
tacc_bool tacc_file_iter_accept_tok(struct tacc_file_iter *iter,
                                    const char *tok);

/*
 * Attempt to parse an asm expression, returning NULL and leaving iter intact if
 * no expression can be parsed.
 */
struct tacc_asm_symbol *tacc_asm_match_expr(struct tacc_file_iter *iter);

/*
 * Attempt to parse a fragment of an asm statement using a given action. Return
 * true if parsing succeeds, and false if it fails.
 */
tacc_bool tacc_asm_part_match(struct tacc_asm_statement *stmt,
                              struct tacc_asm_match_action *action,
                              struct tacc_file_iter *iter,
                              struct tacc_asm_state *state);
/* Get an imm32 value with the given part name. */
uint32_t tacc_asm_stmt_get_i32(struct tacc_asm_statement *stmt,
                               const char *index);
/* Get a parsed sub-form with the given name.. */
struct tacc_asm_statement *
tacc_asm_stmt_get_sub(struct tacc_asm_statement *stmt, const char *index);

/* Get a parsed and evaluated expression with the given name. */
struct tacc_asm_symbol *
tacc_asm_stmt_get_symbol(struct tacc_asm_statement *stmt, const char *index);
/*
 * If the parsed subform with the given name originated from an expression,
 * return true.
 */
tacc_bool tacc_asm_stmt_is_symbol(struct tacc_asm_statement *stmt,
                                  const char *index);
/*
 * If the parsed subform with the given name originated from a subform, return
 * true.
 */
tacc_bool tacc_asm_stmt_is_sub(struct tacc_asm_statement *stmt,
                               const char *index);

/* Output a byte into the currently selected output section. */
void tacc_asm_out8(struct tacc_asm_state *state, uint8_t data);

/*
 * Output a relocation that modifies data in the current section, at the cursor
 * location, targeting the named symbol. `adjustment` is added to the addend.
 */
void tacc_asm_emit_reloc_a(struct tacc_asm_state *state,
                           struct tacc_asm_symbol *symbol,
                           int32_t adjustment,
                           uint32_t reloc_type);

/*
 * Output a relocation that modifies data in the current section, at the cursor
 * location, targeting the named symbol.
 */
void tacc_asm_emit_reloc(struct tacc_asm_state *state,
                         struct tacc_asm_symbol *symbol,
                         uint8_t reloc_type);

struct tacc_asm_statement *tacc_asm_statement_new(void);
void tacc_asm_statement_free(struct tacc_asm_statement *statement);
void tacc_asm_match_action_free(struct tacc_asm_match_action *action);
void tacc_asm_candidate_free(struct tacc_asm_candidate *candidate);
void tacc_asm_candidates_free(struct tacc_asm_candidates *candidates);
void tacc_asm_statement_part_free(struct tacc_asm_statement_part *part);
struct tacc_asm_statement_part *tacc_asm_statement_part_new(void);

/*
 * Declare a sub-form or statement form for parsing, along with its
 * parsing template.
 *
 * In the template:
 * - %% : the character %
 * - %? : a sub-form, named by a borrowed string given as a variadic parameter
 * - %d : an immediate value, passed as a variadic parameter of type int
 * - %e : an optional expression, whose default value is passed as a variadic
 *        parameter of type int
 * - %E : a non-optional expression
 * - anything else : the characters in the template are expected to occur in the
 *                   string to parse. The parser permits white space, but does
 *                   not require it, in the locations where white space appears
 *                   in the template, and before and after punctuation, as well
 *                   as at the start and end of the template.
 */
void tacc_asm_form(struct tacc_asm_matcher *matcher,
                   const char *key,
                   const char *template,
                   ...);
/*
 * Declare a sub-form or statement form for parsing, along with its
 * parsing template.
 *
 * See tacc_asm_form for a detailed description.
 */
void tacc_asm_vform(struct tacc_asm_matcher *matcher,
                    const char *key,
                    const char *template,
                    va_list parts);
struct tacc_asm_match_action *tacc_asm_match_action_new(void);

/* Read an assembly source file and produce output into an ELF file. */
void taas_assemble(struct tacc_file *in_file, FILE *out_file);

#endif
