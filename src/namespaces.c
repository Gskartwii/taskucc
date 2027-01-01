#include "namespaces.h"
#include "dynstring.h"

static struct tacc_named_type *tacc_named_type_new(void) {
    struct tacc_named_type *named_type;

    named_type = tacc_malloc(sizeof(struct tacc_named_type));
    named_type->type = NULL;
    named_type->name = 0;

    return named_type;
}

static void tacc_named_type_free(struct tacc_named_type *ty) { tacc_free(ty); }

struct tacc_namespaces *tacc_ns_new(void) {
    struct tacc_namespaces *namespaces;

    namespaces = tacc_malloc(sizeof(struct tacc_namespaces));
    namespaces->basic_types = tacc_type_list_new();
    namespaces->named_types = tacc_type_list_new();
    namespaces->anonymous_types = tacc_type_list_new();
    namespaces->builtin_types = tacc_type_list_new();
    namespaces->global_objects = tacc_global_object_map_new(4096);
    namespaces->names = NULL;
    namespaces->target = NULL;
    namespaces->typedefs = tacc_type_map_new(4096);
    namespaces->predef_names = tacc_string_list_new();

    return namespaces;
}

void tacc_ns_free(struct tacc_namespaces *namespaces) {
    tacc_global_object_map_free(namespaces->global_objects);

    /* we don't own the contents of builtin_types */
    tacc_dynarray_free(namespaces->builtin_types->list);

    tacc_type_list_free(namespaces->basic_types);
    tacc_type_list_free(namespaces->named_types);
    tacc_type_list_free(namespaces->anonymous_types);
    tacc_type_map_free(namespaces->typedefs);
    tacc_string_list_free(namespaces->predef_names);
    tacc_free(namespaces->global_objects);
    tacc_free(namespaces->anonymous_types);
    tacc_free(namespaces->typedefs);
    tacc_free(namespaces->basic_types);
    tacc_free(namespaces->named_types);
    tacc_free(namespaces->builtin_types);
    tacc_free(namespaces->predef_names);
    tacc_free(namespaces);
}

MK_DYNHASH_OVER_U32(tacc_type_map,
                    name,
                    tacc_type_map_entry,
                    struct tacc_named_type *,
                    tacc_type_map_new,
                    tacc_type_map_init,
                    tacc_type_map_get,
                    tacc_type_map_insert,
                    tacc_type_map_fill_count,
                    tacc_named_type_free,
                    tacc_type_map_free)

struct tacc_global_object *
tacc_ns_resolve_global(struct tacc_namespaces *namespaces, uint32_t name_ref) {
    struct tacc_global_object_map_entry *entry;

    entry = tacc_global_object_map_get(namespaces->global_objects, name_ref);
    if (entry != NULL) {
        return entry->content;
    }
    return NULL;
}

void tacc_ns_add_global_object(struct tacc_namespaces *namespaces,
                               struct tacc_global_object *obj) {
    struct tacc_global_object *old_object;
    old_object = tacc_ns_resolve_global(namespaces, obj->name_ref);
    if (old_object != NULL) {
        tacc_assert(
            ASSERT_DIAG,
            old_object->is_enumerator && !obj->is_enumerator,
            "%s redefined",
            tacc_dynstring_as_str(tacc_get_name(namespaces, obj->name_ref)));
        tacc_assert(
            ASSERT_DIAG,
            tacc_type_is_compatible(old_object->extra.obj_type,
                                    obj->extra.obj_type),
            "%s redefined with incompatible type",
            tacc_dynstring_as_str(tacc_get_name(namespaces, obj->name_ref)));
    }
    tacc_global_object_map_insert(namespaces->global_objects, obj);
}

struct tacc_string *tacc_get_name(struct tacc_namespaces *namespaces,
                                  uint32_t name_ref) {
    struct tacc_string_list_entry *entry;
    uint32_t adjusted_id;

    if (((name_ref >> 31) & 1) != 0) {
        adjusted_id = -name_ref;
        entry = tacc_string_list_get(namespaces->predef_names, adjusted_id);
    } else {
        entry = tacc_string_list_get(namespaces->names, name_ref);
    }

    return entry->content;
}

struct tacc_type *tacc_ns_get_named_type(struct tacc_namespaces *namespaces,
                                         uint32_t name_ref) {
    struct tacc_type_list_entry *entry;
    size_t i;

    /* TODO: just use a hashmap with an uint32_t key */
    for (i = 0; i < tacc_type_list_len(namespaces->named_types); i = i + 1) {
        entry = tacc_type_list_get(namespaces->named_types, i);
        if (entry->content->name_ref == name_ref) {
            return entry->content;
        }
    }
    return NULL;
}

struct tacc_type *tacc_ns_get_typedef(struct tacc_namespaces *namespaces,
                                      uint32_t name_ref) {
    struct tacc_type_map_entry *entry;

    entry = tacc_type_map_get(namespaces->typedefs, name_ref);
    if (entry != NULL) {
        return entry->content->type;
    }

    return NULL;
}

struct tacc_type *
tacc_ns_get_named_type_or_forwdecl(struct tacc_namespaces *namespaces,
                                   uint32_t name_ref,
                                   enum tacc_type_kind kind,
                                   tacc_bool *made_new) {
    struct tacc_type *ty;

    ty = tacc_ns_get_named_type(namespaces, name_ref);
    if (ty != NULL) {
        tacc_assert(ASSERT_DIAG,
                    ty->kind == kind,
                    "incompatible redeclaration of tag %s",
                    tacc_dynstring_as_str(tacc_get_name(namespaces, name_ref)));
        *made_new = 0;
        return ty;
    }

    ty = tacc_type_new();
    ty->name_ref = name_ref;
    ty->kind = kind;
    tacc_type_list_push(namespaces->named_types, ty);
    *made_new = 1;
    return ty;
}

struct tacc_type *tacc_ns_add_new_named_type_or_bind(
    struct tacc_namespaces *namespaces, struct tacc_type *ty) {
    struct tacc_type *existing;
    char *name;

    existing = tacc_ns_get_named_type(namespaces, ty->name_ref);
    if (existing == NULL) {
        tacc_type_list_push(namespaces->named_types, ty);
        return ty;
    }
    name = tacc_dynstring_as_str(tacc_get_name(namespaces, ty->name_ref));
    tacc_assert(ASSERT_DIAG,
                existing->kind == ty->kind,
                "type tag for %s is incompatible with previous tagged type",
                name);
    tacc_assert(ASSERT_DIAG,
                existing->extra.structure == NULL,
                "tagged type %s redefined",
                name);
    existing->extra.structure = ty->extra.structure;
    ty->extra.structure = NULL;
    tacc_type_free(ty);

    return existing;
}

struct tacc_type *tacc_ns_get_builtin_type(
    struct tacc_namespaces *namespaces, enum tacc_builtin_type_name ty_name) {
    struct tacc_type_list_entry *entry;
    entry = tacc_type_list_get(namespaces->builtin_types, ty_name);
    return entry->content;
}

void tacc_ns_add_typedef(struct tacc_namespaces *namespaces,
                         uint32_t name_ref,
                         struct tacc_type *ty) {
    struct tacc_named_type *named_type;
    struct tacc_type *existing;

    existing = tacc_ns_get_typedef(namespaces, name_ref);
    if (existing != NULL) {
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_compatible(existing, ty),
                    "redefinition of typedef %s",
                    tacc_dynstring_as_str(tacc_get_name(namespaces, name_ref)));
        fprintf(
            stderr,
            "warning: compatible redefinition of typedef %s, accepting as an extension\n",
            tacc_dynstring_as_str(tacc_get_name(namespaces, name_ref)));
        return;
    }
    named_type = tacc_named_type_new();
    named_type->name = name_ref;
    named_type->type = ty;
    tacc_type_map_insert(namespaces->typedefs, named_type);
}

struct tacc_type *tacc_get_ptrdiff_type(struct tacc_namespaces *namespaces) {
    if (namespaces->target->pointer_ty->bit_width == 32) {
        return tacc_get_basic_type(namespaces->basic_types, TYK_SINT);
    } else {
        return tacc_get_basic_type(namespaces->basic_types, TYK_SLONG);
    }
}

struct tacc_type *tacc_get_size_type(struct tacc_namespaces *namespaces) {
    if (namespaces->target->pointer_ty->bit_width == 32) {
        return tacc_get_basic_type(namespaces->basic_types, TYK_UINT);
    } else {
        return tacc_get_basic_type(namespaces->basic_types, TYK_ULONG);
    }
}

struct tacc_type *tacc_get_uintptr_type(struct tacc_namespaces *namespaces) {
    if (namespaces->target->pointer_ty->bit_width == 32) {
        return tacc_get_basic_type(namespaces->basic_types, TYK_UINT);
    } else {
        return tacc_get_basic_type(namespaces->basic_types, TYK_ULONG);
    }
}

void tacc_ns_add_predef_name(struct tacc_namespaces *namespaces, char *name) {
    struct tacc_string *name_string;

    name_string = tacc_dynstring_new();
    tacc_dynstring_concat(name_string, name);

    tacc_string_list_push(namespaces->predef_names, name_string);
}
