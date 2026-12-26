#include "taas.h"
#include "3rdparty/intscan.h"
#include "dynstring.h"
#include "elf.h"
#include "file_iter.h"
#include "soft_u64.h"
#include "target/asm.h"
#include "util.h"

MK_DYNARRAY_OVER(tacc_asm_match_action_list,
                 tacc_asm_match_action_list_entry,
                 struct tacc_asm_match_action *,
                 tacc_asm_match_action_list_new,
                 tacc_asm_match_action_list_init,
                 tacc_asm_match_action_list_get,
                 tacc_asm_match_action_list_push,
                 tacc_asm_match_action_list_pop,
                 tacc_asm_match_action_list_len,
                 tacc_asm_match_action_free,
                 tacc_asm_match_action_list_free)

MK_DYNARRAY_OVER(tacc_asm_candidate_list,
                 tacc_asm_candidate_list_entry,
                 struct tacc_asm_candidate *,
                 tacc_asm_candidate_list_new,
                 tacc_asm_candidate_list_init,
                 tacc_asm_candidate_list_get,
                 tacc_asm_candidate_list_push,
                 tacc_asm_candidate_list_pop,
                 tacc_asm_candidate_list_len,
                 tacc_asm_candidate_free,
                 tacc_asm_candidate_list_free)

MK_DYNHASH_OVER(tacc_asm_candidates_map,
                key->string,
                tacc_asm_candidates_map_entry,
                struct tacc_asm_candidates *,
                tacc_asm_candidates_map_new,
                tacc_asm_candidates_map_init,
                tacc_asm_candidates_map_get,
                tacc_asm_candidates_map_insert,
                tacc_asm_candidates_map_fill_count,
                tacc_asm_candidates_free,
                tacc_asm_candidates_map_free)

MK_DYNHASH_OVER(tacc_asm_statement_part_map,
                part_name,
                tacc_asm_statement_part_map_entry,
                struct tacc_asm_statement_part *,
                tacc_asm_statement_part_map_new,
                tacc_asm_statement_part_map_init,
                tacc_asm_statement_part_map_get,
                tacc_asm_statement_part_map_insert,
                tacc_asm_statement_part_map_fill_count,
                tacc_asm_statement_part_free,
                tacc_asm_statement_part_map_free)

struct tacc_asm_match_action *tacc_asm_match_action_new(void) {
    struct tacc_asm_match_action *action;

    action = tacc_malloc(sizeof(struct tacc_asm_match_action));
    action->kind = ASMACT_EXPR;
    action->field_name = NULL;

    return action;
}

struct tacc_asm_statement_part *tacc_asm_statement_part_new(void) {
    struct tacc_asm_statement_part *part;

    part = tacc_malloc(sizeof(struct tacc_asm_statement_part));
    part->kind = ASMPART_IMM32;
    part->part_name = NULL;
    part->extra.imm32 = 0;

    return part;
}

struct tacc_asm_statement *tacc_asm_statement_new(void) {
    struct tacc_asm_statement *stmt;

    stmt = tacc_malloc(sizeof(struct tacc_asm_statement));
    stmt->parts = tacc_asm_statement_part_map_new(32);

    return stmt;
}

static struct tacc_asm_candidate *tacc_asm_candidate_new(void) {
    struct tacc_asm_candidate *cand;

    cand = tacc_malloc(sizeof(struct tacc_asm_candidate));
    cand->match_actions = tacc_asm_match_action_list_new();
    cand->implicit_actions = tacc_asm_match_action_list_new();

    return cand;
}

static struct tacc_asm_candidates *tacc_asm_candidates_new(void) {
    struct tacc_asm_candidates *candidates;

    candidates = tacc_malloc(sizeof(struct tacc_asm_candidates));
    candidates->list = tacc_asm_candidate_list_new();

    return candidates;
}

static void tacc_asm_symbol_free(struct tacc_asm_symbol *symbol) {
    if (symbol->name != NULL) {
        tacc_dynstring_free(symbol->name);
    }
    tacc_free(symbol->offset);
    tacc_free(symbol);
}

void tacc_asm_statement_part_free(struct tacc_asm_statement_part *part) {
    switch (part->kind) {
    case ASMPART_IMM32:
        break;
    case ASMPART_SYMBOL:
        tacc_asm_symbol_free(part->extra.symbol);
        break;
    case ASMPART_SUB_ELEMENT:
        tacc_asm_statement_free(part->extra.sub_element);
        break;
    case ASMPART_TARGET:
        if (part->extra.target_data != NULL) {
            tacc_target_asm_statement_part_free(part->extra.target_data);
        }
        break;
    }
    tacc_free(part);
}

void tacc_asm_match_action_free(struct tacc_asm_match_action *action) {
    if (action->field_name != NULL) {
        tacc_free((char *) (action->field_name));
    }
    switch (action->kind) {
    case ASMACT_STRTOK:
        if (action->extra_owned) {
            tacc_free((void *) (action->extra.str_tok));
        }
        break;
    case ASMACT_SUB_FORM:
    case ASMACT_EXPR:
    case ASMACT_SET_IMM32:
    case ASMACT_EXPECT_LINESEP:
        break;
    default:
        if (action->extra.target_data != NULL) {
            tacc_target_asm_match_action_free(action->extra.target_data);
        }
        break;
    }
    tacc_free(action);
}

void tacc_asm_candidate_free(struct tacc_asm_candidate *candidate) {
    tacc_asm_match_action_list_free(candidate->match_actions);
    tacc_free(candidate->match_actions);
    tacc_asm_match_action_list_free(candidate->implicit_actions);
    tacc_free(candidate->implicit_actions);
    tacc_free(candidate);
}

void tacc_asm_candidates_free(struct tacc_asm_candidates *candidates) {
    tacc_asm_candidate_list_free(candidates->list);
    tacc_free(candidates->list);
    tacc_dynstring_free(candidates->key);
    tacc_free(candidates);
}

void tacc_asm_statement_free(struct tacc_asm_statement *statement) {
    tacc_asm_statement_part_map_free(statement->parts);
    tacc_free(statement->parts);
    tacc_free(statement);
}

static tacc_bool tacc_is_labelic(char ch) {
    if (ch >= '0' && ch <= '9') {
        return 1;
    }
    if (ch >= 'a' && ch <= 'z') {
        return 1;
    }
    if (ch >= 'A' && ch <= 'Z') {
        return 1;
    }
    return ch == '_';
}

static struct tacc_string *tacc_asm_try_parse_key(struct tacc_file_iter *iter) {
    char *start;
    char *ch_ptr;
    char ch;
    struct tacc_string *result;

    start = iter->src;
    while (1) {
        ch_ptr = iter->src;
        ch = *ch_ptr;
        if (ch == '.' || tacc_is_labelic(ch)) {
            iter->src = iter->src + 1;
            continue;
        }
        /* for now, don't permit $ at start of identifier */
        if (ch_ptr != start && ch == '$') {
            iter->src = iter->src + 1;
            continue;
        }
        break;
    }
    if (start == iter->src) {
        return NULL;
    }
    result = tacc_dynstring_new();
    for (ch = 0; start < iter->src; start = start + 1) {
        tacc_dynstring_push(result, *start);
    }
    return result;
}

MK_DYNHASH_OVER_U32(tacc_asm_label_state_map,
                    symbol_index,
                    tacc_asm_label_state_map_entry,
                    struct tacc_asm_label_state *,
                    tacc_asm_label_state_map_new,
                    tacc_asm_label_state_map_init,
                    tacc_asm_label_state_map_get,
                    tacc_asm_label_state_map_insert,
                    tacc_asm_label_state_map_fill_count,
                    tacc_free,
                    tacc_asm_label_state_map_free)

static uint32_t tacc_asm_numbered_label_index(struct tacc_asm_state *state,
                                              uint32_t symbol_index) {
    struct tacc_asm_label_state_map_entry *entry;
    entry = tacc_asm_label_state_map_get(state->numeric_labels, symbol_index);
    if (entry == NULL) {
        return 0;
    }
    return entry->content->claimed;
}

static void tacc_asm_numbered_label_claim(struct tacc_asm_state *state,
                                          uint32_t symbol_index,
                                          uint32_t index) {
    struct tacc_asm_label_state_map_entry *entry;
    struct tacc_asm_label_state *new_state;

    entry = tacc_asm_label_state_map_get(state->numeric_labels, symbol_index);
    if (entry != NULL) {
        entry->content->claimed = index;
    }
    new_state = tacc_malloc(sizeof(struct tacc_asm_label_state));
    new_state->claimed = index;
    new_state->symbol_index = symbol_index;
    tacc_asm_label_state_map_insert(state->numeric_labels, new_state);
}

static struct tacc_elf_symbol *tacc_asm_resolve_symbol(
    struct tacc_asm_state *state, char *name, tacc_bool is_def) {
    uint32_t parsed_num;
    uint32_t local_index;
    char *name_pos;
    struct tacc_string *constructed_name;
    struct tacc_elf_symbol *symbol;

    if (is_def) {
        if (tacc_str_try_parse_num(name, name + strlen(name), &parsed_num)) {
            local_index = tacc_asm_numbered_label_index(state, parsed_num) + 1;
            constructed_name = tacc_dynstring_new();
            tacc_asm_numbered_label_claim(state, parsed_num, local_index);
            tacc_dynstring_printf(
                constructed_name, ".L%u\002%u", parsed_num, local_index);
            symbol = tacc_elf_symbol_get(
                state->elf, tacc_dynstring_as_str(constructed_name));
            tacc_dynstring_free(constructed_name);
            return symbol;
        }
        /* non-eumeric label */
        return tacc_elf_symbol_get(state->elf, name);
    }
    name_pos = name + strlen(name) - 1;
    if (*name_pos != 'b' && *name_pos != 'f') {
        return tacc_elf_symbol_get(state->elf, name);
    }
    if (!tacc_str_try_parse_num(name, name_pos, &parsed_num)) {
        return tacc_elf_symbol_get(state->elf, name);
    }
    local_index = tacc_asm_numbered_label_index(state, parsed_num);
    if (*name_pos == 'f') {
        local_index = local_index + 1;
    }
    constructed_name = tacc_dynstring_new();
    tacc_dynstring_printf(
        constructed_name, ".L%u\002%u", parsed_num, local_index);
    symbol = tacc_elf_symbol_get(state->elf,
                                 tacc_dynstring_as_str(constructed_name));
    tacc_dynstring_free(constructed_name);
    return symbol;
}

static struct tacc_string *tacc_asm_find_key(struct tacc_asm_state *state,
                                             struct tacc_file_iter *iter) {
    struct tacc_string *maybe_key;
    struct tacc_elf_symbol *symbol;

    while (1) {
        tacc_file_iter_eat_ws_no_newlines(iter);
        if (tacc_file_iter_accept_ch(iter, '\n')) {
            return NULL;
        }

        maybe_key = tacc_asm_try_parse_key(iter);
        tacc_assert(
            ASSERT_DIAG, maybe_key, "invalid token to start an asm line");

        tacc_file_iter_eat_ws_no_newlines(iter);
        if (tacc_file_iter_accept_ch(iter, ':')) {
            symbol = tacc_asm_resolve_symbol(
                state, tacc_dynstring_as_str(maybe_key), 1);
            tacc_assert(ASSERT_DIAG,
                        !symbol->def_found,
                        "redefinition of symbol %s",
                        tacc_dynstring_as_str(maybe_key));
            symbol->def_found = 1;
            symbol->section_index = state->current_section->section_index;
            symbol->section_offset =
                (uint32_t) (tacc_buf_len(state->current_section->content));
            tacc_dynstring_free(maybe_key);
            continue;
        }

        return maybe_key;
    }
}

static struct tacc_asm_matcher *tacc_asm_matcher_new(void) {
    struct tacc_asm_matcher *matcher;

    matcher = tacc_malloc(sizeof(struct tacc_asm_matcher));
    matcher->matchers = tacc_asm_candidates_map_new(0x1000);

    return matcher;
}

static struct tacc_asm_state *tacc_asm_state_new(void) {
    struct tacc_asm_state *state;

    state = tacc_malloc(sizeof(struct tacc_asm_state));
    state->elf = tacc_elf_new();
    state->matcher = tacc_asm_matcher_new();
    tacc_elf_init_sections(state->elf);
    state->current_section = state->elf->text;
    state->numeric_labels = tacc_asm_label_state_map_new(64);

    return state;
}

static void tacc_asm_match_directive(struct tacc_file_iter *iter,
                                     struct tacc_string *key,
                                     struct tacc_asm_state *state) {
    struct tacc_elf_symbol *symbol;
    struct tacc_string *sym_name;
    struct tacc_string *sym_type;
    struct tacc_asm_symbol *expr;
    size_t target;

    if (!strcmp(".data", tacc_dynstring_as_str(key))) {
        state->current_section = state->elf->data;
        return;
    }
    if (!strcmp(".text", tacc_dynstring_as_str(key))) {
        state->current_section = state->elf->text;
        return;
    }
    if (!strcmp(".byte", tacc_dynstring_as_str(key))) {
        do {
            tacc_file_iter_eat_ws_no_newlines(iter);
            expr = tacc_asm_match_expr(iter);
            tacc_assert(ASSERT_TODO,
                        expr->name == NULL,
                        "output byte-sized symbol expression");
            tacc_asm_out8(state, expr->offset->low & 0xFF);
            tacc_asm_symbol_free(expr);
            expr = NULL;
            tacc_file_iter_eat_ws_no_newlines(iter);
        } while (tacc_file_iter_accept_ch(iter, ','));
        return;
    }
    if (!strcmp(".globl", tacc_dynstring_as_str(key)) ||
        !strcmp(".global", tacc_dynstring_as_str(key))) {
        sym_name = tacc_asm_try_parse_key(iter);
        tacc_assert(
            ASSERT_DIAG, sym_name != NULL, ".glob[a]l requires a symbol name");
        symbol =
            tacc_elf_symbol_get(state->elf, tacc_dynstring_as_str(sym_name));
        symbol->binding = STB_GLOBAL;
        tacc_dynstring_free(sym_name);
        return;
    }
    if (!strcmp(".type", tacc_dynstring_as_str(key))) {
        sym_name = tacc_asm_try_parse_key(iter);
        tacc_assert(
            ASSERT_DIAG, sym_name != NULL, ".type requires a symbol name");
        symbol =
            tacc_elf_symbol_get(state->elf, tacc_dynstring_as_str(sym_name));

        tacc_file_iter_eat_ws_no_newlines(iter);
        tacc_assert(ASSERT_DIAG,
                    tacc_file_iter_accept_ch(iter, ','),
                    "expected two operands for .type");
        tacc_file_iter_eat_ws_no_newlines(iter);
        tacc_assert(ASSERT_TODO,
                    tacc_file_iter_accept_ch(iter, '%'),
                    "non-% operand for .type");
        tacc_file_iter_eat_ws_no_newlines(iter);
        sym_type = tacc_asm_try_parse_key(iter);
        if (!strcmp("function", sym_type->string)) {
            symbol->ty = STT_FUNC;
        } else if (!strcmp("object", sym_type->string)) {
            symbol->ty = STT_OBJECT;
        } else {
            tacc_assert(ASSERT_DIAG,
                        0,
                        "unrecognized symbol type: %s",
                        tacc_dynstring_as_str(sym_type));
        }
        tacc_dynstring_free(sym_name);
        tacc_dynstring_free(sym_type);
        return;
    }
    if (!strcmp(".p2align", tacc_dynstring_as_str(key))) {
        expr = tacc_asm_match_expr(iter);
        tacc_assert(ASSERT_DIAG,
                    expr->name == NULL,
                    ".p2align needs absolute alignment");
        tacc_assert(ASSERT_DIAG,
                    expr->offset->high == 0,
                    ".p2align alignment too large");
        tacc_assert(ASSERT_DIAG,
                    expr->offset->low < 32,
                    ".p2align alignment too large");
        if (expr->offset->low > state->current_section->alignment) {
            state->current_section->alignment = expr->offset->low;
        }
        target = tacc_align_up(tacc_buf_len(state->current_section->content),
                               expr->offset->low);
        while (tacc_buf_len(state->current_section->content) < target) {
            tacc_asm_out8(state, 0);
        }
        tacc_asm_symbol_free(expr);
        return;
    }
    if (!strcmp(".zero", tacc_dynstring_as_str(key))) {
        expr = tacc_asm_match_expr(iter);
        tacc_assert(
            ASSERT_DIAG, expr->name == NULL, ".zero needs an absolute count");
        tacc_assert(
            ASSERT_DIAG, expr->offset->high == 0, ".zero count too large");
        tacc_assert(ASSERT_DIAG,
                    expr->offset->low < 0x10000,
                    ".zero alignment too large");
        target =
            tacc_buf_len(state->current_section->content) + expr->offset->low;
        while (tacc_buf_len(state->current_section->content) < target) {
            tacc_asm_out8(state, 0);
        }
        tacc_asm_symbol_free(expr);
        return;
    }
    if (!strcmp(".8byte", tacc_dynstring_as_str(key))) {
        expr = tacc_asm_match_expr(iter);
        tacc_target_asm_output_8byte(state, expr);
        tacc_asm_symbol_free(expr);
        return;
    }
    if (!strcmp(".4byte", tacc_dynstring_as_str(key))) {
        expr = tacc_asm_match_expr(iter);
        tacc_target_asm_output_4byte(state, expr);
        tacc_asm_symbol_free(expr);
        return;
    }

    tacc_assert(
        ASSERT_TODO, 0, "asm directive: %s", tacc_dynstring_as_str(key));
}

tacc_bool tacc_file_iter_accept_tok(struct tacc_file_iter *iter,
                                    const char *tok) {
    size_t len;
    char *end;

    len = strlen(tok);
    if (strncmp(iter->src, tok, len)) {
        return 0;
    }

    end = iter->src + (len - 1);
    if (tacc_is_labelic(*end)) {
        end = iter->src + len;
        if (tacc_is_labelic(*end)) {
            /*
             * the matched token is alphanumeric and its edge is not here.
             * don't accept.
             */
            return 0;
        }
    }

    iter->src = iter->src + len;
    return 1;
}

static struct tacc_asm_statement *tacc_asm_match(struct tacc_file_iter *iter,
                                                 const char *key,
                                                 struct tacc_asm_state *state);

static struct tacc_asm_symbol *
tacc_asm_parse_number(struct tacc_file_iter *iter) {
    uint32_t base;
    struct tacc_u64 *num;
    struct tacc_u64 *limit;
    struct tacc_asm_symbol *symbol;

    limit = tacc_u64_new();
    limit->high = 0xFFFFFFFF;
    limit->low = 0xFFFFFFFF;
    num = tacc_u64_new();
    base = 10;
    if (tacc_file_iter_accept_ch(iter, '0')) {
        base = 8;
        if (tacc_file_iter_accept_ch(iter, 'x')) {
            base = 16;
        } else if (tacc_file_iter_accept_ch(iter, 'b')) {
            base = 2;
        } else {
            /*
             * back out to the include the zero, in case the zero is the only
             * digit
             */
            iter->src = iter->src - 1;
        }
    }
    intscan(iter, base, limit, num);
    tacc_free(limit);
    if (!tacc_file_iter_is_eof(iter)) {
        if (tacc_file_iter_peek_ch(iter) == 'b' ||
            tacc_file_iter_peek_ch(iter) == 'f') {
            /* retry parsing as symbol name */
            tacc_free(num);
            return NULL;
        }
    }

    symbol = tacc_malloc(sizeof(struct tacc_asm_symbol));
    symbol->name = NULL;
    symbol->offset = num;
    symbol->relocation_spec = 0;

    return symbol;
}

static struct tacc_asm_symbol *
tacc_asm_parse_label_ref(struct tacc_file_iter *iter) {
    struct tacc_string *name;
    struct tacc_asm_symbol *symbol;

    name = tacc_asm_try_parse_key(iter);
    if (name == NULL) {
        return NULL;
    }
    symbol = tacc_malloc(sizeof(struct tacc_asm_symbol));
    symbol->name = name;
    symbol->offset = tacc_u64_new();
    symbol->relocation_spec = 0;
    tacc_u64_zero(symbol->offset);

    return symbol;
}

static struct tacc_asm_symbol *
tacc_asm_match_unary(struct tacc_file_iter *iter) {
    char *saved_src;
    char next;
    struct tacc_asm_symbol *out_symbol;

    saved_src = iter->src;
    tacc_file_iter_eat_ws_no_newlines(iter);
    next = tacc_file_iter_peek_ch(iter);
    if (tacc_file_iter_accept_ch(iter, '(')) {
        out_symbol = tacc_asm_match_expr(iter);
        if (out_symbol == NULL) {
            iter->src = saved_src;
            return NULL;
        }
        if (!tacc_file_iter_accept_ch(iter, ')')) {
            tacc_asm_symbol_free(out_symbol);
            iter->src = saved_src;
            return NULL;
        }
        return out_symbol;
    }
    if (tacc_file_iter_accept_ch(iter, '-')) {
        out_symbol = tacc_asm_match_unary(iter);
        if (out_symbol == NULL) {
            iter->src = saved_src;
            return NULL;
        }
        tacc_assert(
            ASSERT_DIAG, out_symbol->name == NULL, "unary negation of symbol");
        tacc_u64_neg(out_symbol->offset, out_symbol->offset);
        return out_symbol;
    }
    if (tacc_file_iter_accept_ch(iter, '~')) {
        out_symbol = tacc_asm_match_unary(iter);
        if (out_symbol == NULL) {
            iter->src = saved_src;
            return NULL;
        }
        tacc_assert(ASSERT_DIAG,
                    out_symbol->name != NULL,
                    "unary complementation of symbol");
        out_symbol->offset->low = ~out_symbol->offset->low;
        out_symbol->offset->high = ~out_symbol->offset->high;
        return out_symbol;
    }
    if (next >= '0' && next <= '9') {
        out_symbol = tacc_asm_parse_number(iter);
        if (out_symbol != NULL) {
            return out_symbol;
        }
        iter->src = saved_src;
    }
    out_symbol = tacc_target_asm_parse_expr(iter);
    if (out_symbol != NULL) {
        return out_symbol;
    }
    return tacc_asm_parse_label_ref(iter);
}

struct tacc_asm_symbol *tacc_asm_match_expr(struct tacc_file_iter *iter) {
    /* TODO: parse binary expressions */
    struct tacc_asm_symbol *sym;

    sym = tacc_asm_match_unary(iter);
    /* TODO XXX HACK */
    tacc_file_iter_accept_tok(iter, "+0");

    return sym;
}

tacc_bool tacc_asm_part_match(struct tacc_asm_statement *stmt,
                              struct tacc_asm_match_action *action,
                              struct tacc_file_iter *iter,
                              struct tacc_asm_state *state) {
    struct tacc_asm_statement *sub_form;
    struct tacc_asm_statement_part *part;
    struct tacc_asm_symbol *symbol;
    char *end;

    switch (action->kind) {
    case ASMACT_STRTOK:
        tacc_file_iter_eat_ws_no_newlines(iter);
        if (tacc_file_iter_accept_tok(iter, action->extra.str_tok)) {
            tacc_file_iter_eat_ws_no_newlines(iter);
            return 1;
        }
        return 0;
    case ASMACT_EXPR:
    case ASMACT_EXPR_OPTIONAL:
        symbol = tacc_asm_match_expr(iter);
        if (symbol == NULL) {
            if (action->kind == ASMACT_EXPR_OPTIONAL) {
                part = tacc_asm_statement_part_new();
                part->kind = ASMPART_SYMBOL;
                part->part_name = action->field_name;
                part->extra.symbol =
                    tacc_malloc(sizeof(struct tacc_asm_symbol));
                part->extra.symbol->name = NULL;
                part->extra.symbol->relocation_spec = 0;
                part->extra.symbol->offset = tacc_u64_new();
                tacc_u64_from_u32(part->extra.symbol->offset,
                                  action->extra.imm32);
                break;
            } else {
                return 0;
            }
        }
        part = tacc_asm_statement_part_new();
        part->part_name = action->field_name;
        part->kind = ASMPART_SYMBOL;
        part->extra.symbol = symbol;
        break;
    case ASMACT_SET_IMM32:
        part = tacc_asm_statement_part_new();
        part->part_name = action->field_name;
        part->kind = ASMPART_IMM32;
        part->extra.imm32 = action->extra.imm32;
        break;
    case ASMACT_SUB_FORM:
        sub_form = tacc_asm_match(iter, action->extra.str_tok, state);
        if (sub_form == NULL) {
            return 0;
        }
        part = tacc_asm_statement_part_new();
        part->part_name = action->field_name;
        part->kind = ASMPART_SUB_ELEMENT;
        part->extra.sub_element = sub_form;
        break;
    case ASMACT_EXPECT_LINESEP:
        tacc_file_iter_eat_ws_no_newlines(iter);
        end = iter->src;
        if (*end != '\n' && *end != ';') {
            return 0;
        }
        return 1;

    default:
        return tacc_target_asm_part_match(stmt, action, iter, state);
    }

    tacc_asm_statement_part_map_insert(stmt->parts, part);
    return 1;
}

static struct tacc_asm_statement *
tacc_asm_try_match(struct tacc_asm_candidate *candidate,
                   struct tacc_file_iter *iter,
                   struct tacc_asm_state *state) {
    struct tacc_asm_match_action_list_entry *part_match;
    struct tacc_asm_statement *statement;
    size_t i;

    statement = tacc_asm_statement_new();
    for (i = 0; i < tacc_asm_match_action_list_len(candidate->match_actions);
         i = i + 1) {
        part_match =
            tacc_asm_match_action_list_get(candidate->match_actions, i);
        if (!tacc_asm_part_match(statement, part_match->content, iter, state)) {
            tacc_asm_statement_free(statement);
            return NULL;
        }
    }
    for (i = 0; i < tacc_asm_match_action_list_len(candidate->implicit_actions);
         i = i + 1) {
        part_match =
            tacc_asm_match_action_list_get(candidate->implicit_actions, i);
        tacc_assert(
            ASSERT_ICE,
            tacc_asm_part_match(statement, part_match->content, iter, state),
            "implicit asm action failed");
    }

    return statement;
}

static struct tacc_asm_statement *tacc_asm_match(struct tacc_file_iter *iter,
                                                 const char *key,
                                                 struct tacc_asm_state *state) {
    struct tacc_asm_candidates_map_entry *candidates;
    struct tacc_asm_candidate_list_entry *candidate;
    struct tacc_asm_statement *statement;
    char *saved_src;
    size_t i;

    candidates = tacc_asm_candidates_map_get(state->matcher->matchers, key);
    tacc_assert(ASSERT_DIAG,
                candidates != NULL,
                "no suitable matcher found for %s",
                key);

    statement = NULL;
    for (i = 0; i < tacc_asm_candidate_list_len(candidates->content->list);
         i = i + 1) {
        saved_src = iter->src;
        candidate = tacc_asm_candidate_list_get(candidates->content->list, i);
        statement = tacc_asm_try_match(candidate->content, iter, state);
        if (statement != NULL) {
            break;
        }
        iter->src = saved_src;
    }
    return statement;
}

void tacc_asm_form(struct tacc_asm_matcher *matcher,
                   const char *key,
                   const char *template,
                   ...) {
    va_list parts;

    va_start(parts, template);
    tacc_asm_vform(matcher, key, template, parts);
    va_end(parts);
}

static const char *tacc_asm_strtok_from_template(const char *template,
                                                 size_t *i) {
    const char *start;
    const char *end;
    char *tok;
    char *tok_end;
    char start_char;
    size_t tok_length;

    start = template + (*i);
    start_char = *start;
    if (tacc_is_labelic(start_char)) {
        end = start;
        while (tacc_is_labelic(*end)) {
            end = end + 1;
        }
        tok_length = (size_t) (end - start);
    } else {
        tok_length = 1;
    }

    tok = tacc_malloc(sizeof(char) * (tok_length + 1));
    strncpy(tok, start, tok_length);
    *i = (*i) + tok_length;
    tok_end = tok + tok_length;
    *tok_end = 0;

    return tok;
}

void tacc_asm_vform(struct tacc_asm_matcher *matcher,
                    const char *key,
                    const char *template,
                    va_list parts) {
    struct tacc_asm_candidate *cand;
    struct tacc_asm_match_action *action;
    struct tacc_asm_candidates_map_entry *map_entry;
    struct tacc_asm_candidates *candidates;
    const char *template_pos;
    const char *in_str;
    uint32_t in_imm32;
    char template_ch;
    tacc_bool expect_linesep;
    size_t i;

    cand = tacc_asm_candidate_new();

    /*
     * '@' in key signals that this is a partial form and not an actual
     * instruction
     */
    expect_linesep = (*key) != '@';
    for (i = 0; i < strlen(template); i = i + 0 /* incremented within loop */) {
        template_pos = template + i;
        template_ch = *template_pos;
        if (template_ch == ' ') {
            i = i + 1;
            continue;
        }
        if (template_ch == '%') {
            i = i + 1;
            template_pos = template + i;
            template_ch = *template_pos;
            i = i + 1;

            if (template_ch == '?') {
                in_str = va_arg(parts, char *);
                action = tacc_asm_match_action_new();
                action->kind = ASMACT_SUB_FORM;
                action->field_name =
                    tacc_asm_strtok_from_template(template, &i);
                action->extra.str_tok = in_str;
                tacc_asm_match_action_list_push(cand->match_actions, action);
                continue;
            }
            if (template_ch == 'd') {
                in_imm32 = (uint32_t) va_arg(parts, int);
                action = tacc_asm_match_action_new();
                action->field_name =
                    tacc_asm_strtok_from_template(template, &i);
                action->kind = ASMACT_SET_IMM32;
                action->extra.imm32 = in_imm32;
                tacc_asm_match_action_list_push(cand->implicit_actions, action);
                continue;
            }
            if (template_ch == 'e') {
                in_imm32 = (uint32_t) va_arg(parts, int);
                action = tacc_asm_match_action_new();
                action->field_name =
                    tacc_asm_strtok_from_template(template, &i);
                action->kind = ASMACT_EXPR_OPTIONAL;
                action->extra.imm32 = in_imm32;
                tacc_asm_match_action_list_push(cand->match_actions, action);
                continue;
            }
            if (template_ch == 'E') {
                action = tacc_asm_match_action_new();
                action->field_name =
                    tacc_asm_strtok_from_template(template, &i);
                action->kind = ASMACT_EXPR;
                tacc_asm_match_action_list_push(cand->match_actions, action);
                continue;
            }
            if (template_ch == 's') {
                in_str = va_arg(parts, char *);
                action = tacc_asm_match_action_new();
                action->kind = ASMACT_STRTOK;
                action->extra.str_tok = in_str;
                action->extra_owned = 0;
                tacc_asm_match_action_list_push(cand->match_actions, action);
                continue;
            }
            if (template_ch == '$') {
                expect_linesep = 0;
                continue;
            }
            tacc_assert(ASSERT_ICE,
                        template_ch == '%',
                        "bad character in tacc_asm_vform()");
            /* point i back at % */
            i = i - 1;
        }
        action = tacc_asm_match_action_new();
        action->kind = ASMACT_STRTOK;
        action->extra.str_tok = tacc_asm_strtok_from_template(template, &i);
        action->extra_owned = 1;
        tacc_asm_match_action_list_push(cand->match_actions, action);
    }
    if (expect_linesep) {
        action = tacc_asm_match_action_new();
        action->kind = ASMACT_EXPECT_LINESEP;
        tacc_asm_match_action_list_push(cand->match_actions, action);
    }

    map_entry = tacc_asm_candidates_map_get(matcher->matchers, key);
    if (map_entry != NULL) {
        candidates = map_entry->content;
    } else {
        candidates = tacc_asm_candidates_new();
        candidates->key = tacc_dynstring_new();
        tacc_dynstring_concat(candidates->key, key);
        tacc_asm_candidates_map_insert(matcher->matchers, candidates);
    }
    tacc_asm_candidate_list_push(candidates->list, cand);
}

uint32_t tacc_asm_stmt_get_i32(struct tacc_asm_statement *stmt,
                               const char *index) {
    struct tacc_asm_statement_part_map_entry *entry;

    entry = tacc_asm_statement_part_map_get(stmt->parts, index);
    tacc_assert(ASSERT_ICE,
                entry->content->kind == ASMPART_IMM32,
                "didn't get imm32 at %d",
                index);

    return entry->content->extra.imm32;
}

tacc_bool tacc_asm_stmt_is_symbol(struct tacc_asm_statement *stmt,
                                  const char *index) {
    struct tacc_asm_statement_part_map_entry *entry;

    entry = tacc_asm_statement_part_map_get(stmt->parts, index);
    return entry->content->kind == ASMPART_SYMBOL;
}

tacc_bool tacc_asm_stmt_is_sub(struct tacc_asm_statement *stmt,
                               const char *index) {
    struct tacc_asm_statement_part_map_entry *entry;

    entry = tacc_asm_statement_part_map_get(stmt->parts, index);
    return entry->content->kind == ASMPART_SUB_ELEMENT;
}

struct tacc_asm_symbol *
tacc_asm_stmt_get_symbol(struct tacc_asm_statement *stmt, const char *index) {
    struct tacc_asm_statement_part_map_entry *entry;

    entry = tacc_asm_statement_part_map_get(stmt->parts, index);
    tacc_assert(ASSERT_ICE,
                entry->content->kind == ASMPART_SYMBOL,
                "didn't get symbol at %d",
                index);

    return entry->content->extra.symbol;
}

struct tacc_asm_statement *
tacc_asm_stmt_get_sub(struct tacc_asm_statement *stmt, const char *index) {
    struct tacc_asm_statement_part_map_entry *entry;

    entry = tacc_asm_statement_part_map_get(stmt->parts, index);
    tacc_assert(ASSERT_ICE,
                entry->content->kind == ASMPART_SUB_ELEMENT,
                "didn't get subelement at %d",
                index);

    return entry->content->extra.sub_element;
}

static void tacc_asm_matcher_free(struct tacc_asm_matcher *matcher) {
    tacc_asm_candidates_map_free(matcher->matchers);
    tacc_free(matcher->matchers);
    tacc_free(matcher);
}

static void tacc_asm_state_free(struct tacc_asm_state *state) {
    tacc_asm_matcher_free(state->matcher);
    state->current_section = NULL;
    tacc_elf_free(state->elf);
    tacc_asm_label_state_map_free(state->numeric_labels);
    tacc_free(state->numeric_labels);
    tacc_free(state);
}

void tacc_asm_out8(struct tacc_asm_state *state, uint8_t data) {
    tacc_buf_w8(state->current_section->content, data);
}

void tacc_asm_emit_reloc_a(struct tacc_asm_state *state,
                           struct tacc_asm_symbol *symbol,
                           int32_t adjustment,
                           uint32_t reloc_type) {
    struct tacc_elf_symbol *sym;
    struct tacc_elf_relocation *reloc;

    sym =
        tacc_asm_resolve_symbol(state, tacc_dynstring_as_str(symbol->name), 0);
    reloc = tacc_elf_relocation_new();
    reloc->symbol = sym;
    reloc->reloc_type = reloc_type;
    reloc->addend = tacc_u64_new();
    reloc->modified_offset =
        (uint32_t) tacc_buf_len(state->current_section->content);
    tacc_u64_add_s32(reloc->addend, symbol->offset, adjustment);

    if (state->current_section->relocations == NULL) {
        state->current_section->relocations = tacc_elf_relocation_list_new();
    }
    tacc_elf_relocation_list_push(state->current_section->relocations, reloc);
}

void tacc_asm_emit_reloc(struct tacc_asm_state *state,
                         struct tacc_asm_symbol *symbol,
                         uint8_t reloc_type) {
    struct tacc_elf_symbol *sym;
    struct tacc_elf_relocation *reloc;

    sym =
        tacc_asm_resolve_symbol(state, tacc_dynstring_as_str(symbol->name), 0);
    reloc = tacc_elf_relocation_new();
    reloc->symbol = sym;
    reloc->reloc_type = reloc_type;
    reloc->addend = NULL;
    reloc->modified_offset =
        (uint32_t) tacc_buf_len(state->current_section->content);

    if (state->current_section->relocations == NULL) {
        state->current_section->relocations = tacc_elf_relocation_list_new();
    }
    tacc_elf_relocation_list_push(state->current_section->relocations, reloc);
}

void taas_assemble(struct tacc_file *in_file, FILE *out_file) {
    struct tacc_string *key;
    struct tacc_asm_target *target;
    struct tacc_file_iter *iter;
    struct tacc_asm_state *state;
    struct tacc_asm_statement *statement;
    char ch;

    target = tacc_asm_target_new();
    iter = tacc_file_iter_new_file(in_file);
    iter->hash_comments = target->hash_comments;
    iter->hash_comments_bol = target->hash_comments_bol;
    iter->at_comments = target->at_comments;
    iter->slash_2_comments = 0;
    iter->permit_splice = 0;

    state = tacc_asm_state_new();
    tacc_target_asm_init_matchers(state->matcher);

    while (1) {
        if (tacc_file_iter_is_eof(iter)) {
            break;
        }
        if (iter->hash_comments_bol) {
            if (tacc_file_iter_accept_ch(iter, '#')) {
                ch = tacc_file_iter_peek_ch(iter);
                while (ch != '\n') {
                    tacc_file_iter_consume_ch(iter);
                    ch = tacc_file_iter_peek_ch(iter);
                }
                continue;
            }
        }
        key = tacc_asm_find_key(state, iter);
        if (key != NULL) {
            if (tacc_dynstring_at(key, 0) == '.') {
                tacc_asm_match_directive(iter, key, state);
                tacc_dynstring_free(key);
                continue;
            }

            statement = tacc_asm_match(iter, tacc_dynstring_as_str(key), state);
            tacc_assert(ASSERT_DIAG,
                        statement != NULL,
                        "no matcher found for %s",
                        tacc_dynstring_as_str(key));
            tacc_target_asm_process_statement(statement, state);
            tacc_asm_statement_free(statement);

            tacc_dynstring_free(key);
            key = NULL;
        } else {
            /* only labels, or perhaps an empty line */
        }
    }

    tacc_elf_serialize(state->elf, out_file);

    tacc_free(target);
    tacc_file_iter_free(iter);
    tacc_asm_state_free(state);
}
