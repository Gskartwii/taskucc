#ifndef TACC_INITIALIZER_H
#define TACC_INITIALIZER_H

#include "decl.h"
#include "dynarray.h"
#include "machine.h"

/* Kind of operation required to initialize an object's bytes. */
enum tacc_init_command_kind {
    /* Clear a region of the object's storage area. */
    INITCMD_CLEAR,
    /*
     * Evaluate an expression and store the result into a certain place in the
     * object's storage area.
     */
    INITCMD_EXPR,
    /* Storage an integer into a certain place in the object's storage area. */
    INITCMD_INT,
};

/* Operation to initialize an object's bytes. */
struct tacc_init_command {
    /* The kind of operation. */
    enum tacc_init_command_kind kind;
    union {
        /* For INITCMD_EXPR, the expression to be evaluated. */
        struct tacc_expr *stored_expr;
        /* For INITCMD_INIT, the integer to be stored. */
        int stored_int;
    } stored;
    /*
     * For all kinds of initialization commands, the type of subobject that
     * should be (over)written.
     */
    struct tacc_type *as_type;
    /*
     * The offset, in bytes, from the start of the whole object to the first
     * byte that needs to be written.
     */
    int offset;
};

DECL_DYNARRAY_OVER(tacc_init_command_list,
                   tacc_init_command_list_entry,
                   struct tacc_init_command *,
                   tacc_init_command_list_new,
                   tacc_init_command_list_init,
                   tacc_init_command_list_get,
                   tacc_init_command_list_push,
                   tacc_init_command_list_pop,
                   tacc_init_command_list_len,
                   tacc_init_command_list_free)

void tacc_init_command_free(struct tacc_init_command *cmd);

/*
 * Turn an AST initializer node into an ordered list of initialization commands
 * that should be executed to initialize the object.
 */
struct tacc_init_command_list *
tacc_init_evaluate_initializer(struct tacc_initializer *initializer,
                               struct tacc_type *initialized_type,
                               struct tacc_eval_context *eval_ctx);

#endif
