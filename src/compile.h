#ifndef TACC_COMPILE_H
#define TACC_COMPILE_H

#include "decl.h"
#include "dynarray.h"
#include "dynhash.h"
#include "target/target.h"

/* A typedef entry. */
struct tacc_named_type {
    /* Unique identifier of the name declared in a typedef. */
    uint32_t name;
    /* The underlying type bound to that typedef. */
    struct tacc_type *type;
};

DECL_DYNHASH_OVER_U32(tacc_type_map,
                      tacc_type_map_entry,
                      struct tacc_named_type *,
                      tacc_type_map_new,
                      tacc_type_map_init,
                      tacc_type_map_get,
                      tacc_type_map_insert,
                      tacc_type_map_fill_count,
                      tacc_type_map_free)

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
    /* Primitive types. */
    struct tacc_type_list *basic_types;
    /* Anonymous types: untagged struct, enum and union types. */
    struct tacc_type_list *anonymous_types;
    /* Named types: struct, enum and union types with a tag. */
    struct tacc_type_list *named_types;
    /* Builtin non-primitive types, such as __builtin_va_list. */
    struct tacc_type_list *builtin_types;
    /* Typedef entries. */
    struct tacc_type_map *typedefs;
    /* Global objects: objects from external definitions, and enumerators. */
    struct tacc_global_object_map *global_objects;
    /*
     * The external definitions that might need to be implicitly
     * zero-initialized in this translation unit, unless they have proper
     * initializers later.
     */
    struct tacc_global_object_list *maybe_tentative_globals;

    /*
     * Mapping from unique identifier to identifier string. Borrowed.
     */
    struct tacc_string_list *names;

    /* Mapping from identifier of a predefined object to its name. */
    struct tacc_string_list *predef_names;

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

/* Turn an AST type specifier/qualifier node to an actual type. */
struct tacc_type *tacc_type_from_decl_type(struct tacc_compiler *compiler,
                                           struct tacc_decl_type *type);
/* Compile an external declaration. */
void tacc_compile_top_decl(struct tacc_compiler *compiler,
                           struct tacc_decl *decl);
/*
 * Emit code for an asm directive, implicitly inserting a newline and `.` before
 * it.
 */
void tacc_compile_output_directive(struct tacc_compiler *compiler,
                                   char *directive_fmt,
                                   ...);
/*
 * Constant-evaluate an expression in the context of the current compiler state.
 */
struct tacc_val *tacc_compile_const_eval(struct tacc_compiler *compiler,
                                         struct tacc_expr *expr);
/*
 * Adjust a plain type given a declarator, to get a derived type for that
 * declarator.
 */
struct tacc_type *
tacc_type_adjust_from_declarator(struct tacc_compiler *compiler,
                                 struct tacc_type *base_type,
                                 struct tacc_declarator *declarator);
/* Get the identifier string corresponding to an identifier number. */
struct tacc_string *tacc_compile_get_name(struct tacc_compiler *compiler,
                                          uint32_t name_ref);
/* Emit asm code. */
void tacc_compile_output(struct tacc_compiler *compiler, char *fmt, ...);
/*
 * Find a global object or enumerator with the given name, or NULL if none is
 * found.
 */
struct tacc_global_object *
tacc_compile_resolve_global(struct tacc_compiler *compiler, uint32_t name_ref);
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

/* Get the type of ptrdiff_t on the target. */
struct tacc_type *tacc_get_ptrdiff_type(struct tacc_compiler *compiler);
/* Get the type of size_t on the target. */
struct tacc_type *tacc_get_size_type(struct tacc_compiler *compiler);
/* Get the type of uintptr_t on the target. */
struct tacc_type *tacc_get_uintptr_type(struct tacc_compiler *compiler);

#endif
