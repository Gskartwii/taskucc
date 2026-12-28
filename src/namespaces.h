#ifndef TACC_TYPE_MANAGER_H
#define TACC_TYPE_MANAGER_H

#include "dynhash.h"
#include "global_object.h"
#include "predef_func.h"
#include "string_list.h"
#include "type.h"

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

/* All names known to the compiler. */
struct tacc_namespaces {
    /* Target machine. Borrowed. */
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

    /*
     * Mapping from unique identifier to identifier string. Borrowed.
     */
    struct tacc_string_list *names;
    /* Mapping from identifier of a predefined object to its name. */
    struct tacc_string_list *predef_names;

    /* Global objects: objects from external definitions. */
    struct tacc_global_object_map *global_objects;
};

struct tacc_namespaces *tacc_ns_new(void);
void tacc_ns_free(struct tacc_namespaces *namespaces);

/* Get the type of ptrdiff_t on the target. */
struct tacc_type *tacc_get_ptrdiff_type(struct tacc_namespaces *namespaces);
/* Get the type of size_t on the target. */
struct tacc_type *tacc_get_size_type(struct tacc_namespaces *namespaces);
/* Get the type of uintptr_t on the target. */
struct tacc_type *tacc_get_uintptr_type(struct tacc_namespaces *namespaces);

/*
 * Get the type corresponding to an ordinary identifier, or NULL if no such type
 * exists.
 */
struct tacc_type *tacc_ns_get_typedef(struct tacc_namespaces *namespaces,
                                      uint32_t name_ref);

/*
 * Create a new typedef entry. If a typedef entry with the same type exists
 * already, error out.
 */
void tacc_ns_add_typedef(struct tacc_namespaces *namespaces,
                         uint32_t name_ref,
                         struct tacc_type *ty);
/* Get the identifier string corresponding to an identifier number. */
struct tacc_string *tacc_get_name(struct tacc_namespaces *namespaces,
                                  uint32_t name_ref);
/* Register a new name of a predefined object. */
void tacc_ns_add_predef_name(struct tacc_namespaces *namespaces, char *name);

/*
 * Register a new global object, in file scope: an enumerator or external
 * definition.
 */
void tacc_ns_add_global_object(struct tacc_namespaces *namespaces,
                               struct tacc_global_object *obj);
/*
 * Find a global object or enumerator with the given name, or NULL if none is
 * found.
 */
struct tacc_global_object *
tacc_ns_resolve_global(struct tacc_namespaces *namespaces, uint32_t name_ref);

/*
 * Find a structure, union or enumerator type matching the specified name.
 * Return NULL if none can be found.
 */
struct tacc_type *tacc_ns_get_named_type(struct tacc_namespaces *namespaces,
                                         uint32_t name_ref);

/* Find a builtin type given the builtin identifier. */
struct tacc_type *tacc_ns_get_builtin_type(struct tacc_namespaces *namespaces,
                                           enum tacc_builtin_type_name ty_name);

/*
 * Find a structure, union or enumerator type matching the specified name,
 * ensuring that the existing type has the same kind. If no existing type can be
 * found, create a new incomplete type.
 */
struct tacc_type *
tacc_ns_get_named_type_or_forwdecl(struct tacc_namespaces *namespaces,
                                   uint32_t name_ref,
                                   enum tacc_type_kind kind,
                                   tacc_bool *made_new);

/*
 * Find a structure, union or enumerator type matching the specified type kind
 * and name. If no existing type can be found, create a new type, ensuring that
 * it was previously incomplete.
 *
 * This function takes ownership of the input type and completes an existing,
 * incomplete type if need be. It returns a borrowed reference to a completed
 * type, which may be the input type if no existing type was found.
 */
struct tacc_type *tacc_ns_add_new_named_type_or_bind(
    struct tacc_namespaces *namespaces, struct tacc_type *ty);

#endif
