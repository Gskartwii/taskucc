#include "parse.h"
#include "3rdparty/floatscan.h"
#include "3rdparty/intscan.h"
#include "attribute.h"
#include "decl.h"
#include "dynarray.h"
#include "dynstring.h"
#include "expr.h"
#include "statement.h"
#include "tasku_pp.h"
#include "util.h"
#include <stdarg.h>
#include <string.h>

enum tacc_declaration_context {
    DECL_CONTEXT_TOP_LEVEL,
    DECL_CONTEXT_OLD_STYLE_PARAMS,
    DECL_CONTEXT_TYPE_NAME,
    DECL_CONTEXT_IN_BODY,
    DECL_CONTEXT_STRUCT_FIELD
};

MK_DYNHASH_OVER(tacc_untagged_ident_list,
                name->string,
                tacc_untagged_ident_list_entry,
                struct tacc_untagged_ident *,
                tacc_untagged_ident_list_new,
                tacc_untagged_ident_list_init,
                tacc_untagged_ident_list_get,
                tacc_untagged_ident_list_insert,
                tacc_untagged_ident_list_fill_count,
                tacc_untagged_ident_free,
                tacc_untagged_ident_list_free)

MK_DYNHASH_OVER(tacc_tagged_ident_list,
                name->string,
                tacc_tagged_ident_list_entry,
                struct tacc_tagged_ident *,
                tacc_tagged_ident_list_new,
                tacc_tagged_ident_list_init,
                tacc_tagged_ident_list_get,
                tacc_tagged_ident_list_insert,
                tacc_tagged_ident_list_fill_count,
                tacc_tagged_ident_free,
                tacc_tagged_ident_list_free)

MK_DYNARRAY_OVER(tacc_ident_scope_list,
                 tacc_ident_scope_list_entry,
                 struct tacc_ident_scope *,
                 tacc_ident_scope_list_new,
                 tacc_ident_scope_list_init,
                 tacc_ident_scope_list_get,
                 tacc_ident_scope_list_push,
                 tacc_ident_scope_list_pop,
                 tacc_ident_scope_list_len,
                 tacc_ident_scope_free,
                 tacc_ident_scope_list_free)

static void
tacc_parse_assert(struct tacc_tok_iter *iter, tacc_bool cond, char *msg, ...) {
    va_list va;
    struct tacc_tok_iter *cur_iter;

    va_start(va, msg);

    if (cond) {
        return;
    }
    if (!iter->file_iter->filename) {
        fprintf(stderr, "in #if %s:\n", iter->file_iter->src);
    } else {
        cur_iter = tacc_tok_iter_cur_iter(iter);
        fprintf(stderr, "in %s:\naround", cur_iter->file_iter->filename);
        tacc_tok_iter_dump_state(stderr, cur_iter);
    }
    fprintf(stderr, "\n");
    vfprintf(stderr, msg, va);
    fprintf(stderr, "\n");
    va_end(va);
    tacc_assert(ASSERT_DIAG, 0, "parse error");
}

static void tacc_parse_error(struct tacc_tok_iter *iter, char *msg, ...) {
    va_list va;
    struct tacc_tok_iter *cur_iter;

    va_start(va, msg);

    if (!iter->file_iter->filename) {
        fprintf(stderr, "in #if %s:\n", iter->file_iter->src);
    } else {
        cur_iter = tacc_tok_iter_cur_iter(iter);
        fprintf(stderr, "in %s:\naround", cur_iter->file_iter->filename);
        tacc_tok_iter_dump_state(stderr, cur_iter);
    }
    vfprintf(stderr, msg, va);
    va_end(va);
    fprintf(stderr, "\n");
    tacc_assert(ASSERT_DIAG, 0, "parse error");
}

static uint32_t tacc_parse_registry_intern(struct tacc_parse_registry *registry,
                                           struct tacc_string *string) {
    uint32_t pos;

    pos = (uint32_t) tacc_string_list_len(registry->interned_strings);
    tacc_string_list_push(registry->interned_strings, string);

    return pos;
}

static struct tacc_ident_scope *tacc_ident_scope_new(void) {
    struct tacc_ident_scope *scope;

    scope = tacc_malloc(sizeof(struct tacc_ident_scope));
    scope->untagged_idents = tacc_untagged_ident_list_new(0x1000);
    scope->tagged_idents = tacc_tagged_ident_list_new(0x1000);

    return scope;
}

static void
tacc_parse_registry_start_scope(struct tacc_parse_registry *registry) {
    struct tacc_ident_scope *scope;

    scope = tacc_ident_scope_new();
    tacc_ident_scope_list_push(registry->scopes, scope);
}

static void
tacc_parse_registry_end_scope(struct tacc_parse_registry *registry) {
    tacc_ident_scope_free(tacc_ident_scope_list_pop(registry->scopes));
}

static void
tacc_parse_registry_save_empty_scope(struct tacc_parse_registry *registry) {
    if (registry->pending_func_proto_scope == NULL) {
        registry->pending_func_proto_scope = tacc_ident_scope_new();
    }
}

static void tacc_parse_expr_bump_to_op1(struct tacc_expr *expr) {
    struct tacc_expr *new_expr;

    new_expr = tacc_expr_new();
    memcpy(new_expr, expr, sizeof(struct tacc_expr));
    tacc_expr_init(expr);
    expr->op1 = new_expr;
    expr->extra.int_literal = NULL;
    expr->extra.name_ref = 0;
    expr->extra.op_list = NULL;
    expr->extra.type = NULL;
}

static struct tacc_decl_type *tacc_parse_declaration_specifiers(
    struct tacc_tok_iter *iter,
    enum tacc_storage_class *storage_class_out,
    struct tacc_parse_registry *registry,
    struct tacc_attribute_list *inherit_attributes);

static struct tacc_untagged_ident *tacc_parse_registry_lookup_untagged(
    struct tacc_parse_registry *registry, char *name) {
    struct tacc_ident_scope_list_entry *scope_entry;
    struct tacc_untagged_ident_list_entry *ident_entry;
    struct tacc_ident_scope *scope;
    size_t i;
    size_t scope_len;

    scope_len = tacc_ident_scope_list_len(registry->scopes);
    for (i = 1; i <= scope_len; i = i + 1) {
        scope_entry =
            tacc_ident_scope_list_get(registry->scopes, scope_len - i);
        scope = scope_entry->content;
        ident_entry =
            tacc_untagged_ident_list_get(scope->untagged_idents, name);
        if (ident_entry != NULL) {
            return ident_entry->content;
        }
    }
    return NULL;
}

static struct tacc_tagged_ident *tacc_parse_registry_lookup_tagged(
    struct tacc_parse_registry *registry, char *name) {
    struct tacc_ident_scope_list_entry *scope_entry;
    struct tacc_tagged_ident_list_entry *ident_entry;
    struct tacc_ident_scope *scope;
    size_t i;
    size_t scope_len;

    scope_len = tacc_ident_scope_list_len(registry->scopes);
    for (i = 1; i <= scope_len; i = i + 1) {
        scope_entry =
            tacc_ident_scope_list_get(registry->scopes, scope_len - i);
        scope = scope_entry->content;
        ident_entry = tacc_tagged_ident_list_get(scope->tagged_idents, name);
        if (ident_entry != NULL) {
            return ident_entry->content;
        }
    }
    return NULL;
}

static tacc_bool tacc_parse_registry_tag_defined_here(
    struct tacc_parse_registry *registry, char *name) {
    struct tacc_ident_scope_list_entry *scope_entry;
    struct tacc_tagged_ident_list_entry *ident_entry;
    struct tacc_ident_scope *scope;

    scope_entry = tacc_ident_scope_list_get(
        registry->scopes, tacc_ident_scope_list_len(registry->scopes) - 1);
    scope = scope_entry->content;
    ident_entry = tacc_tagged_ident_list_get(scope->tagged_idents, name);
    if (ident_entry != NULL) {
        return 1;
    }
    return 0;
}

static tacc_bool tacc_parse_registry_ident_defined_here(
    struct tacc_parse_registry *registry, char *name) {
    struct tacc_ident_scope_list_entry *scope_entry;
    struct tacc_untagged_ident_list_entry *ident_entry;
    struct tacc_ident_scope *scope;

    scope_entry = tacc_ident_scope_list_get(
        registry->scopes, tacc_ident_scope_list_len(registry->scopes) - 1);
    scope = scope_entry->content;
    ident_entry = tacc_untagged_ident_list_get(scope->untagged_idents, name);
    if (ident_entry != NULL) {
        return 1;
    }
    return 0;
}

static tacc_bool
tacc_tok_is_decl_specifier(struct pp_tok *tok,
                           struct tacc_parse_registry *registry,
                           uint32_t previous_flags) {
    struct tacc_untagged_ident *ident_descriptor;

    if (tok->kind != TOK_IDENT) {
        return 0;
    }
    switch (tok->ident_kind) {
    case ID_ATTRIBUTE:
    case ID_AUTO:
    case ID_CHAR:
    case ID_CONST:
    case ID_DOUBLE:
    case ID_ENUM:
    case ID_EXTERN:
    case ID_FLOAT:
    case ID_INLINE:
    case ID_INT:
    case ID_LONG:
    case ID_REGISTER:
    case ID_RESTRICT:
    case ID_SHORT:
    case ID_SIGNED:
    case ID_STATIC:
    case ID_STRUCT:
    case ID_TYPEDEF:
    case ID_UNION:
    case ID_UNSIGNED:
    case ID_VOID:
    case ID_VOLATILE:
    case ID__BOOL:
    case ID__COMPLEX:
    case ID__IMAGINARY:
        return 1;
    case ID_OTHER:
        if ((previous_flags &
             ~((unsigned) (TYPEQUAL_CONST | TYPEQUAL_RESTRICT |
                           TYPEQUAL_VOLATILE | TYPESPEC_INLINE))) != 0) {
            return 0;
        }
        /* TODO: maybe make into keywords? */
        if (!strcmp(tacc_dynstring_as_str(tok->str), "__builtin_va_list") ||
            !strcmp(tacc_dynstring_as_str(tok->str), "__typeof") ||
            !strcmp(tacc_dynstring_as_str(tok->str), "__typeof__")) {
            return 1;
        }
        ident_descriptor = tacc_parse_registry_lookup_untagged(
            registry, tacc_dynstring_as_str(tok->str));
        if (ident_descriptor == NULL) {
            return 0;
        }
        return ident_descriptor->kind == UNTAGGED_IDENT_TYPEDEF;
    default:
        return 0;
    }
}

struct tacc_declarator *
tacc_parse_declarator(struct tacc_tok_iter *iter,
                      struct tacc_parse_registry *registry,
                      enum tacc_declaration_context context);

static struct tacc_type_name *tacc_parse_type_name(
    struct tacc_tok_iter *iter, struct tacc_parse_registry *registry) {
    struct tacc_type_name *type_name;
    enum tacc_storage_class storage_class;

    type_name = tacc_type_name_new();
    type_name->base_type =
        tacc_parse_declaration_specifiers(iter, &storage_class, registry, NULL);
    tacc_parse_assert(
        iter,
        storage_class == STORAGE_UNSPECIFIED,
        "storage class not permitted where type name is expected");
    type_name->type_extension =
        tacc_parse_declarator(iter, registry, DECL_CONTEXT_TYPE_NAME);

    return type_name;
}

static tacc_bool tacc_tok_non_kw_ident(struct pp_tok *tok) {
    return tok->kind == TOK_IDENT && tok->ident_kind == ID_OTHER;
}

/* cstr is owning */
static void tacc_parse_floatlit(char *cstr,
                                char *cstr_last,
                                struct tacc_expr *out_expr) {
    struct tacc_float_literal *literal;
    struct tacc_file_iter *iter;
    int precision;

    literal = tacc_float_literal_new();
    precision = 1;
    if (*cstr_last == 'f' || *cstr_last == 'F') {
        precision = 0;
        cstr_last = cstr_last - 1;
        literal->suffix_f = 1;
    } else if (*cstr_last == 'l' || *cstr_last == 'L') {
        precision = 2;
        cstr_last = cstr_last - 1;
        literal->suffix_l = 1;
    }

    iter = tacc_file_iter_new_str(cstr, cstr_last + 1);
    floatscan(iter, precision, literal->number);
    tacc_file_iter_free(iter);
    out_expr->kind = EX_FLOAT_LIT;
    out_expr->extra.float_literal = literal;
}

static void tacc_parse_numlit(struct pp_tok *tok, struct tacc_expr *out_expr) {
    struct tacc_int_literal *literal;
    char *cstr;
    char *cstr_orig;
    char *cstr_last;
    size_t len;
    unsigned int base;
    int count_l;
    tacc_bool specified_u;
    struct tacc_file_iter *iter;
    struct tacc_u64 limit;

    tacc_assert(ASSERT_ICE, tok->str != NULL, "need str to parse numlit");
    len = tacc_dynstring_len(tok->str);
    cstr = tacc_dynstring_take_str(tok->str);
    cstr_orig = cstr;
    tok = NULL;

    tacc_assert(ASSERT_ICE, len > 0, "invalid empty ppnumber");
    if (len == 1) {
        literal = tacc_int_literal_new();
        tacc_u64_add_u32(
            literal->number, literal->number, (uint32_t) (*cstr - '0'));
        tacc_free(cstr);
        out_expr->kind = EX_INT_LIT;
        out_expr->extra.int_literal = literal;
        return;
    }
    cstr_last = cstr + len - 1;

    if (strchr(cstr, '.') != NULL || strchr(cstr, 'p') != NULL) {
        tacc_parse_floatlit(cstr_orig, cstr_last, out_expr);
        return;
    }

    base = 10;
    if (*cstr == '0') {
        base = 8;
        cstr = cstr + 1;
        if (*cstr == 'x') {
            base = 16;
            cstr = cstr + 1;
        }
    }
    if (base != 16 &&
        (strchr(cstr, 'e') != NULL || strchr(cstr, 'f') != NULL)) {
        tacc_parse_floatlit(cstr_orig, cstr_last, out_expr);
        return;
    }

    specified_u = 0;
    count_l = 0;
    if (*cstr_last == 'U' || *cstr_last == 'u') {
        specified_u = 1;
        cstr_last = cstr_last - 1;
    }
    if (*cstr_last == 'l' || *cstr_last == 'L') {
        cstr_last = cstr_last - 1;
        count_l = 1;
        if (*cstr_last == 'l' || *cstr_last == 'L') {
            count_l = 2;
            cstr_last = cstr_last - 1;
        }
    }
    if (!specified_u && (*cstr_last == 'U' || *cstr_last == 'u')) {
        specified_u = 1;
        cstr_last = cstr_last - 1;
    }
    cstr_last = cstr_last + 1;
    *cstr_last = 0;

    iter = tacc_file_iter_new_str(cstr, cstr_last);

    literal = tacc_int_literal_new();
    limit.high = 0xFFFFFFFF;
    limit.low = 0xFFFFFFFF;
    intscan(iter, base, &limit, literal->number);

    iter->orig = cstr_orig;
    tacc_file_iter_free(iter);
    literal->base = base;
    if (count_l == 2) {
        literal->suffix_ll = 1;
    } else if (count_l == 1) {
        literal->suffix_l = 1;
    }
    literal->suffix_u = specified_u;
    out_expr->kind = EX_INT_LIT;
    out_expr->extra.int_literal = literal;
}

static char *tacc_parse_one_char(char *str, int *char_out) {
    char *str_tok;
    char piece;

    str_tok = str;
    piece = *str_tok;
    str_tok = str_tok + 1;
    if (piece != '\\') {
        *char_out = piece;
        return str_tok;
    }
    piece = *str_tok;
    str_tok = str_tok + 1;
    if (piece == '\\' || piece == '"' || piece == '\'' || piece == '?') {
        *char_out = piece;
        return str_tok;
    }
    if (piece == 'a') {
        *char_out = 7;
        return str_tok;
    }
    if (piece == 'b') {
        *char_out = 8;
        return str_tok;
    }
    if (piece == 'e') {
        *char_out = 27;
        return str_tok;
    }
    if (piece == 'f') {
        *char_out = 12;
        return str_tok;
    }
    if (piece == 'n') {
        *char_out = 10;
        return str_tok;
    }
    if (piece == 'r') {
        *char_out = 13;
        return str_tok;
    }
    if (piece == 't') {
        *char_out = 9;
        return str_tok;
    }
    if (piece == 'v') {
        *char_out = 11;
        return str_tok;
    }
    if (piece == 'x') {
        piece = *str_tok;
        str_tok = str_tok + 1;
        *char_out = (uint8_t) (tacc_hex_to_dec(piece) * 16);
        piece = *str_tok;
        str_tok = str_tok + 1;
        *char_out = (uint8_t) (tacc_hex_to_dec(piece) + *char_out);

        return str_tok;
    }
    tacc_assert(ASSERT_ICE, piece >= '0' && piece <= '7', "invalid escape");
    *char_out = (uint8_t) (piece - '0');
    piece = *str_tok;
    if (piece < '0' || piece > '7') {
        return str_tok;
    }
    str_tok = str_tok + 1;
    *char_out = (uint8_t) (8 * *char_out + (uint8_t) (piece - '0'));
    piece = *str_tok;
    if (piece < '0' || piece > '7') {
        return str_tok;
    }
    str_tok = str_tok + 1;
    *char_out = (uint8_t) (8 * *char_out + (uint8_t) (piece - '0'));
    piece = *str_tok;
    return str_tok;
}

static struct tacc_u64 *tacc_parse_charlit(struct pp_tok *tok) {
    struct tacc_u64 *u64;
    char *str;
    char *base_str;
    int one_char;

    tacc_assert(ASSERT_ICE, tok->str != NULL, "need str to parse charlit");
    str = tacc_dynstring_take_str(tok->str);
    base_str = str;
    u64 = tacc_u64_new();
    str = str + 1;
    while (*str != '\'') {
        tacc_u64_lsh_n(u64, u64, 8);
        str = tacc_parse_one_char(str, &one_char);
        u64->low = u64->low | ((uint32_t) one_char);
    }
    tacc_free(base_str);

    return u64;
}

static void tacc_parse_init_stringlit(struct tacc_expr *expr) {
    expr->extra.string_literal = tacc_dynstring_new();
}

static void tacc_parse_continue_stringlit(struct pp_tok *tok,
                                          struct tacc_string *string_out) {
    char *str_tok;
    int piece;

    str_tok = tacc_dynstring_as_str(tok->str);
    tacc_assert(ASSERT_ICE, (*str_tok) == '"', "invalid string literal");
    str_tok = str_tok + 1;

    while ((*str_tok) != '"') {
        str_tok = tacc_parse_one_char(str_tok, &piece);
        tacc_dynstring_push(string_out, (char) piece);
    }
}

static void tacc_parse_string_constant(struct tacc_tok_iter *iter,
                                       struct tacc_string *str_out) {
    struct pp_tok *tok;

    tok = tacc_tok_iter_peek(iter);
    tacc_parse_assert(
        iter, tok->kind == TOK_STRING, "expected string constant");
    tacc_parse_continue_stringlit(tok, str_out);
    tacc_pp_tok_free(tacc_tok_iter_next(iter));
    while (1) {
        tok = tacc_tok_iter_peek(iter);
        if (tok->kind != TOK_STRING) {
            break;
        }
        tacc_parse_continue_stringlit(tok, str_out);
        tacc_pp_tok_free(tacc_tok_iter_next(iter));
    }
}

static void tacc_parse_expr(struct tacc_parse_registry *registry,
                            struct tacc_tok_iter *iter,
                            struct tacc_expr *in_expr);

static void
tacc_parse_assignment_expression(struct tacc_parse_registry *registry,
                                 struct tacc_tok_iter *iter,
                                 struct tacc_expr *in_expr);

static void tacc_parse_expr_list(struct tacc_parse_registry *registry,
                                 struct tacc_tok_iter *iter,
                                 struct tacc_expr_list *list) {
    struct tacc_expr *expr;

    do {
        expr = tacc_expr_new();
        tacc_parse_assignment_expression(registry, iter, expr);
        tacc_expr_list_push(list, expr);
    } while (tacc_tok_iter_accept_tok(iter, TOK_COMMA));
}

struct tacc_expr *tacc_parse_new_assignment_expression(
    struct tacc_parse_registry *registry, struct tacc_tok_iter *iter);

static void tacc_parse_expr_postfix(struct tacc_parse_registry *registry,
                                    struct tacc_tok_iter *iter,
                                    struct tacc_expr *in_expr) {
    struct tacc_expr *expr;
    struct pp_tok *tok;
    struct tacc_expr_list *expr_list;
    struct tacc_untagged_ident *ident_entry;
    char *str;

    expr = in_expr;

    if (tacc_tok_iter_accept_tok(iter, TOK_LPAREN)) {
        tok = tacc_tok_iter_peek(iter);
        if (tacc_tok_is_decl_specifier(tok, iter->state->registry, 0)) {
            expr->kind = EX_COMPOUND_LIT;
            /* TODO */
            tacc_parse_assert(iter, 0, "todo compound literals");
        }
        tacc_parse_expr(registry, iter, expr);
        tacc_parse_assert(iter,
                          tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                          "unmatched lparen");
    } else {
        tok = tacc_tok_iter_peek(iter);
        if (tacc_tok_non_kw_ident(tok)) {
            str = tacc_dynstring_as_str(tok->str);
            if (!strcmp("__builtin_va_start", str)) {
                tacc_pp_tok_free(tacc_tok_iter_next(iter));
                expr->kind = EX_BUILTIN_VA_START;
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                                  "__builtin_va_start not followed by paren");
                expr->op1 =
                    tacc_parse_new_assignment_expression(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_COMMA),
                                  "__builtin_va_start takes two parameters");
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_IDENT),
                                  "__builtin_va_start takes two parameters");
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                                  "__builtin_va_start unclosed");
            } else if (!strcmp("__builtin_va_arg", str)) {
                tacc_pp_tok_free(tacc_tok_iter_next(iter));
                expr->kind = EX_BUILTIN_VA_ARG;
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                                  "__builtin_va_arg not followed by paren");
                expr->op1 =
                    tacc_parse_new_assignment_expression(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_COMMA),
                                  "__builtin_va_arg takes two parameters");
                expr->extra.type = tacc_parse_type_name(iter, registry);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                                  "__builtin_va_arg unclosed");
            } else if (!strcmp("__builtin_va_end", str)) {
                tacc_pp_tok_free(tacc_tok_iter_next(iter));
                expr->kind = EX_BUILTIN_VA_END;
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                                  "__builtin_va_end not followed by paren");
                expr->op1 =
                    tacc_parse_new_assignment_expression(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                                  "__builtin_va_end unclosed");
            } else if (!strcmp("__builtin_va_copy", str)) {
                tacc_pp_tok_free(tacc_tok_iter_next(iter));
                expr->kind = EX_BUILTIN_VA_COPY;
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                                  "__builtin_va_copy not followed by paren");
                expr->op1 =
                    tacc_parse_new_assignment_expression(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_COMMA),
                                  "__builtin_va_copy takes two parameters");
                expr->op2 =
                    tacc_parse_new_assignment_expression(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                                  "__builtin_va_copy unclosed");
            } else if (!strcmp("__FUNCTION__", str) ||
                       !strcmp("__func__", str)) {
                expr->kind = EX_NAME_OF_FUNC;
                tacc_pp_tok_free(tacc_tok_iter_next(iter));
            } else {
                expr->kind = EX_IDENT;
                tacc_parse_assert(
                    iter, tok->str != NULL, "need str to parse ident");
                ident_entry =
                    tacc_parse_registry_lookup_untagged(registry, str);
                tacc_assert(ASSERT_DIAG,
                            ident_entry != NULL,
                            "referenced ident not found: %s",
                            str);
                tacc_assert(
                    ASSERT_DIAG,
                    ident_entry->kind == UNTAGGED_IDENT_OBJECT ||
                        ident_entry->kind == UNTAGGED_IDENT_ENUMERATOR,
                    "primary expression doesn't refer to recognized object: %s",
                    str);
                expr->extra.name_ref = ident_entry->name_ref;
                tacc_pp_tok_free(tacc_tok_iter_next(iter));
            }
        } else if (tok->kind == TOK_PPNUM) {
            tacc_parse_numlit(tok, expr);
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
        } else if (tok->kind == TOK_STRING) {
            expr->kind = EX_STRING_LIT;
            tacc_parse_init_stringlit(expr);
            tacc_parse_string_constant(iter, expr->extra.string_literal);
        } else if (tok->kind == TOK_CHAR || tok->kind == TOK_WCHAR) {
            /* the parsing seems equivalent */
            expr->kind = EX_CHAR_LIT;
            expr->extra.char_literal = tacc_char_literal_new();
            expr->extra.char_literal->number = tacc_parse_charlit(tok);
            expr->extra.char_literal->is_wide = tok->kind == TOK_WCHAR;
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
        } else {
            tacc_parse_error(
                iter, "bad expression: %s", tacc_pp_to_string(tok));
        }
    }

    while (1) {
        if (tacc_tok_iter_accept_tok(iter, TOK_LBRACE)) {
            tacc_parse_expr_bump_to_op1(expr);
            expr->op2 = tacc_expr_new();
            expr->kind = EX_SUBSCRIPT;
            tacc_parse_expr(registry, iter, expr->op2);

            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RBRACE),
                              "unmatched lbrace");
        } else if (tacc_tok_iter_accept_tok(iter, TOK_LPAREN)) {
            tacc_parse_expr_bump_to_op1(expr);
            expr->kind = EX_CALL;

            if (!tacc_tok_iter_accept_tok(iter, TOK_RPAREN)) {
                expr_list = tacc_expr_list_new();
                expr->extra.op_list = expr_list;
                tacc_parse_expr_list(registry, iter, expr_list);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                                  "expected ) after argument list");
            }
        } else if (tacc_tok_iter_accept_tok(iter, TOK_DOT)) {
            tok = tacc_tok_iter_next(iter);
            tacc_parse_assert(
                iter, tok->kind == TOK_IDENT, "expected member name");
            tacc_parse_expr_bump_to_op1(expr);
            expr->kind = EX_MEMBER;
            tacc_parse_assert(iter, tok->str != NULL, "need str to parse dot");
            expr->extra.field_name = tacc_dynstring_clone(tok->str);
            tacc_pp_tok_free(tok);
            tok = NULL;
        } else if (tacc_tok_iter_accept_tok(iter, TOK_ARROW)) {
            tok = tacc_tok_iter_next(iter);
            tacc_parse_expr_bump_to_op1(expr);
            expr->kind = EX_PTR_MEMBER;
            tacc_parse_assert(
                iter, tok->kind == TOK_IDENT, "expected member name");
            tacc_parse_assert(
                iter, tok->str != NULL, "need str to parse arrow");
            expr->extra.field_name = tacc_dynstring_clone(tok->str);
            tacc_pp_tok_free(tok);
            tok = NULL;
        } else if (tacc_tok_iter_accept_tok(iter, TOK_PLUS_2)) {
            tacc_parse_expr_bump_to_op1(expr);
            expr->kind = EX_INCR_POST;
        } else if (tacc_tok_iter_accept_tok(iter, TOK_MINUS_2)) {
            tacc_parse_expr_bump_to_op1(expr);
            expr->kind = EX_DECR_POST;
        } else {
            break;
        }
    }
}

static void tacc_parse_expr_cast(struct tacc_parse_registry *registry,
                                 struct tacc_tok_iter *iter,
                                 struct tacc_expr *in_expr);

static struct tacc_expr *
tacc_parse_expr_unary(struct tacc_parse_registry *registry,
                      struct tacc_tok_iter *iter,
                      struct tacc_expr *in_expr) {
    struct tacc_expr *expr;
    struct tacc_expr *next_expr;
    struct pp_tok *tok;

    expr = in_expr;

    while (1) {
        if (tacc_tok_iter_accept_tok(iter, TOK_PLUS_2)) {
            expr->kind = EX_INCR_PRE;
        } else if (tacc_tok_iter_accept_tok(iter, TOK_MINUS_2)) {
            expr->kind = EX_DECR_PRE;
        } else if (tacc_tok_iter_accept_tok(iter, TOK_AMPERSAND)) {
            expr->kind = EX_ADDROF;
            next_expr = tacc_expr_new();
            expr->op1 = next_expr;
            tacc_parse_expr_cast(registry, iter, next_expr);
            return expr;
        } else if (tacc_tok_iter_accept_tok(iter, TOK_ASTERISK)) {
            expr->kind = EX_DEREF;
            next_expr = tacc_expr_new();
            expr->op1 = next_expr;
            tacc_parse_expr_cast(registry, iter, next_expr);
            return expr;
        } else if (tacc_tok_iter_accept_tok(iter, TOK_PLUS)) {
            expr->kind = EX_POS;
            next_expr = tacc_expr_new();
            expr->op1 = next_expr;
            tacc_parse_expr_cast(registry, iter, next_expr);
            return expr;
        } else if (tacc_tok_iter_accept_tok(iter, TOK_MINUS)) {
            expr->kind = EX_NEG;
            next_expr = tacc_expr_new();
            expr->op1 = next_expr;
            tacc_parse_expr_cast(registry, iter, next_expr);
            return expr;
        } else if (tacc_tok_iter_accept_tok(iter, TOK_TILDE)) {
            expr->kind = EX_BNOT;
            next_expr = tacc_expr_new();
            expr->op1 = next_expr;
            tacc_parse_expr_cast(registry, iter, next_expr);
            return expr;
        } else if (tacc_tok_iter_accept_tok(iter, TOK_EXCLAMATION)) {
            expr->kind = EX_NOT;
            next_expr = tacc_expr_new();
            expr->op1 = next_expr;
            tacc_parse_expr_cast(registry, iter, next_expr);
            return expr;
        } else if (tacc_tok_iter_accept_kw(iter, ID_SIZEOF)) {
            expr->kind = EX_SIZEOF;
            if (tacc_tok_iter_accept_tok(iter, TOK_LPAREN)) {
                tok = tacc_tok_iter_peek(iter);
                if (tacc_tok_is_decl_specifier(tok, iter->state->registry, 0)) {
                    expr->kind = EX_SIZEOF_TY;
                    expr->extra.type =
                        tacc_parse_type_name(iter, iter->state->registry);
                    tacc_parse_assert(
                        iter,
                        tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                        "expected ) in type-form sizeof");
                    return expr;
                } else {
                    tacc_tok_iter_deaccept_tok(iter, TOK_LPAREN);
                }
            }
        } else {
            tacc_parse_expr_postfix(registry, iter, expr);
            return expr;
        }

        next_expr = tacc_expr_new();
        expr->op1 = next_expr;
        expr = next_expr;
    }

    return expr;
}

static void tacc_parse_expr_cast(struct tacc_parse_registry *registry,
                                 struct tacc_tok_iter *iter,
                                 struct tacc_expr *in_expr) {
    struct pp_tok *tok;
    struct tacc_type_name *ty;
    struct tacc_expr *expr;

    expr = in_expr;

    if (tacc_tok_iter_accept_tok(iter, TOK_LPAREN)) {
        tok = tacc_tok_iter_peek(iter);
        if (tacc_tok_is_decl_specifier(tok, iter->state->registry, 0)) {
            ty = tacc_parse_type_name(iter, iter->state->registry);
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                              "expected ) to close (");
            tok = tacc_tok_iter_peek(iter);
            if (tok->kind == TOK_LBRACKET) {
                tacc_parse_assert(iter, 0, "todo: compound literals");
            }
            expr->kind = EX_CAST;
            expr->extra.type = ty;
            expr->op1 = tacc_expr_new();
            expr = expr->op1;

            tacc_parse_expr_cast(registry, iter, expr);

            return;
        } else {
            tacc_tok_iter_deaccept_tok(iter, TOK_LPAREN);
        }
    }
    tacc_parse_expr_unary(registry, iter, expr);
}

static tacc_bool tacc_tok_is_assigning(struct pp_tok *tok) {
    switch (tok->kind) {
    case TOK_MINUS_EQ:
    case TOK_AMPERSAND_EQ:
    case TOK_ASTERISK_EQ:
    case TOK_PLUS_EQ:
    case TOK_CIRCUMFLEX_EQ:
    case TOK_PIPE_EQ:
    case TOK_SLASH_EQ:
    case TOK_PERCENT_EQ:
    case TOK_LT_2_EQ:
    case TOK_GT_2_EQ:
    case TOK_EQ:
        return 1;
    default:
        return 0;
    }
}

static enum tacc_expr_kind tacc_tok_to_op(struct pp_tok *tok,
                                          struct tacc_tok_iter *iter) {
    switch (tok->kind) {
    case TOK_MINUS_EQ:
        return EX_SUB_ASSI;
    case TOK_AMPERSAND_EQ:
        return EX_BAND_ASSI;
    case TOK_ASTERISK_EQ:
        return EX_MUL_ASSI;
    case TOK_PLUS_EQ:
        return EX_ADD_ASSI;
    case TOK_CIRCUMFLEX_EQ:
        return EX_BXOR_ASSI;
    case TOK_PIPE_EQ:
        return EX_BOR_ASSI;
    case TOK_SLASH_EQ:
        return EX_DIV_ASSI;
    case TOK_PERCENT_EQ:
        return EX_REM_ASSI;
    case TOK_LT_2_EQ:
        return EX_LSH_ASSI;
    case TOK_GT_2_EQ:
        return EX_RSH_ASSI;
    case TOK_EQ:
        return EX_ASSI;
    case TOK_MINUS:
        return EX_SUB;
    case TOK_AMPERSAND:
        return EX_BAND;
    case TOK_AMPERSAND_2:
        return EX_AND;
    case TOK_ASTERISK:
        return EX_MUL;
    case TOK_PLUS:
        return EX_ADD;
    case TOK_EXCLAMATION_EQ:
        return EX_NE;
    case TOK_CIRCUMFLEX:
        return EX_BXOR;
    case TOK_PIPE:
        return EX_BOR;
    case TOK_PIPE_2:
        return EX_OR;
    case TOK_SLASH:
        return EX_DIV;
    case TOK_PERCENT:
        return EX_REM;
    case TOK_LT:
        return EX_LT;
    case TOK_LT_EQ:
        return EX_LE;
    case TOK_LT_2:
        return EX_SHL;
    case TOK_GT:
        return EX_GT;
    case TOK_GT_EQ:
        return EX_GE;
    case TOK_GT_2:
        return EX_SHR;
    case TOK_EQ_2:
        return EX_EQ;
    default:
        tacc_parse_assert(iter,
                          0,
                          "unknown operator to convert to op: %s",
                          tacc_pp_to_string(tok));
        return 0;
    }
}

enum tacc_expr_priority {
    PRIO_INVALID,
    PRIO_LOGICAL_OR,
    PRIO_LOGICAL_AND,
    PRIO_INCLUSIVE_OR,
    PRIO_EXCLUSIVE_OR,
    PRIO_AND,
    PRIO_EQUALITY,
    PRIO_RELATIONAL,
    PRIO_SHIFT,
    PRIO_ADDITIVE,
    PRIO_MULTIPLICATIVE,
    PRIO_CAST
};

static enum tacc_expr_priority tacc_tok_to_prio(struct pp_tok *tok) {
    switch (tok->kind) {
    case TOK_MINUS:
        return PRIO_ADDITIVE;
    case TOK_AMPERSAND:
        return PRIO_AND;
    case TOK_AMPERSAND_2:
        return PRIO_LOGICAL_AND;
    case TOK_ASTERISK:
        return PRIO_MULTIPLICATIVE;
    case TOK_PLUS:
        return PRIO_ADDITIVE;
    case TOK_EXCLAMATION_EQ:
        return PRIO_EQUALITY;
    case TOK_CIRCUMFLEX:
        return PRIO_EXCLUSIVE_OR;
    case TOK_PIPE:
        return PRIO_INCLUSIVE_OR;
    case TOK_PIPE_2:
        return PRIO_LOGICAL_OR;
    case TOK_SLASH:
        return PRIO_MULTIPLICATIVE;
    case TOK_PERCENT:
        return PRIO_MULTIPLICATIVE;
    case TOK_LT:
        return PRIO_RELATIONAL;
    case TOK_LT_EQ:
        return PRIO_RELATIONAL;
    case TOK_LT_2:
        return PRIO_SHIFT;
    case TOK_GT:
        return PRIO_RELATIONAL;
    case TOK_GT_EQ:
        return PRIO_RELATIONAL;
    case TOK_GT_2:
        return PRIO_SHIFT;
    case TOK_EQ_2:
        return PRIO_EQUALITY;
    default:
        return PRIO_INVALID;
    }
}

static void tacc_parse_expr_binary(struct tacc_parse_registry *registry,
                                   struct tacc_tok_iter *iter,
                                   struct tacc_expr *in_expr,
                                   enum tacc_expr_priority in_prio) {
    struct pp_tok *tok;
    struct tacc_expr *expr;
    enum tacc_expr_priority next_op_prio;

    expr = in_expr;
    while (1) {
        tok = tacc_tok_iter_peek(iter);
        if (tok->kind == TOK_EOF) {
            /* done */
            break;
        }
        next_op_prio = tacc_tok_to_prio(tok);
        if (next_op_prio == PRIO_INVALID) {
            /* not a binary operator */
            break;
        }
        if (next_op_prio < in_prio) {
            /* can only be part of an outer expression */
            break;
        }

        /* accepted the binary operator */
        tok = tacc_tok_iter_next(iter);
        tacc_parse_expr_bump_to_op1(expr);
        expr->kind = tacc_tok_to_op(tok, iter);
        tacc_pp_tok_free(tok);
        tok = NULL;

        expr->op2 = tacc_expr_new();

        /*
         * Binary operator must be followed by a cast-level expression.
         * Mind you, the subexpression here might not be the final subexpression
         * after lower tacc_parse_expr_binary.
         */
        tacc_parse_expr_cast(registry, iter, expr->op2);
        tacc_parse_expr_binary(registry, iter, expr->op2, next_op_prio + 1);

        /*
         * Keep outer expression in expr; it might be the op1
         * of the next expression.
         */
    }
}

static void tacc_parse_expr_conditional(struct tacc_parse_registry *registry,
                                        struct tacc_tok_iter *iter,
                                        struct tacc_expr *in_expr) {
    struct tacc_expr *expr;

    expr = in_expr;
    while (1) {
        tacc_parse_expr_binary(registry, iter, expr, PRIO_LOGICAL_OR);
        if (!tacc_tok_iter_accept_tok(iter, TOK_QUESTION)) {
            break;
        }
        tacc_parse_expr_bump_to_op1(expr);
        expr->kind = EX_SELECT;
        expr->op2 = tacc_expr_new();
        expr->op3 = tacc_expr_new();
        tacc_parse_expr(registry, iter, expr->op2);
        tacc_parse_assert(iter,
                          tacc_tok_iter_accept_tok(iter, TOK_COLON),
                          "expected : in conditional expression");
        expr = expr->op3;

        /* kickstart */
        tacc_parse_expr_cast(registry, iter, expr);
    }
}

static void
tacc_parse_assignment_expression(struct tacc_parse_registry *registry,
                                 struct tacc_tok_iter *iter,
                                 struct tacc_expr *in_expr) {
    struct tacc_expr *expr;
    struct pp_tok *tok;

    expr = in_expr;

    tacc_parse_expr_cast(registry, iter, expr);
    tok = tacc_tok_iter_peek(iter);
    while (tacc_tok_is_assigning(tok)) {
        tacc_parse_assert(
            iter, expr->kind != EX_CAST, "can't assign to non-lvalue");
        tok = tacc_tok_iter_next(iter);
        tacc_parse_expr_bump_to_op1(expr);
        expr->kind = tacc_tok_to_op(tok, iter);
        tacc_pp_tok_free(tok);
        tok = NULL;

        expr->op2 = tacc_expr_new();
        expr = expr->op2;
        tacc_parse_expr_cast(registry, iter, expr);

        tok = tacc_tok_iter_peek(iter);
    }
    tacc_parse_expr_conditional(registry, iter, expr);
}

static void tacc_parse_expr(struct tacc_parse_registry *registry,
                            struct tacc_tok_iter *iter,
                            struct tacc_expr *in_expr) {
    struct tacc_expr *expr;
    expr = in_expr;

    while (1) {
        tacc_parse_assignment_expression(registry, iter, expr);
        if (!tacc_tok_iter_accept_tok(iter, TOK_COMMA)) {
            break;
        }
        tacc_parse_expr_bump_to_op1(expr);
        expr->kind = EX_COMMA;
        expr->op2 = tacc_expr_new();
        expr = expr->op2;
    }
}

struct tacc_expr *tacc_parse_new_expr(struct tacc_parse_registry *registry,
                                      struct tacc_tok_iter *iter) {
    struct tacc_expr *to_parse;

    to_parse = tacc_expr_new();
    tacc_parse_expr(registry, iter, to_parse);

    return to_parse;
}

struct tacc_expr *tacc_parse_new_assignment_expression(
    struct tacc_parse_registry *registry, struct tacc_tok_iter *iter) {
    struct tacc_expr *to_parse;

    to_parse = tacc_expr_new();
    tacc_parse_assignment_expression(registry, iter, to_parse);

    return to_parse;
}

static struct tacc_expr *tacc_parse_new_constant_expression(
    struct tacc_parse_registry *registry, struct tacc_tok_iter *iter) {
    struct tacc_expr *to_parse;

    to_parse = tacc_expr_new();
    tacc_parse_expr_cast(registry, iter, to_parse);
    /* grammatically equivalent to constant expression */
    tacc_parse_expr_conditional(registry, iter, to_parse);

    return to_parse;
}

static struct tacc_ast *tacc_ast_new(void) {
    struct tacc_ast *ast;

    ast = tacc_malloc(sizeof(struct tacc_ast));
    ast->declarations = tacc_decl_list_new();

    return ast;
}

static void tacc_parse_skip_qualifiers(struct tacc_tok_iter *iter) {
    while (1) {
        if (!tacc_tok_iter_accept_kw(iter, ID_CONST) &&
            !tacc_tok_iter_accept_kw(iter, ID_RESTRICT) &&
            !tacc_tok_iter_accept_kw(iter, ID_VOLATILE)) {
            break;
        }
    }
}

static void tacc_parse_registry_add_tagged(struct tacc_parse_registry *registry,
                                           uint32_t name_ref,
                                           enum tacc_tagged_ident_kind kind) {
    struct tacc_ident_scope_list_entry *scope_entry;
    struct tacc_tagged_ident_list_entry *existing_entry;
    struct tacc_tagged_ident *ident_descriptor;
    struct tacc_ident_scope *scope;
    struct tacc_string_list_entry *str_entry;

    scope_entry = tacc_ident_scope_list_get(
        registry->scopes, tacc_ident_scope_list_len(registry->scopes) - 1);
    scope = scope_entry->content;

    str_entry = tacc_string_list_get(registry->interned_strings, name_ref);
    existing_entry = tacc_tagged_ident_list_get(
        scope->tagged_idents, tacc_dynstring_as_str(str_entry->content));
    if (existing_entry != NULL) {
        tacc_assert(ASSERT_DIAG,
                    kind == existing_entry->content->kind,
                    "name %s redeclared as different kind of tag",
                    tacc_dynstring_as_str(str_entry->content));
        /* later pass will detect redefinitions */
    }

    ident_descriptor = tacc_malloc(sizeof(struct tacc_untagged_ident));
    ident_descriptor->kind = kind;
    ident_descriptor->name = str_entry->content;
    ident_descriptor->name_ref = name_ref;
    tacc_tagged_ident_list_insert(scope->tagged_idents, ident_descriptor);
}

static void
tacc_parse_registry_add_variable(struct tacc_parse_registry *registry,
                                 uint32_t name_ref,
                                 enum tacc_untagged_ident_kind kind) {
    struct tacc_ident_scope_list_entry *scope_entry;
    struct tacc_untagged_ident_list_entry *existing_entry;
    struct tacc_untagged_ident *ident_descriptor;
    struct tacc_ident_scope *scope;
    struct tacc_string_list_entry *str_entry;

    scope_entry = tacc_ident_scope_list_get(
        registry->scopes, tacc_ident_scope_list_len(registry->scopes) - 1);
    scope = scope_entry->content;

    str_entry = tacc_string_list_get(registry->interned_strings, name_ref);
    existing_entry = tacc_untagged_ident_list_get(
        scope->untagged_idents, tacc_dynstring_as_str(str_entry->content));
    if (existing_entry != NULL) {
        tacc_assert(ASSERT_DIAG,
                    kind == existing_entry->content->kind,
                    "name %s redeclared as different kind of identifier",
                    tacc_dynstring_as_str(str_entry->content));
        tacc_assert(ASSERT_DIAG,
                    kind != UNTAGGED_IDENT_ENUMERATOR,
                    "enumerator %s redeclared",
                    tacc_dynstring_as_str(str_entry->content));
    }

    ident_descriptor = tacc_malloc(sizeof(struct tacc_untagged_ident));
    ident_descriptor->kind = kind;
    ident_descriptor->name = str_entry->content;
    ident_descriptor->name_ref = name_ref;
    tacc_untagged_ident_list_insert(scope->untagged_idents, ident_descriptor);
}

static void tacc_parse_enumerator_list(struct tacc_parse_registry *registry,
                                       struct tacc_enumerator_list *out_list,
                                       struct tacc_tok_iter *iter) {
    struct tacc_string *enumerator_name;
    struct pp_tok *tok;
    struct tacc_enumerator *enumerator;

    while (!tacc_tok_iter_accept_tok(iter, TOK_RBRACKET)) {
        tok = tacc_tok_iter_next(iter);
        tacc_parse_assert(iter,
                          tok->kind == TOK_IDENT && tok->ident_kind == ID_OTHER,
                          "expected enumerator name");
        enumerator = tacc_enumerator_new();
        enumerator_name = tacc_dynstring_clone(tok->str);
        tacc_pp_tok_free(tok);
        tok = NULL;

        if (tacc_tok_iter_accept_tok(iter, TOK_EQ)) {
            enumerator->value =
                tacc_parse_new_constant_expression(registry, iter);
        }
        enumerator->name_ref =
            tacc_parse_registry_intern(registry, enumerator_name);
        tacc_parse_registry_add_variable(
            registry, enumerator->name_ref, UNTAGGED_IDENT_ENUMERATOR);
        tacc_enumerator_list_push(out_list, enumerator);

        if (!tacc_tok_iter_accept_tok(iter, TOK_COMMA)) {
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RBRACKET),
                              "expected } to close enumerator list");
            break;
        }
    }
}

static void tacc_parse_registry_add_typedef(
    struct tacc_parse_registry *registry, struct tacc_declarator *declarator) {
    tacc_parse_registry_add_variable(
        registry, tacc_declarator_name(declarator), UNTAGGED_IDENT_TYPEDEF);
}

static struct tacc_struct_declarator *tacc_parse_struct_declarator(
    struct tacc_tok_iter *iter, struct tacc_parse_registry *registry) {
    struct tacc_struct_declarator *declarator;

    declarator = tacc_struct_declarator_new();
    if (tacc_tok_iter_accept_tok(iter, TOK_COLON)) {
        declarator->bitfield_size =
            tacc_parse_new_constant_expression(registry, iter);
        return declarator;
    }

    declarator->underlying =
        tacc_parse_declarator(iter, registry, DECL_CONTEXT_STRUCT_FIELD);
    if (tacc_tok_iter_accept_tok(iter, TOK_COLON)) {
        declarator->bitfield_size =
            tacc_parse_new_constant_expression(registry, iter);
    }

    return declarator;
}

static void tacc_parse_struct_decl_list(struct tacc_struct_decl_list *out_list,
                                        struct tacc_tok_iter *iter,
                                        struct tacc_parse_registry *registry) {
    struct tacc_struct_decl *field_list;
    struct tacc_struct_declarator *declarator;
    enum tacc_storage_class storage_class;

    while (!tacc_tok_iter_accept_tok(iter, TOK_RBRACKET)) {
        field_list = tacc_struct_decl_new();
        field_list->base_type = tacc_parse_declaration_specifiers(
            iter, &storage_class, registry, NULL);
        tacc_parse_assert(
            iter,
            storage_class == STORAGE_UNSPECIFIED,
            "cannot specify storage class for struct/union fields");

        if (!tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON)) {
            while (1) {
                declarator = tacc_parse_struct_declarator(iter, registry);

                tacc_struct_declarator_list_push(field_list->declarators,
                                                 declarator);
                if (tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON)) {
                    break;
                }
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_COMMA),
                                  "expected , or ; in struct declarator list");
            }
        }
        tacc_struct_decl_list_push(out_list, field_list);
    }
}

static void tacc_parse_tagged(enum pp_ident_kind kind,
                              struct tacc_decl_type *out_type,
                              struct tacc_tok_iter *iter,
                              struct tacc_parse_registry *registry) {
    struct pp_tok *tok;
    struct tacc_string *tag_name;
    uint32_t name_ref;
    enum tacc_tagged_ident_kind tag_kind;
    struct tacc_tagged_ident *existing;

    tok = tacc_tok_iter_peek(iter);

    if (tok->kind == TOK_IDENT && tok->ident_kind == ID_OTHER) {
        tok = tacc_tok_iter_next(iter);
        if (kind == ID_ENUM) {
            out_type->extra.enumerators = NULL;
        } else {
            out_type->extra.struct_fields = NULL;
        }
        tag_name = tacc_dynstring_clone(tok->str);
        tacc_pp_tok_free(tok);
        tok = tacc_tok_iter_peek(iter);
    } else {
        tag_name = NULL;
        out_type->name_ref = 0;
    }

    if (tok->kind == TOK_LBRACKET) {
        /* spawn a new type that is incomplete */
        tacc_pp_tok_free(tacc_tok_iter_next(iter));
        if (tag_name == NULL) {
            name_ref = 0;
        } else if (tacc_parse_registry_tag_defined_here(
                       registry, tacc_dynstring_as_str(tag_name))) {
            /*
             * Tag defined in this very scope, by way of forward declaration.
             * Bind to it.
             */
            existing = tacc_parse_registry_lookup_tagged(
                registry, tacc_dynstring_as_str(tag_name));
            name_ref = existing->name_ref;
            tacc_dynstring_free(tag_name);
            tag_name = NULL;
        } else {
            name_ref = tacc_parse_registry_intern(registry, tag_name);
            if (kind == ID_ENUM) {
                tag_kind = TAGGED_IDENT_ENUM;
            } else if (kind == ID_UNION) {
                tag_kind = TAGGED_IDENT_UNION;
            } else {
                tag_kind = TAGGED_IDENT_STRUCT;
            }
            tacc_parse_registry_add_tagged(registry, name_ref, tag_kind);
        }
        out_type->name_ref = name_ref;

        if (kind == ID_ENUM) {
            out_type->extra.enumerators = tacc_enumerator_list_new();
            tacc_parse_enumerator_list(
                registry, out_type->extra.enumerators, iter);
        } else {
            out_type->extra.struct_fields = tacc_struct_decl_list_new();
            tacc_parse_struct_decl_list(
                out_type->extra.struct_fields, iter, registry);
        }
    } else {
        /*
         * bind to existing type if possible, else spawn a new type
         */
        tacc_parse_assert(
            iter, tag_name != NULL, "anonymous struct without definition");
        existing = tacc_parse_registry_lookup_tagged(
            registry, tacc_dynstring_as_str(tag_name));
        if (existing != NULL) {
            out_type->name_ref = existing->name_ref;
            tacc_dynstring_free(tag_name);
            tag_name = NULL;
        } else {
            tacc_assert(ASSERT_DIAG,
                        kind != ID_ENUM,
                        "forward declaration of enum %s",
                        tacc_dynstring_as_str(tag_name));
            name_ref = tacc_parse_registry_intern(registry, tag_name);
            if (kind == ID_UNION) {
                tag_kind = TAGGED_IDENT_UNION;
            } else {
                tag_kind = TAGGED_IDENT_STRUCT;
            }
            tacc_parse_registry_add_tagged(registry, name_ref, tag_kind);
            out_type->name_ref = name_ref;
        }
    }
}

static void tacc_parse_attributes(struct tacc_attribute_list *to,
                                  struct tacc_tok_iter *iter,
                                  struct tacc_parse_registry *registry) {
    struct pp_tok *tok;
    struct tacc_attribute *attr;

    TACC_UNUSED(registry);

    while (tacc_tok_iter_accept_kw(iter, ID_ATTRIBUTE)) {
        tacc_parse_assert(iter,
                          tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                          "expected ( to start attributes");
        tacc_parse_assert(iter,
                          tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                          "expected ( to start attributes");

        while (1) {
            tok = tacc_tok_iter_next(iter);
            if (tok->kind != TOK_IDENT || tok->ident_kind != ID_OTHER) {
                break;
            }
            attr = tacc_attribute_new();
            if (!strcmp("format", tacc_dynstring_as_str(tok->str))) {
                attr->kind = ATTR_FORMAT;
                attr->extra.format = tacc_attribute_format_new();
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                                  "expected ( in format attribute");

                tacc_pp_tok_free(tok);
                tok = tacc_tok_iter_next(iter);
                tacc_parse_assert(
                    iter, tok->kind == TOK_IDENT, "expected format archetype");
                attr->extra.format->archetype = tacc_dynstring_clone(tok->str);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_COMMA),
                                  "expected , in format attribute");
                attr->extra.format->format_str_place =
                    tacc_parse_new_constant_expression(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_COMMA),
                                  "expected , in format attribute");
                attr->extra.format->args_at =
                    tacc_parse_new_constant_expression(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                                  "expected ) in format attribute");
            } else if (!strcmp("noreturn", tacc_dynstring_as_str(tok->str))) {
            } else if (!strcmp("aligned", tacc_dynstring_as_str(tok->str))) {
                attr->kind = ATTR_ALIGNED;
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                                  "expected ( in format attribute");
                attr->extra.expr =
                    tacc_parse_new_constant_expression(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                                  "expected ) in format attribute");
            } else {
                tacc_parse_assert(iter,
                                  0,
                                  "unrecognized attribute: %s",
                                  tacc_dynstring_as_str(tok->str));
            }
            tacc_attribute_list_push(to, attr);
            tacc_pp_tok_free(tok);
            attr = NULL;
            tok = NULL;
            if (!tacc_tok_iter_accept_tok(iter, TOK_COMMA)) {
                break;
            }
        }

        tacc_parse_assert(iter,
                          tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                          "expected ) to end attributes");
        tacc_parse_assert(iter,
                          tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                          "expected ) to end attributes");
    }
}

#define ENSURE_ONE(flag)                                               \
    tacc_parse_assert(                                                 \
        iter, (type_flags & flag) == 0, "unexpected: %s\n", tok->str); \
    type_flags = type_flags | flag

static struct tacc_decl_type *tacc_parse_declaration_specifiers(
    struct tacc_tok_iter *iter,
    enum tacc_storage_class *storage_class_out,
    struct tacc_parse_registry *registry,
    struct tacc_attribute_list *inherit_attributes) {
    enum tacc_storage_class storage_class;
    uint32_t type_flags;
    struct pp_tok *tok;
    struct tacc_decl_type *out_type;
    struct tacc_untagged_ident *ident_descriptor;
    tacc_bool tok_handled;

    type_flags = 0;
    storage_class = STORAGE_UNSPECIFIED;

    out_type = tacc_malloc(sizeof(struct tacc_decl_type));
    out_type->name_ref = 0;
    if (inherit_attributes != NULL) {
        out_type->attributes = inherit_attributes;
    } else {
        out_type->attributes = tacc_attribute_list_new();
    }

    tok = tacc_tok_iter_peek(iter);
    do {
        tok_handled = 0;
        tacc_parse_assert(iter,
                          tacc_tok_is_decl_specifier(tok, registry, type_flags),
                          "expected declaration specifier");
        switch (tok->ident_kind) {
        case ID_ATTRIBUTE:
            tacc_parse_attributes(out_type->attributes, iter, registry);
            break;

        case ID_AUTO:
            tacc_parse_assert(iter,
                              storage_class == STORAGE_UNSPECIFIED,
                              "multiple storage classes given");
            storage_class = STORAGE_AUTO;
            break;
        case ID_REGISTER:
            tacc_parse_assert(iter,
                              storage_class == STORAGE_UNSPECIFIED,
                              "multiple storage classes given");
            storage_class = STORAGE_REGISTER;
            break;
        case ID_EXTERN:
            tacc_parse_assert(iter,
                              storage_class == STORAGE_UNSPECIFIED,
                              "multiple storage classes given");
            storage_class = STORAGE_EXTERN;
            break;
        case ID_STATIC:
            tacc_parse_assert(iter,
                              storage_class == STORAGE_UNSPECIFIED,
                              "multiple storage classes given");
            storage_class = STORAGE_STATIC;
            break;
        case ID_TYPEDEF:
            tacc_parse_assert(iter,
                              storage_class == STORAGE_UNSPECIFIED,
                              "multiple storage classes given");
            storage_class = STORAGE_TYPEDEF;
            break;

        case ID__COMPLEX:
            ENSURE_ONE(TYPESPEC_COMPLEX);
            break;
        case ID__IMAGINARY:
            ENSURE_ONE(TYPESPEC_IMAGINARY);
            break;

        case ID_RESTRICT:
            ENSURE_ONE(TYPEQUAL_RESTRICT);
            break;
        case ID_CONST:
            ENSURE_ONE(TYPEQUAL_CONST);
            break;
        case ID_VOLATILE:
            ENSURE_ONE(TYPEQUAL_VOLATILE);
            break;
        case ID_INLINE:
            ENSURE_ONE(TYPESPEC_INLINE);
            break;

        case ID_ENUM:
            ENSURE_ONE(TYPESPEC_ENUM);

            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            tacc_parse_tagged(ID_ENUM, out_type, iter, registry);
            tok = tacc_tok_iter_peek(iter);
            tok_handled = 1;
            break;
        case ID_STRUCT:
            ENSURE_ONE(TYPESPEC_STRUCT);

            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            tacc_parse_tagged(ID_STRUCT, out_type, iter, registry);
            tok = tacc_tok_iter_peek(iter);
            tok_handled = 1;
            break;
        case ID_UNION:
            ENSURE_ONE(TYPESPEC_UNION);

            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            tacc_parse_tagged(ID_UNION, out_type, iter, registry);
            tok = tacc_tok_iter_peek(iter);
            tok_handled = 1;
            break;

        case ID_CHAR:
            ENSURE_ONE(TYPESPEC_CHAR);
            break;
        case ID_DOUBLE:
            ENSURE_ONE(TYPESPEC_DOUBLE);
            break;
        case ID_FLOAT:
            ENSURE_ONE(TYPESPEC_FLOAT);
            break;
        case ID_INT:
            ENSURE_ONE(TYPESPEC_INT);
            break;
        case ID_LONG:
            tacc_parse_assert(
                iter, (type_flags & TYPESPEC_LONG_2) == 0, "unexpected: long");
            if (type_flags & TYPESPEC_LONG) {
                type_flags = (type_flags & ~((unsigned) TYPESPEC_LONG)) |
                             TYPESPEC_LONG_2;
            } else {
                type_flags = type_flags | TYPESPEC_LONG;
            }
            break;
        case ID_SHORT:
            ENSURE_ONE(TYPESPEC_SHORT);
            break;
        case ID_SIGNED:
            ENSURE_ONE(TYPESPEC_SIGNED);
            break;
        case ID_UNSIGNED:
            ENSURE_ONE(TYPESPEC_UNSIGNED);
            break;

        case ID_VOID:
            ENSURE_ONE(TYPESPEC_VOID);
            break;
        case ID__BOOL:
            ENSURE_ONE(TYPESPEC_BOOL);
            break;
        case ID_OTHER:
            if (!strcmp("__builtin_va_list", tacc_dynstring_as_str(tok->str))) {
                ENSURE_ONE(TYPESPEC_BUILTIN);
                out_type->extra.builtin_type = BUILTINTY_VA_LIST;
                break;
            }
            if (!strcmp("__typeof__", tacc_dynstring_as_str(tok->str)) ||
                !strcmp("__typeof", tacc_dynstring_as_str(tok->str))) {
                ENSURE_ONE(TYPESPEC_TYPEOF);
                tacc_pp_tok_free(tacc_tok_iter_next(iter));
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                                  "expected ( after typeof");
                out_type->extra.expr = tacc_parse_new_expr(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                                  "expected ) after typeof(...");
                tok_handled = 1;
                tok = tacc_tok_iter_peek(iter);
                break;
            }
            ENSURE_ONE(TYPESPEC_TYPEDEF);
            ident_descriptor = tacc_parse_registry_lookup_untagged(
                registry, tacc_dynstring_as_str(tok->str));
            out_type->name_ref = ident_descriptor->name_ref;
            break;
        default:
            tacc_parse_assert(iter,
                              0,
                              "unsupported part of declaration: %s",
                              tacc_pp_to_string(tok));
        }
        if (!tok_handled) {
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            tok = tacc_tok_iter_peek(iter);
        }
    } while (tacc_tok_is_decl_specifier(tok, registry, type_flags));

    out_type->spec_qual_flags = type_flags;
    *storage_class_out = storage_class;

    return out_type;
}
#undef ENSURE_ONE

static void tacc_parse_name_list(struct tacc_tok_iter *iter,
                                 struct tacc_string_list *list) {
    struct pp_tok *tok;

    do {
        tok = tacc_tok_iter_next(iter);
        tacc_parse_assert(iter,
                          tok->kind == TOK_IDENT && tok->ident_kind == ID_OTHER,
                          "expected identifier in function parameter list");
        tacc_string_list_push(list, tacc_dynstring_clone(tok->str));
    } while (tacc_tok_iter_accept_tok(iter, TOK_COMMA));
}

static void tacc_parse_func_param_list(struct tacc_function_declarator *decl,
                                       struct tacc_tok_iter *iter,
                                       struct tacc_parse_registry *registry,
                                       tacc_bool maybe_def_function) {
    struct tacc_function_param *param;
    enum tacc_storage_class storage_class;
    uint32_t param_name;

    /*
     * Start temporary scope for the duration of this function parameter
     * list only. An equivalent scope will be re-filled in the function
     * body, if any.
     */
    tacc_parse_registry_start_scope(registry);

    decl->param_list_kind = FUNCPARAM_LIST;
    decl->param_list.modern_params = tacc_function_param_list_new();

    do {
        if (tacc_tok_iter_accept_tok(iter, TOK_DOT_3)) {
            decl->param_list_kind = FUNCPARAM_LIST_VARARG;
            break;
        }
        param = tacc_function_param_new();
        param->base_type = tacc_parse_declaration_specifiers(
            iter, &storage_class, registry, NULL);
        tacc_parse_assert(iter,
                          storage_class == STORAGE_UNSPECIFIED ||
                              storage_class == STORAGE_REGISTER,
                          "invalid storage class for function parameter");
        param->decl =
            tacc_parse_declarator(iter, registry, DECL_CONTEXT_TYPE_NAME);

        param_name = tacc_declarator_name(param->decl);
        if (param_name != 0) {
            tacc_parse_registry_add_variable(
                registry, param_name, UNTAGGED_IDENT_OBJECT);
        }

        tacc_function_param_list_push(decl->param_list.modern_params, param);
    } while (tacc_tok_iter_accept_tok(iter, TOK_COMMA));

    if (registry->pending_func_proto_scope != NULL || !maybe_def_function) {
        tacc_parse_registry_end_scope(registry);
    } else {
        registry->pending_func_proto_scope =
            tacc_ident_scope_list_pop(registry->scopes);
    }
}

struct tacc_declarator *
tacc_parse_declarator(struct tacc_tok_iter *iter,
                      struct tacc_parse_registry *registry,
                      enum tacc_declaration_context context) {
    struct tacc_declarator *declarator;
    struct tacc_declarator *sub;
    struct tacc_untagged_ident *existing_declarator;
    size_t indirection_level;
    size_t i;
    struct pp_tok *tok;
    tacc_bool had_static;

    declarator = tacc_declarator_new();
    indirection_level = 0;

    while (tacc_tok_iter_accept_tok(iter, TOK_ASTERISK)) {
        indirection_level = indirection_level + 1;
        tacc_parse_skip_qualifiers(iter);
    }

    tok = tacc_tok_iter_peek(iter);
    if (tok->kind == TOK_IDENT) {
        tok = tacc_tok_iter_next(iter);

        i = 0;
        if (context != DECL_CONTEXT_STRUCT_FIELD) {
            if (tacc_parse_registry_ident_defined_here(
                    registry, tacc_dynstring_as_str(tok->str))) {
                existing_declarator = tacc_parse_registry_lookup_untagged(
                    registry, tacc_dynstring_as_str(tok->str));
                i = existing_declarator->name_ref;
            }
        }
        if (i == 0) {
            i = tacc_parse_registry_intern(registry,
                                           tacc_dynstring_clone(tok->str));
        }

        /*
         * Being a declarator, creates a new ident in this scope. The consumer
         * of this declaration should determine whether this is legal or if it
         * clashes.
         */
        declarator->kind = DECLARATOR_PLAIN;
        declarator->extra.name_ref = (uint32_t) i;

        tacc_pp_tok_free(tok);
        tok = NULL;
    } else if (tacc_tok_iter_accept_tok(iter, TOK_LPAREN)) {
        if ((context == DECL_CONTEXT_TYPE_NAME) &&
            tacc_tok_iter_accept_tok(iter, TOK_RPAREN)) {
            sub = tacc_declarator_new();
            sub->kind = DECLARATOR_ABSTRACT;
            declarator->kind = DECLARATOR_FUNC;
            declarator->extra.func_decl->sub_declarator = sub;
            declarator->extra.func_decl->param_list_kind = FUNCPARAM_EMPTY_LIST;
        } else {
            sub = tacc_parse_declarator(iter, registry, context);
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                              "expected ) in declarator");
            declarator->kind = DECLARATOR_SUB;
            declarator->extra.sub_declarator = sub;
        }
    } else {
        tacc_parse_assert(
            iter, context == DECL_CONTEXT_TYPE_NAME, "expected declarator");
        declarator->kind = DECLARATOR_ABSTRACT;
    }
    while (1) {
        if (tacc_tok_iter_accept_tok(iter, TOK_LPAREN)) {
            sub = declarator;
            declarator = tacc_declarator_new();
            declarator->kind = DECLARATOR_FUNC;
            declarator->extra.func_decl = tacc_function_declarator_new();
            declarator->extra.func_decl->sub_declarator = sub;
            if (tacc_tok_iter_accept_tok(iter, TOK_RPAREN)) {
                if (context == DECL_CONTEXT_TOP_LEVEL) {
                    tacc_parse_registry_save_empty_scope(registry);
                }
                declarator->extra.func_decl->param_list_kind =
                    FUNCPARAM_EMPTY_LIST;
                continue;
            }
            if (tacc_tok_iter_accept_kw(iter, ID_VOID)) {
                if (tacc_tok_iter_accept_tok(iter, TOK_RPAREN)) {
                    if (context == DECL_CONTEXT_TOP_LEVEL) {
                        tacc_parse_registry_save_empty_scope(registry);
                    }
                    declarator->extra.func_decl->param_list_kind =
                        FUNCPARAM_VOID;
                    continue;
                }
                tacc_tok_iter_deaccept_kw(iter, ID_VOID);
            }
            tok = tacc_tok_iter_peek(iter);
            if (!tacc_tok_is_decl_specifier(tok, registry, 0)) {
                /*
                 * only permissible in function definition, but don't check
                 * this yet
                 */
                if (context == DECL_CONTEXT_TOP_LEVEL) {
                    tacc_parse_registry_save_empty_scope(registry);
                }
                declarator->extra.func_decl->param_list_kind =
                    FUNCPARAM_OLD_STYLE_LIST;
                declarator->extra.func_decl->param_list.old_style_params =
                    tacc_string_list_new();
                tacc_parse_name_list(
                    iter,
                    declarator->extra.func_decl->param_list.old_style_params);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                                  "expected ) in function declarator");
                continue;
            }
            tacc_parse_func_param_list(declarator->extra.func_decl,
                                       iter,
                                       registry,
                                       context == DECL_CONTEXT_TOP_LEVEL);
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                              "expected ) in function declarator");
        } else if (tacc_tok_iter_accept_tok(iter, TOK_LBRACE)) {
            sub = declarator;
            declarator = tacc_declarator_new();
            declarator->kind = DECLARATOR_ARRAY;
            declarator->extra.arr_decl = tacc_array_declarator_new();
            declarator->extra.arr_decl->sub_declarator = sub;

            had_static = tacc_tok_iter_accept_kw(iter, ID_STATIC);
            tacc_parse_skip_qualifiers(iter);
            if (!had_static) {
                had_static = tacc_tok_iter_accept_kw(iter, ID_STATIC);
            }
            if (!had_static) {
                if (tacc_tok_iter_accept_tok(iter, TOK_ASTERISK)) {
                    declarator->extra.arr_decl->array_dim_kind =
                        ARRAYDIM_UNSPECIFIED_VLA;
                    tacc_parse_assert(
                        iter,
                        tacc_tok_iter_accept_tok(iter, TOK_RBRACE),
                        "expected ] in declarator");
                    continue;
                }
            }
            if (tacc_tok_iter_accept_tok(iter, TOK_RBRACE)) {
                declarator->extra.arr_decl->array_dim_kind =
                    ARRAYDIM_UNSPECIFIED;
                continue;
            }
            declarator->extra.arr_decl->array_dim_kind = ARRAYDIM_EXPR;
            declarator->extra.arr_decl->dim_expr =
                tacc_parse_new_assignment_expression(registry, iter);
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RBRACE),
                              "expected ] in declarator");
        } else {
            break;
        }
    }
    declarator->indirection_level = indirection_level;

    return declarator;
}

static struct tacc_compound_member *tacc_parse_compound_member(
    struct tacc_parse_registry *registry, struct tacc_tok_iter *iter);

static struct tacc_decl *
tacc_parse_new_decl(struct tacc_parse_registry *registry,
                    struct tacc_tok_iter *iter,
                    enum tacc_declaration_context context);

static struct tacc_statement *tacc_parse_statement(
    struct tacc_parse_registry *registry, struct tacc_tok_iter *iter) {
    struct tacc_statement *statement;
    struct pp_tok *tok;

    tok = tacc_tok_iter_peek(iter);
    statement = tacc_statement_new();

    if (tok->kind == TOK_SEMICOLON) {
        tacc_pp_tok_free(tacc_tok_iter_next(iter));
        statement->kind = STMT_NULL;
        return statement;
    }
    if (tok->kind == TOK_LBRACKET) {
        tacc_pp_tok_free(tacc_tok_iter_next(iter));
        statement->kind = STMT_COMPOUND;
        statement->extra.sub_statements = tacc_compound_member_list_new();
        tacc_parse_registry_start_scope(registry);
        while (!tacc_tok_iter_accept_tok(iter, TOK_RBRACKET)) {
            tacc_compound_member_list_push(
                statement->extra.sub_statements,
                tacc_parse_compound_member(registry, iter));
        }
        tacc_parse_registry_end_scope(registry);
        return statement;
    }
    if (tok->kind == TOK_IDENT) {
        switch (tok->ident_kind) {
        case ID_OTHER:
            tok = tacc_tok_iter_next(iter);
            if (tacc_tok_iter_accept_tok(iter, TOK_COLON)) {
                statement->kind = STMT_LABEL_NAMED;
                statement->extra.label.label = tacc_dynstring_clone(tok->str);
                tacc_pp_tok_free(tok);
                tok = NULL;

                statement->extra.label.inner =
                    tacc_parse_statement(registry, iter);
            } else {
                statement->kind = STMT_EXPRESSION;
                tacc_tok_iter_deaccept_pp_tok(iter, tok);
                statement->extra.expr = tacc_parse_new_expr(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON),
                                  "expected ; after expression statement");
            }
            return statement;
        case ID_CASE:
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            statement->kind = STMT_CASE;
            statement->extra.switch_case.expr =
                tacc_parse_new_constant_expression(registry, iter);
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_COLON),
                              "expected : after case expression");
            statement->extra.switch_case.inner =
                tacc_parse_statement(registry, iter);
            return statement;
        case ID_DEFAULT:
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            statement->kind = STMT_DEFAULT;
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_COLON),
                              "expected : after default");
            return statement;
        case ID_IF:
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            statement->kind = STMT_IF;
            statement->extra.if_stmt = tacc_if_new();
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                              "expected ( in if");
            statement->extra.if_stmt->controlling =
                tacc_parse_new_expr(registry, iter);
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                              "expected ) in if");
            statement->extra.if_stmt->then =
                tacc_parse_statement(registry, iter);
            if (tacc_tok_iter_accept_kw(iter, ID_ELSE)) {
                statement->extra.if_stmt->otherwise =
                    tacc_parse_statement(registry, iter);
            }
            return statement;
        case ID_SWITCH:
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            statement->kind = STMT_SWITCH;
            statement->extra.details = tacc_switch_while_do_new();
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                              "expected ( in switch");
            statement->extra.details->controlling =
                tacc_parse_new_expr(registry, iter);
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                              "expected ) in switch");
            statement->extra.details->body =
                tacc_parse_statement(registry, iter);
            return statement;
        case ID_WHILE:
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            statement->kind = STMT_WHILE;
            statement->extra.details = tacc_switch_while_do_new();
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                              "expected ( in while");
            statement->extra.details->controlling =
                tacc_parse_new_expr(registry, iter);
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                              "expected ) in while");
            statement->extra.details->body =
                tacc_parse_statement(registry, iter);
            return statement;
        case ID_DO:
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            statement->kind = STMT_DO_WHILE;
            statement->extra.details = tacc_switch_while_do_new();
            statement->extra.details->body =
                tacc_parse_statement(registry, iter);
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_kw(iter, ID_WHILE),
                              "expected 'while' after do-block");
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                              "expected ( in while");
            statement->extra.details->controlling =
                tacc_parse_new_expr(registry, iter);
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                              "expected ) in while");
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON),
                              "expected ; after do-while statement");
            return statement;
        case ID_FOR:
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            statement->kind = STMT_FOR;
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                              "expected ( in for");
            statement->extra.for_statement = tacc_for_new();
            if (!tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON)) {
                tok = tacc_tok_iter_peek(iter);
                if (tacc_tok_is_decl_specifier(tok, registry, 0)) {
                    statement->extra.for_statement->init_is_declaration = 1;
                    statement->extra.for_statement->initializer.declaration =
                        tacc_parse_new_decl(
                            registry, iter, DECL_CONTEXT_IN_BODY);
                } else {
                    statement->extra.for_statement->init_is_declaration = 0;
                    statement->extra.for_statement->initializer.expr =
                        tacc_parse_new_expr(registry, iter);
                    tacc_parse_assert(
                        iter,
                        tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON),
                        "expected ; in for");
                }
            }
            if (!tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON)) {
                statement->extra.for_statement->controlling =
                    tacc_parse_new_expr(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON),
                                  "expected ; in for");
            }
            if (!tacc_tok_iter_accept_tok(iter, TOK_RPAREN)) {
                statement->extra.for_statement->after =
                    tacc_parse_new_expr(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                                  "expected ) in for");
            }
            statement->extra.for_statement->body =
                tacc_parse_statement(registry, iter);
            return statement;
        case ID_GOTO:
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            tok = tacc_tok_iter_next(iter);
            statement->kind = STMT_GOTO;
            statement->extra.goto_label = tacc_dynstring_clone(tok->str);
            tacc_pp_tok_free(tok);
            tok = NULL;
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON),
                              "expected ; in goto");
            return statement;
        case ID_CONTINUE:
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON),
                              "expected after continue");
            statement->kind = STMT_CONTINUE;
            return statement;
        case ID_BREAK:
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON),
                              "expected after break");
            statement->kind = STMT_BREAK;
            return statement;
        case ID_RETURN:
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
            statement->kind = STMT_RETURN;
            if (!tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON)) {
                statement->extra.expr = tacc_parse_new_expr(registry, iter);
                tacc_parse_assert(iter,
                                  tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON),
                                  "expected after break");
            } else {
                statement->extra.expr = NULL;
            }
            return statement;
        default:
            tacc_parse_assert(iter, 0, "expected statement");
            return statement;
        }
    }
    statement->kind = STMT_EXPRESSION;
    statement->extra.expr = tacc_parse_new_expr(registry, iter);
    tacc_parse_assert(iter,
                      tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON),
                      "expected ; after expression statement");
    return statement;
}

static struct tacc_compound_member *tacc_parse_compound_member(
    struct tacc_parse_registry *registry, struct tacc_tok_iter *iter) {
    struct tacc_compound_member *member;
    struct pp_tok *tok;

    member = tacc_compound_member_new();

    tok = tacc_tok_iter_peek(iter);
    /* TODO: assume all attributes concern declarations */
    if (tacc_tok_is_decl_specifier(tok, registry, 0)) {
        member->kind = COMPOUND_MEMBER_DECL;
        member->member.declaration =
            tacc_parse_new_decl(registry, iter, DECL_CONTEXT_IN_BODY);
        return member;
    }

    member->kind = COMPOUND_MEMBER_STMT;
    member->member.statement = tacc_parse_statement(registry, iter);
    return member;
}

static struct tacc_funcdef *
tacc_parse_func_def(struct tacc_declarator *declarator,
                    struct tacc_declarator *innermost_declarator,
                    struct tacc_parse_registry *registry,
                    struct tacc_tok_iter *iter,
                    struct tacc_decl_list *old_style_param_list) {
    struct tacc_funcdef *def;

    def = tacc_funcdef_new();

    tacc_assert(ASSERT_DIAG,
                declarator->kind == DECLARATOR_FUNC,
                "expected function declarator for function definition");
    def->func_declaration = declarator;
    def->innermost_declarator = innermost_declarator;
    def->old_style_param_list = old_style_param_list;

    while (!tacc_tok_iter_accept_tok(iter, TOK_RBRACKET)) {
        tacc_compound_member_list_push(
            def->statements, tacc_parse_compound_member(registry, iter));
    }

    return def;
}

static struct tacc_decl_list *tacc_parse_old_style_param_types(
    struct tacc_parse_registry *registry, struct tacc_tok_iter *iter) {
    struct tacc_decl_list *old_style_param_list;

    old_style_param_list = tacc_decl_list_new();
    do {
        tacc_decl_list_push(
            old_style_param_list,
            tacc_parse_new_decl(registry, iter, DECL_CONTEXT_OLD_STYLE_PARAMS));
    } while (!tacc_tok_iter_accept_tok(iter, TOK_LBRACKET));

    return old_style_param_list;
}

static struct tacc_designator_list *tacc_parse_designator_chain(
    struct tacc_tok_iter *iter, struct tacc_parse_registry *registry) {
    struct pp_tok *tok;
    struct tacc_designator *designator;
    struct tacc_designator_list *chain;
    tacc_bool is_dot;

    chain = NULL;

    while (1) {
        if (tacc_tok_iter_accept_tok(iter, TOK_DOT)) {
            is_dot = 1;
        } else if (tacc_tok_iter_accept_tok(iter, TOK_LBRACE)) {
            is_dot = 0;
        } else {
            break;
        }
        designator = tacc_designator_new();
        if (chain == NULL) {
            chain = tacc_designator_list_new();
        }
        tacc_designator_list_push(chain, designator);

        if (is_dot) {
            designator->designator_kind = DESIGNATOR_NAMED;
            tok = tacc_tok_iter_next(iter);
            tacc_parse_assert(iter,
                              tok->kind == TOK_IDENT &&
                                  tok->ident_kind == ID_OTHER,
                              "expected field name after . in initializer");
            designator->designator.name = tacc_dynstring_clone(tok->str);
            tacc_pp_tok_free(tok);
            tok = NULL;
        } else {
            designator->designator_kind = DESIGNATOR_EXPR;
            designator->designator.expr =
                tacc_parse_new_constant_expression(registry, iter);
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RBRACE),
                              "expected ] to end initializer designator");
        }
    }

    if (chain != NULL) {
        tacc_parse_assert(iter,
                          tacc_tok_iter_accept_tok(iter, TOK_EQ),
                          "expected = after initializer designator");
    }

    return chain;
}

static struct tacc_initializer *tacc_parse_initializer(
    struct tacc_tok_iter *iter, struct tacc_parse_registry *registry) {
    struct tacc_initializer *initializer;
    struct tacc_sub_initializer *sub_initializer;

    initializer = tacc_initializer_new();

    if (!tacc_tok_iter_accept_tok(iter, TOK_LBRACKET)) {
        initializer->plain_expr = 1;
        initializer->value.expr =
            tacc_parse_new_assignment_expression(registry, iter);
        return initializer;
    }

    initializer->plain_expr = 0;
    initializer->value.list = tacc_sub_initializer_list_new();
    while (!tacc_tok_iter_accept_tok(iter, TOK_RBRACKET)) {
        sub_initializer = tacc_sub_initializer_new();

        sub_initializer->designator_chain =
            tacc_parse_designator_chain(iter, registry);
        sub_initializer->value = tacc_parse_initializer(iter, registry);

        tacc_sub_initializer_list_push(initializer->value.list,
                                       sub_initializer);
        if (!tacc_tok_iter_accept_tok(iter, TOK_COMMA)) {
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_RBRACKET),
                              "expected } to end initializer list");
            break;
        }
    }
    return initializer;
}

static struct tacc_decl *
tacc_parse_new_decl(struct tacc_parse_registry *registry,
                    struct tacc_tok_iter *iter,
                    enum tacc_declaration_context ctx) {
    struct tacc_decl *to_parse;
    struct tacc_declarator *declarator;
    struct tacc_declarator *innermost_declarator;
    struct tacc_init_declarator *init_declarator;
    struct tacc_decl_list *old_style_param_list;
    enum tacc_storage_class storage_class;

    to_parse = tacc_decl_new();
    to_parse->base_type =
        tacc_parse_declaration_specifiers(iter, &storage_class, registry, NULL);
    to_parse->storage_class = storage_class;
    to_parse->extra.declarators = tacc_init_declarator_list_new();

    if (!tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON)) {
        while (1) {
            declarator = tacc_parse_declarator(iter, registry, ctx);
            tacc_parse_attributes(declarator->attributes, iter, registry);

            if (storage_class != STORAGE_TYPEDEF) {
                tacc_parse_registry_add_variable(
                    registry,
                    tacc_declarator_name(declarator),
                    UNTAGGED_IDENT_OBJECT);
            } else {
                tacc_parse_registry_add_typedef(registry, declarator);
            }

            if (ctx == DECL_CONTEXT_TOP_LEVEL) {
                innermost_declarator =
                    tacc_declarator_base_function(declarator);
                if (innermost_declarator != NULL) {
                    if (innermost_declarator->extra.func_decl
                            ->param_list_kind == FUNCPARAM_OLD_STYLE_LIST) {
                        tacc_parse_registry_start_scope(registry);
                        /*
                         * don't import prototype! identifier-list contains no
                         * types. c99 requires all parameters to be declared
                         * along with their respective types in the list that
                         * follows.
                         */
                        tacc_ident_scope_free(
                            registry->pending_func_proto_scope);
                        registry->pending_func_proto_scope = NULL;

                        old_style_param_list =
                            tacc_parse_old_style_param_types(registry, iter);
                        tacc_init_declarator_list_free(
                            to_parse->extra.declarators);
                        tacc_free(to_parse->extra.declarators);
                        to_parse->kind = DECL_FUNCTION_DEF;
                        to_parse->extra.func_def =
                            tacc_parse_func_def(declarator,
                                                innermost_declarator,
                                                registry,
                                                iter,
                                                old_style_param_list);
                        tacc_parse_registry_end_scope(registry);
                        break;
                    }
                    if (tacc_tok_iter_accept_tok(iter, TOK_LBRACKET)) {
                        tacc_init_declarator_list_free(
                            to_parse->extra.declarators);
                        tacc_free(to_parse->extra.declarators);
                        to_parse->kind = DECL_FUNCTION_DEF;

                        tacc_assert(
                            ASSERT_ICE,
                            registry->pending_func_proto_scope != NULL,
                            "expected to find function prototype scope when entering function definition");
                        tacc_ident_scope_list_push(
                            registry->scopes,
                            registry->pending_func_proto_scope);
                        registry->pending_func_proto_scope = NULL;

                        to_parse->extra.func_def =
                            tacc_parse_func_def(declarator,
                                                innermost_declarator,
                                                registry,
                                                iter,
                                                NULL);
                        tacc_parse_registry_end_scope(registry);
                        break;
                    }
                }
            }
            if (registry->pending_func_proto_scope != NULL) {
                /* not consumed by a function definition -> drop it */
                tacc_ident_scope_free(registry->pending_func_proto_scope);
                registry->pending_func_proto_scope = NULL;
            }

            init_declarator = tacc_init_declarator_new();
            init_declarator->declarator = declarator;

            if (ctx == DECL_CONTEXT_IN_BODY || ctx == DECL_CONTEXT_TOP_LEVEL) {
                if (tacc_tok_iter_accept_kw(iter, ID_ASM)) {
                    tacc_parse_assert(
                        iter,
                        tacc_tok_iter_accept_tok(iter, TOK_LPAREN),
                        "expected ( after __asm__");
                    init_declarator->asm_name = tacc_dynstring_new();
                    tacc_parse_string_constant(iter, init_declarator->asm_name);
                    tacc_parse_assert(
                        iter,
                        tacc_tok_iter_accept_tok(iter, TOK_RPAREN),
                        "expected ) after __asm__");
                }
                if (tacc_tok_iter_accept_tok(iter, TOK_EQ)) {
                    init_declarator->initializer =
                        tacc_parse_initializer(iter, registry);
                }
            }

            tacc_init_declarator_list_push(to_parse->extra.declarators,
                                           init_declarator);
            if (tacc_tok_iter_accept_tok(iter, TOK_SEMICOLON)) {
                break;
            }
            tacc_parse_assert(iter,
                              tacc_tok_iter_accept_tok(iter, TOK_COMMA),
                              "expected , or ; in declarator list");
        }
    }

    return to_parse;
}

struct tacc_ast *tacc_parse_file(struct tacc_parse_registry *registry,
                                 struct tacc_tok_iter *iter) {
    struct tacc_ast *ast;
    struct pp_tok *tok;

    ast = tacc_ast_new();

    while (1) {
        tok = tacc_tok_iter_peek(iter);
        if (tok->kind == TOK_EOF) {
            break;
        }
        if (tok->kind == TOK_SEMICOLON) {
            /* empty declaration, e.g. generated by empty expansion and ; */
            tacc_pp_tok_free(tacc_tok_iter_next(iter));
        }
        tacc_decl_list_push(
            ast->declarations,
            tacc_parse_new_decl(registry, iter, DECL_CONTEXT_TOP_LEVEL));
    }

    return ast;
}

void tacc_ast_free(struct tacc_ast *ast) {
    tacc_decl_list_free(ast->declarations);
    tacc_free(ast->declarations);
    tacc_free(ast);
}

void tacc_untagged_ident_free(struct tacc_untagged_ident *ident) {
    tacc_free(ident);
}

void tacc_tagged_ident_free(struct tacc_tagged_ident *ident) {
    tacc_free(ident);
}

void tacc_ident_scope_free(struct tacc_ident_scope *scope) {
    tacc_untagged_ident_list_free(scope->untagged_idents);
    tacc_free(scope->untagged_idents);
    tacc_tagged_ident_list_free(scope->tagged_idents);
    tacc_free(scope->tagged_idents);
    tacc_free(scope);
}

struct tacc_parse_registry *tacc_parse_registry_new(void) {
    struct tacc_parse_registry *registry;
    struct tacc_ident_scope *scope;
    struct tacc_string *anon_string;

    registry = tacc_malloc(sizeof(struct tacc_parse_registry));
    registry->scopes = tacc_ident_scope_list_new();
    registry->pending_func_proto_scope = NULL;

    scope = tacc_ident_scope_new();
    tacc_ident_scope_list_push(registry->scopes, scope);

    registry->interned_strings = tacc_string_list_new();
    anon_string = tacc_dynstring_new();
    tacc_dynstring_concat(anon_string, "<anonymous>");
    tacc_string_list_push(registry->interned_strings, anon_string);

    return registry;
}

void tacc_parse_registry_free(struct tacc_parse_registry *registry) {
    tacc_ident_scope_list_free(registry->scopes);
    tacc_free(registry->scopes);
    tacc_string_list_free(registry->interned_strings);
    tacc_free(registry->interned_strings);
    tacc_free(registry);
}
