#ifndef TACC_COMPILE_H
#define TACC_COMPILE_H

#include "decl.h"
#include "dynarray.h"
#include "machine.h"
#include "namespaces.h"
#include "target/target.h"

DECL_DYNARRAY_OVER(tacc_ident_list,
                   tacc_ident_list_entry,
                   uint32_t,
                   tacc_ident_list_new,
                   tacc_ident_list_init,
                   tacc_ident_list_get,
                   tacc_ident_list_push,
                   tacc_ident_list_pop,
                   tacc_ident_list_len,
                   tacc_ident_list_free)

/* State of a compiler for a single translation unit. */
struct tacc_compiler {
    /* File to which textual asm code should be output. */
    FILE *out_file;

    /* Target machine. */
    struct tacc_target *target;

    /* Namespaces: names known to the compiler. */
    struct tacc_namespaces *namespaces;

    /*
     * The external definitions that might need to be implicitly
     * zero-initialized in this translation unit, unless they have proper
     * initializers later.
     */
    struct tacc_global_object_list *maybe_tentative_globals;

    /*
     * Running index of labels used for local generated objects, such as string
     * literals.
     */
    int local_obj_index;
};

struct tacc_block_scope *tacc_block_scope_new(void);
void tacc_block_scope_free(struct tacc_block_scope *scope);

/* Emit asm before any of the source code has been processed. */
void tacc_compile_prelude(struct tacc_compiler *compiler);

/* Emit asm before after all of the source code has been processed. */
void tacc_compile_coda(struct tacc_compiler *compiler);

/* Compile an external declaration. */
void tacc_compile_top_decl(struct tacc_compiler *compiler,
                           struct tacc_decl *decl,
                           struct tacc_eval_context *ctx);

/* Declare a new global object. */
struct tacc_global_object *tacc_compile_declare(struct tacc_compiler *compiler,
                                                struct tacc_type *derived_type,
                                                uint32_t name,
                                                enum tacc_storage_class storage,
                                                tacc_bool *made_new);

/*
 * Emit code for an asm directive, implicitly inserting a newline and `.` before
 * it.
 */
void tacc_compile_output_directive(struct tacc_compiler *compiler,
                                   char *directive_fmt,
                                   ...);
/* Emit asm code. */
void tacc_compile_output(struct tacc_compiler *compiler, char *fmt, ...);
/*
 * Emit a floating-point value, with the maximum precision of the target
 * machine, as data. Return the index corresponding to that local data entry.
 */
int tacc_compile_emit_local_float(struct tacc_compiler *compiler,
                                  struct tacc_f128 *float_value);
/*
 * Emit a null-terminated string as data. Return the index corresponding to that
 * local data entry.
 */
int tacc_compile_emit_string_lit(struct tacc_compiler *compiler,
                                 struct tacc_string *string);

#endif
