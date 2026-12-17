#ifndef TACC_PARSE_H
#define TACC_PARSE_H

#include "expr.h"
#include "tasku_pp.h"

/* Kind of object referenced by a plain identifier. */
enum tacc_untagged_ident_kind {
    /* An ordinary object, such as a variable. */
    UNTAGGED_IDENT_OBJECT,
    /* An enumerator, as defined within the braces of an enum. */
    UNTAGGED_IDENT_ENUMERATOR,
    /* A type name defined by a typedef. */
    UNTAGGED_IDENT_TYPEDEF
};
/* Kind of type referenced by a tagged identifier. */
enum tacc_tagged_ident_kind {
    /* An enumeration type. */
    TAGGED_IDENT_ENUM,
    /* An union type. */
    TAGGED_IDENT_UNION,
    /* A struct type. */
    TAGGED_IDENT_STRUCT
};

/* A helper object to keep track of how to parse an untagged identifier. */
struct tacc_untagged_ident {
    /* The identifier itself. */
    struct tacc_string *name;
    /* The kind of object named by this identifier. */
    enum tacc_untagged_ident_kind kind;
    /*
     * A numeric identifier uniquely naming this object across the whole
     * translation unit. This is as opposed to tacc_untagged_ident->name, which
     * is not necessarily unique across scopes.
     */
    uint32_t name_ref;
};

/* A helper object to keep track of how to parse a tagged identifier. */
struct tacc_tagged_ident {
    /* The identifier itself. */
    struct tacc_string *name;
    /* The kind of type named by this identifier. */
    enum tacc_tagged_ident_kind kind;
    /*
     * A numeric identifier uniquely naming this type across the whole
     * translation unit. This is as opposed to tacc_untagged_ident->name, which
     * is not necessarily unique across scopes.
     */
    uint32_t name_ref;
};

DECL_DYNHASH_OVER(tacc_untagged_ident_list,
                  tacc_untagged_ident_list_entry,
                  struct tacc_untagged_ident *,
                  tacc_untagged_ident_list_new,
                  tacc_untagged_ident_list_init,
                  tacc_untagged_ident_list_get,
                  tacc_untagged_ident_list_insert,
                  tacc_untagged_ident_list_fill_count,
                  tacc_untagged_ident_list_free)
DECL_DYNHASH_OVER(tacc_tagged_ident_list,
                  tacc_tagged_ident_list_entry,
                  struct tacc_tagged_ident *,
                  tacc_tagged_ident_list_new,
                  tacc_tagged_ident_list_init,
                  tacc_tagged_ident_list_get,
                  tacc_tagged_ident_list_insert,
                  tacc_tagged_ident_list_fill_count,
                  tacc_tagged_ident_list_free)

DECL_DYNARRAY_OVER(tacc_ident_scope_list,
                   tacc_ident_scope_list_entry,
                   struct tacc_ident_scope *,
                   tacc_ident_scope_list_new,
                   tacc_ident_scope_list_init,
                   tacc_ident_scope_list_get,
                   tacc_ident_scope_list_push,
                   tacc_ident_scope_list_pop,
                   tacc_ident_scope_list_len,
                   tacc_ident_scope_list_free)

/* A block scope or file scope, for parsing. */
struct tacc_ident_scope {
    /*
     * The untagged identifiers whose definition was introduced in this scope.
     */
    struct tacc_untagged_ident_list *untagged_idents;
    /*
     * The tagged identifiers whose definition was introduced in this scope.
     */
    struct tacc_tagged_ident_list *tagged_idents;
};

void tacc_ident_scope_free(struct tacc_ident_scope *scope);

/* Parser state. */
struct tacc_parse_registry {
    /* A stack of scopes that are currently active. */
    struct tacc_ident_scope_list *scopes;
    /*
     * Mapping from name_ref (as an index) to the underlying identifier as a
     * string. Index 0 holds "<anonymous>", denoting an omitted identifier.
     */
    struct tacc_string_list *interned_strings;
    /*
     * After parsing a declarator, this holds the function prototype scope
     * corresponding to the innermost function declarator (and otherwise NULL).
     * If it turns out that the declarator is part of a function definition, it
     * must then be reactivated and reinterpreted as a block scope instead.
     */
    struct tacc_ident_scope *pending_func_proto_scope;
};

struct tacc_parse_registry *tacc_parse_registry_new(void);
void tacc_parse_registry_free(struct tacc_parse_registry *registry);
struct tacc_expr *tacc_parse_new_expr(struct tacc_parse_registry *registry,
                                      struct tacc_tok_iter *iter);
/* Construct an AST by parsing all tokens produced by a token iterator. */
struct tacc_ast *tacc_parse_file(struct tacc_parse_registry *registry,
                                 struct tacc_tok_iter *iter);
void tacc_untagged_ident_free(struct tacc_untagged_ident *ident);
void tacc_tagged_ident_free(struct tacc_tagged_ident *ident);
void tacc_ast_free(struct tacc_ast *ast);

/* An abstract syntax tree for a translation unit. */
struct tacc_ast {
    /* The external declarations of the translation unit as AST nodes. */
    struct tacc_decl_list *declarations;
};

#endif
