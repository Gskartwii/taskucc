#ifndef TACC_STATEMENT_H
#define TACC_STATEMENT_H

#include "dynarray.h"
#include "util.h"

/* Kind of a member of a brace block. */
enum tacc_compound_member_kind {
    /* A statement. */
    COMPOUND_MEMBER_STMT,
    /* A declaration. */
    COMPOUND_MEMBER_DECL
};

/*
 * A member of a brace block (that is, member of a function body or compound
 * statement).
 */
struct tacc_compound_member {
    /* The kind of the member. */
    enum tacc_compound_member_kind kind;
    union {
        /* For COMPOUND_MEMBER_STMT, the statement. */
        struct tacc_statement *statement;

        /* For COMPOUND_MEMBER_DECL, the declaration. */
        struct tacc_decl *declaration;
    } member;
};

/* Kind of a statement. */
enum tacc_statement_kind {
    /* The null statement (`;`). */
    STMT_NULL,
    /* Named label (`abc:`). */
    STMT_LABEL_NAMED,
    /* Case label (`case 345:`). */
    STMT_CASE,
    /* Default label (`default:`). */
    STMT_DEFAULT,
    /* Compound statement (`{ }`). */
    STMT_COMPOUND,
    /* Expression statement (e.g. `a = b;`). */
    STMT_EXPRESSION,
    /* Selection statement (`if (a) { }`). */
    STMT_IF,
    /* Switch statement (`switch (a) { }`). */
    STMT_SWITCH,
    /* While statement (`while (a) { }`). */
    STMT_WHILE,
    /* Do-while statement (`do { } while (a);`). */
    STMT_DO_WHILE,
    /* For statement (`for (;;) { }`). */
    STMT_FOR,
    /* Goto statement (`goto abc;`). */
    STMT_GOTO,
    /* Continue statement (`continue;`). */
    STMT_CONTINUE,
    /* Break statement (`break;`). */
    STMT_BREAK,
    /* Return statement (`return;`). */
    STMT_RETURN
};

/* A selection statement. */
struct tacc_if {
    /* The controlling expression. That is, the condition. */
    struct tacc_expr *controlling;

    /* The statement to be executed if the condition holds. */
    struct tacc_statement *then;

    /*
     * The statement to be executed if the condition doesn't hold. If the
     * statement has no `else` branch, this is NULL.
     */
    struct tacc_statement *otherwise;
};

/* A switch, while, or do-while statement. */
struct tacc_switch_while_do {
    /* The controlling expression. That is, the condition or discriminator. */
    struct tacc_expr *controlling;

    /* The inner statement. */
    struct tacc_statement *body;
};

/* A for statement, e.g. (`for (a; b; c) d`. */
struct tacc_for {
    /*
     * If true, the initializer part (a) is a declaration. Otherwise, it is
     * either omitted or is an expression.
     */
    tacc_bool init_is_declaration;

    union {
        /* The declaration contained in the initializer part (a). */
        struct tacc_decl *declaration;

        /*
         * The expression contained in the initializer part (a), or NULL if
         * there is no initializer.
         */
        struct tacc_expr *expr;
    } initializer;

    /*
     * The controlling expression (b). That is, the condition. If there is no
     * condition, this is NULL.
     */
    struct tacc_expr *controlling;

    /*
     * The expression (c) evaluated after each iteration. If there is no such
     * expression, this is NULL.
     */
    struct tacc_expr *after;

    /* The inner statement (d). */
    struct tacc_statement *body;
};

/* Statement AST node. */
struct tacc_statement {
    /* The kind of statement. */
    enum tacc_statement_kind kind;
    union {
        /*
         * For STMT_GOTO and STMT_LABEL, the name of the label.
         *
         * Contrary to C99, treat the label as a floating statement rather than
         * a modified on another statement. This allows labels that do not point
         * at any statement; definitely a desired extension.
         *
         * Hmm. This DOES alter the semantics. It permits labels pointing to
         * declarations.
         *
         * It also forbids forms such as if (1) x: stmt();. Needs to be
         * reworked.
         */
        struct tacc_string *label;

        /* For STMT_COMPOUND, the list of members embedded between braces. */
        struct tacc_compound_member_list *sub_statements;

        /*
         * For STMT_CASE, the expression compared against. For STMT_EXPRESSION,
         * the expression evaluated. For STMT_RETURN, the expression whose value
         * should be returned.
         */
        struct tacc_expr *expr;

        /* For STMT_IF, further details about the statement. */
        struct tacc_if *if_stmt;

        /*
         * For STMT_SWITCH, STMT_WHILE and STMT_DO_WHILE, further details about
         * the statement.
         */
        struct tacc_switch_while_do *details;

        /* For STMT_FOR, further details about the statement. */
        struct tacc_for *for_statement;
    } extra;
};

struct tacc_compound_member *tacc_compound_member_new(void);
struct tacc_statement *tacc_statement_new(void);
struct tacc_if *tacc_if_new(void);
struct tacc_for *tacc_for_new(void);
struct tacc_switch_while_do *tacc_switch_while_do_new(void);

void tacc_compound_member_free(struct tacc_compound_member *compound_member);
void tacc_for_free(struct tacc_for *for_stmt);
void tacc_if_free(struct tacc_if *if_stmt);
void tacc_switch_while_do_free(
    struct tacc_switch_while_do *switch_while_do_stmt);
void tacc_statement_free(struct tacc_statement *statement);

DECL_DYNARRAY_OVER(tacc_compound_member_list,
                   tacc_compound_member_list_entry,
                   struct tacc_compound_member *,
                   tacc_compound_member_list_new,
                   tacc_compound_member_list_init,
                   tacc_compound_member_list_get,
                   tacc_compound_member_list_push,
                   tacc_compound_member_list_pop,
                   tacc_compound_member_list_len,
                   tacc_compound_member_list_free)

#endif
