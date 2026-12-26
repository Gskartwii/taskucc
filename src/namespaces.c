#include "namespaces.h"
#include "machine.h"
#include "soft_u64.h"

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

static struct tacc_type *
tacc_eval_enumerators(struct tacc_namespaces *namespaces,
                      struct tacc_enumerator_list *enumerators) {
    struct tacc_u64 counter;
    size_t i;
    struct tacc_enumerator_list_entry *entry;
    struct tacc_val *val;
    struct tacc_global_object *obj;
    tacc_bool use_negative;

    use_negative = 0;
    tacc_u64_zero(&counter);

    for (i = 0; i < tacc_enumerator_list_len(enumerators); i = i + 1) {
        entry = tacc_enumerator_list_get(enumerators, i);
        obj = tacc_global_object_new();
        obj->is_enumerator = 1;
        obj->name_ref = entry->content->name_ref;

        if (entry->content->value != NULL) {
            val = tacc_const_eval(namespaces, entry->content->value);
            tacc_assert(ASSERT_DIAG,
                        tacc_val_is_integral(val),
                        "enumerator must be integer constant");
            if (tacc_val_is_negative(val)) {
                use_negative = 1;
            }
            tacc_assert(ASSERT_DIAG,
                        tacc_u64_sge(val->value.int_value,
                                     namespaces->target->sint->min) &&
                            tacc_u64_sle(val->value.int_value,
                                         namespaces->target->sint->max),
                        "enumerator value out of range");
            obj->extra.enumerator_value = tacc_u64_new();
            tacc_u64_copy(obj->extra.enumerator_value, val->value.int_value);
            tacc_u64_copy(&counter, val->value.int_value);
            tacc_val_free(val);
        } else {
            tacc_assert(ASSERT_DIAG,
                        counter.low != 0xFFFFFFFF || counter.high != 0xFFFFFFFF,
                        "enumerator overflow when implicitly incrementing");
            obj->extra.enumerator_value = tacc_u64_new();
            tacc_u64_copy(obj->extra.enumerator_value, &counter);
        }
        tacc_u64_add_u32(&counter, &counter, 1);
        tacc_ns_add_global_object(namespaces, obj);
    }

    if (use_negative) {
        return tacc_get_basic_type(namespaces->basic_types, TYK_SINT);
    }
    return tacc_get_basic_type(namespaces->basic_types, TYK_UINT);
}

static void
tacc_type_adjust_function(struct tacc_namespaces *types,
                          struct tacc_function_type *ty,
                          struct tacc_function_declarator *declarator) {
    size_t i;
    struct tacc_function_param_list_entry *entry;
    struct tacc_type *param_type;

    ty->is_vararg = 0;

    switch (declarator->param_list_kind) {
    case FUNCPARAM_LIST_VARARG:
        ty->is_vararg = 1;
        tacc_assert(
            ASSERT_DIAG,
            tacc_function_param_list_len(declarator->param_list.modern_params) >
                0,
            "function with ... in parameter list without other parameters");
        /* fallthrough */
    case FUNCPARAM_LIST:
        ty->param_types = tacc_type_list_new();
        for (i = 0; i < tacc_function_param_list_len(
                            declarator->param_list.modern_params);
             i = i + 1) {
            entry = tacc_function_param_list_get(
                declarator->param_list.modern_params, i);
            param_type =
                tacc_type_from_decl_type(types, entry->content->base_type);
            param_type = tacc_type_adjust_from_declarator(
                types, param_type, entry->content->decl);
            param_type = tacc_type_normalize_function_param(
                types->target->pointer_ty, param_type);
            tacc_type_list_push(ty->param_types, param_type);
        }
        break;
    case FUNCPARAM_VOID:
        /* function specified to take no parameters */
        ty->param_types = tacc_type_list_new();
        break;
    case FUNCPARAM_EMPTY_LIST:
        /* function type declarator with unspecified parameter types */
        ty->param_types = NULL;
        break;
    case FUNCPARAM_OLD_STYLE_LIST:
        ty->param_types = NULL;
        break;
    }
}

struct tacc_type *
tacc_type_adjust_from_declarator(struct tacc_namespaces *namespaces,
                                 struct tacc_type *base_type,
                                 struct tacc_declarator *declarator) {
    struct tacc_declarator *curr_declarator;
    struct tacc_type *curr_type;
    struct tacc_type *sub_type;
    struct tacc_val *dimension;

    curr_declarator = declarator;
    curr_type = base_type;

    while (1) {
        if (curr_declarator->kind == DECLARATOR_PLAIN ||
            curr_declarator->kind == DECLARATOR_ABSTRACT) {
            return tacc_type_to_pointer(namespaces->target->pointer_ty,
                                        curr_type,
                                        curr_declarator->indirection_level);
        }
        if (curr_declarator->kind == DECLARATOR_SUB) {
            curr_type =
                tacc_type_to_pointer(namespaces->target->pointer_ty,
                                     curr_type,
                                     curr_declarator->indirection_level);
            curr_declarator = curr_declarator->extra.sub_declarator;
            continue;
        }
        if (curr_declarator->kind == DECLARATOR_ARRAY) {
            sub_type = tacc_type_to_pointer(namespaces->target->pointer_ty,
                                            curr_type,
                                            curr_declarator->indirection_level);
            curr_type = tacc_type_new();
            curr_type->extra.array = tacc_array_type_new();
            curr_type->extra.array->element_type = sub_type;
            if (curr_declarator->extra.arr_decl->array_dim_kind ==
                ARRAYDIM_UNSPECIFIED) {
                curr_type->kind = TYK_INCOMPLETE_ARRAY;
            } else if (curr_declarator->extra.arr_decl->array_dim_kind ==
                       ARRAYDIM_UNSPECIFIED_VLA) {
                curr_type->kind = TYK_DECAYING_VLA;
            } else {
                dimension = tacc_const_eval(
                    namespaces, curr_declarator->extra.arr_decl->dim_expr);
                if (dimension != NULL) {
                    curr_type->kind = TYK_ARRAY;
                    tacc_assert(ASSERT_DIAG,
                                tacc_val_is_integral(dimension),
                                "array dimension must be an integer");
                    tacc_assert(ASSERT_DIAG,
                                !tacc_val_is_negative(dimension),
                                "array dimension must be nonnegative");
                    tacc_val_convert(
                        dimension,
                        tacc_get_basic_type(namespaces->basic_types, TYK_UINT));
                    curr_type->extra.array->dimension =
                        tacc_u64_clone(dimension->value.int_value);
                    tacc_val_free(dimension);
                } else {
                    curr_type->kind = TYK_VLA;
                    curr_type->extra.vla_size_expr =
                        curr_declarator->extra.arr_decl->dim_expr;
                }
            }
            tacc_type_list_push(sub_type->derived_array_types, curr_type);
            curr_declarator = curr_declarator->extra.arr_decl->sub_declarator;
            continue;
        }
        /* function declarator */
        sub_type = tacc_type_to_pointer(namespaces->target->pointer_ty,
                                        curr_type,
                                        curr_declarator->indirection_level);
        curr_type = tacc_type_new();
        curr_type->kind = TYK_FN;
        tacc_type_list_push(sub_type->derived_func_types, curr_type);
        curr_type->extra.function = tacc_function_type_new();
        curr_type->extra.function->return_type = sub_type;
        tacc_type_adjust_function(namespaces,
                                  curr_type->extra.function,
                                  curr_declarator->extra.func_decl);
        curr_declarator = curr_declarator->extra.func_decl->sub_declarator;
    }
}

static void tacc_struct_push_field(struct tacc_namespaces *types,
                                   struct tacc_struct_type *ty,
                                   struct tacc_field *field) {
    size_t alignment;

    TACC_UNUSED(types);

    alignment = tacc_type_alignment_p2(field->type);
    if (alignment > ty->alignment_p2) {
        ty->alignment_p2 = alignment;
    }

    tacc_field_list_push(ty->fields, field);
}
static void tacc_union_push_field(struct tacc_namespaces *types,
                                  struct tacc_union_type *ty,
                                  struct tacc_field *field) {
    size_t alignment;
    size_t size;

    TACC_UNUSED(types);

    alignment = tacc_type_alignment_p2(field->type);
    size = tacc_type_size(field->type);
    if (alignment > ty->alignment_p2) {
        ty->alignment_p2 = alignment;
    }
    if (size > ty->size) {
        ty->size = size;
    }

    tacc_field_list_push(ty->fields, field);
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

static struct tacc_struct_type *
tacc_eval_struct(struct tacc_namespaces *namespaces,
                 struct tacc_struct_decl_list *struct_fields) {
    struct tacc_struct_decl_list_entry *entry;
    struct tacc_struct_declarator_list_entry *declarator_entry;
    struct tacc_struct_type *ty;
    struct tacc_field *field;
    struct tacc_type *base_ty;
    struct tacc_type *adjusted_ty;
    size_t i;
    size_t j;
    size_t bit_offset;

    ty = tacc_struct_type_new();
    bit_offset = 0;
    for (i = 0; i < tacc_struct_decl_list_len(struct_fields); i = i + 1) {
        entry = tacc_struct_decl_list_get(struct_fields, i);
        base_ty =
            tacc_type_from_decl_type(namespaces, entry->content->base_type);
        for (j = 0;
             j < tacc_struct_declarator_list_len(entry->content->declarators);
             j = j + 1) {
            declarator_entry =
                tacc_struct_declarator_list_get(entry->content->declarators, j);

            if (declarator_entry->content->underlying != NULL) {
                field = tacc_field_new();
                adjusted_ty = tacc_type_adjust_from_declarator(
                    namespaces, base_ty, declarator_entry->content->underlying);
                field->type = adjusted_ty;
                field->name =
                    tacc_get_name(namespaces,
                                  tacc_declarator_name(
                                      declarator_entry->content->underlying));
            } else {
                field = NULL;
                adjusted_ty = base_ty;
            }

            if (declarator_entry->content->bitfield_size == NULL) {
                bit_offset = tacc_align_up(
                    bit_offset, 3 + tacc_type_alignment_p2(adjusted_ty));
                if (field != NULL) {
                    field->offset = bit_offset >> ((unsigned) 3);
                    tacc_struct_push_field(namespaces, ty, field);
                }
                bit_offset = bit_offset + (tacc_type_size(adjusted_ty) << 3);
                continue;
            } else {
                tacc_assert(ASSERT_TODO, 0, "evaluate bitfields in structures");
            }
        }
    }
    ty->size = tacc_align_up(bit_offset >> ((unsigned) 3), ty->alignment_p2);

    return ty;
}

static struct tacc_union_type *
tacc_eval_union(struct tacc_namespaces *namespaces,
                struct tacc_struct_decl_list *struct_fields) {
    struct tacc_struct_decl_list_entry *entry;
    struct tacc_struct_declarator_list_entry *declarator_entry;
    struct tacc_union_type *ty;
    struct tacc_field *field;
    struct tacc_type *base_ty;
    struct tacc_type *adjusted_ty;
    size_t i;
    size_t j;

    ty = tacc_union_type_new();
    for (i = 0; i < tacc_struct_decl_list_len(struct_fields); i = i + 1) {
        entry = tacc_struct_decl_list_get(struct_fields, i);
        base_ty =
            tacc_type_from_decl_type(namespaces, entry->content->base_type);
        for (j = 0;
             j < tacc_struct_declarator_list_len(entry->content->declarators);
             j = j + 1) {
            declarator_entry =
                tacc_struct_declarator_list_get(entry->content->declarators, j);
            adjusted_ty = tacc_type_adjust_from_declarator(
                namespaces, base_ty, declarator_entry->content->underlying);
            field = tacc_field_new();
            field->type = adjusted_ty;
            field->name = tacc_get_name(
                namespaces,
                tacc_declarator_name(declarator_entry->content->underlying));
            field->offset = 0;
            if (declarator_entry->content->bitfield_size == NULL) {
                tacc_union_push_field(namespaces, ty, field);
                continue;
            } else {
                tacc_assert(ASSERT_TODO, 0, "evaluate bitfields in unions");
            }
        }
    }

    return ty;
}

static struct tacc_type *
tacc_ns_get_named_type(struct tacc_namespaces *namespaces, uint32_t name_ref) {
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

static struct tacc_type *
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

static struct tacc_type *tacc_ns_add_new_named_type_or_bind(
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
    if (ty->kind == TYK_STRUCT) {
        tacc_assert(ASSERT_DIAG,
                    existing->extra.structure == NULL,
                    "struct %s redefined",
                    name);
        existing->extra.structure = ty->extra.structure;
        ty->extra.structure = NULL;
    } else {
        tacc_assert(ASSERT_DIAG,
                    existing->extra.onion == NULL,
                    "union %s redefined",
                    name);
        existing->extra.onion = ty->extra.onion;
    }
    tacc_type_free(ty);

    return existing;
}

static struct tacc_type *tacc_ns_get_builtin_type(
    struct tacc_namespaces *namespaces, enum tacc_builtin_type_name ty_name) {
    struct tacc_type_list_entry *entry;
    entry = tacc_type_list_get(namespaces->builtin_types, ty_name);
    return entry->content;
}

struct tacc_type *tacc_type_from_decl_type(struct tacc_namespaces *namespaces,
                                           struct tacc_decl_type *type) {
    enum tacc_type_kind base_type;
    uint32_t typespec;
    struct tacc_type *ty;
    struct tacc_type_list_entry *entry;
    tacc_bool is_forward_declare;

    typespec = type->spec_qual_flags & ~((uint32_t) TYPEQUAL_CONST |
                                         TYPEQUAL_RESTRICT | TYPEQUAL_VOLATILE);

    switch (typespec) {
    case TYPESPEC_BOOL:
        base_type = TYK_BOOL;
        break;
    case TYPESPEC_CHAR:
        base_type = TYK_CHAR;
        break;
    case /* TYPESPEC_UNSIGNED | TYPESPEC_CHAR */ 0x9:
        base_type = TYK_UCHAR;
        break;
    case /* TYPESPEC_SIGNED | TYPESPEC_CHAR */ 0xa:
        base_type = TYK_SCHAR;
        break;
    case TYPESPEC_SHORT:
    case /* TYPESPEC_SHORT | TYPESPEC_INT */ 0x30:
    case /* TYPESPEC_SHORT | TYPESPEC_SIGNED */ 0x12:
    case /* TYPESPEC_SHORT | TYPESPEC_INT | TYPESPEC_SIGNED */ 0x32:
        base_type = TYK_SSHORT;
        break;
    case /* TYPESPEC_SHORT | TYPESPEC_UNSIGNED | TYPESPEC_INT */ 0x31:
    case /* TYPESPEC_SHORT | TYPESPEC_UNSIGNED */ 0x11:
        base_type = TYK_USHORT;
        break;
    case 0:
    case TYPESPEC_INT:
    case TYPESPEC_SIGNED:
    case /* TYPESPEC_INT | TYPESPEC_SIGNED */ 0x22:
        base_type = TYK_SINT;
        break;
    case TYPESPEC_UNSIGNED:
    case /* TYPESPEC_INT | TYPESPEC_UNSIGNED */ 0x21:
        base_type = TYK_UINT;
        break;
    case TYPESPEC_LONG:
    case /* TYPESPEC_LONG | TYPESPEC_SIGNED */ 0x42:
    case /* TYPESPEC_LONG | TYPESPEC_INT */ 0x60:
    case /* TYPESPEC_LONG | TYPESPEC_INT | TYPESPEC_SIGNED */ 0x62:
        base_type = TYK_SLONG;
        break;
    case /* TYPESPEC_LONG | TYPESPEC_UNSIGNED */ 0x41:
    case /* TYPESPEC_LONG | TYPESPEC_UNSIGNED | TYPESPEC_INT */ 0x61:
        base_type = TYK_ULONG;
        break;
    case TYPESPEC_LONG_2:
    case /* TYPESPEC_LONG_2 | TYPESPEC_SIGNED */ 0x82:
    case /* TYPESPEC_LONG_2 | TYPESPEC_INT */ 0xa0:
    case /* TYPESPEC_LONG_2 | TYPESPEC_INT | TYPESPEC_SIGNED */ 0xa2:
        base_type = TYK_SLONGLONG;
        break;
    case /* TYPESPEC_LONG_2 | TYPESPEC_UNSIGNED */ 0x81:
    case /* TYPESPEC_LONG_2 | TYPESPEC_INT | TYPESPEC_UNSIGNED */ 0xa1:
        base_type = TYK_ULONGLONG;
        break;
    case TYPESPEC_DOUBLE:
        base_type = TYK_DOUBLE;
        break;
    case /* TYPESPEC_LONG | TYPESPEC_DOUBLE */ 0x240:
        base_type = TYK_LONGDOUBLE;
        break;
    case TYPESPEC_FLOAT:
        base_type = TYK_FLOAT;
        break;
    case TYPESPEC_VOID:
        base_type = TYK_VOID;
        break;
    case TYPESPEC_ENUM:
        base_type = TYK_ENUM;
        if (type->extra.enumerators == NULL) {
            tacc_assert(ASSERT_DIAG,
                        type->name_ref != 0,
                        "anonymous unspecified enumeration");
            ty = tacc_ns_get_named_type(namespaces, type->name_ref);
            tacc_assert(ASSERT_DIAG,
                        ty != NULL,
                        "forward declaration of enum %s",
                        tacc_dynstring_as_str(
                            tacc_get_name(namespaces, type->name_ref)));
        } else {
            ty = tacc_type_new();
            ty->kind = TYK_ENUM;
            ty->extra.enumeration = tacc_enumeration_type_new();
            ty->extra.enumeration->underlying_type =
                tacc_eval_enumerators(namespaces, type->extra.enumerators);
            if (type->name_ref != 0) {
                ty->name_ref = type->name_ref;
                ty = tacc_ns_add_new_named_type_or_bind(namespaces, ty);
            } else {
                tacc_type_list_push(namespaces->anonymous_types, ty);
            }
        }
        return ty->extra.enumeration->underlying_type;
    case TYPESPEC_STRUCT:
    case TYPESPEC_UNION:
        if (typespec == TYPESPEC_STRUCT) {
            base_type = TYK_STRUCT;
        } else {
            base_type = TYK_UNION;
        }
        if (type->extra.struct_fields == NULL) {
            tacc_assert(ASSERT_DIAG,
                        type->name_ref != 0,
                        "anonymous unspecified struct/union");
            ty = tacc_ns_get_named_type_or_forwdecl(
                namespaces, type->name_ref, base_type, &is_forward_declare);
            if (is_forward_declare) {
                if (base_type == TYK_STRUCT) {
                    ty->extra.structure = NULL;
                } else {
                    ty->extra.onion = NULL;
                }
            }
        } else {
            ty = tacc_type_new();
            ty->kind = base_type;
            if (typespec == TYPESPEC_STRUCT) {
                ty->extra.structure =
                    tacc_eval_struct(namespaces, type->extra.struct_fields);
            } else {
                ty->extra.onion =
                    tacc_eval_union(namespaces, type->extra.struct_fields);
            }
            if (type->name_ref != 0) {
                ty->name_ref = type->name_ref;
                /*
                 * May result in merge of past forward-declaration,
                 * returning the tacc_type from that forward-declaration.
                 */
                ty = tacc_ns_add_new_named_type_or_bind(namespaces, ty);
            } else {
                tacc_type_list_push(namespaces->anonymous_types, ty);
            }
        }
        return ty;
    case TYPESPEC_TYPEDEF:
        ty = tacc_ns_get_typedef(namespaces, type->name_ref);
        tacc_assert(
            ASSERT_DIAG,
            ty != NULL,
            "non-existent typedef: %s",
            tacc_dynstring_as_str(tacc_get_name(namespaces, type->name_ref)));
        return ty;
    case TYPESPEC_BUILTIN:
        ty = tacc_ns_get_builtin_type(namespaces, type->extra.builtin_type);
        return ty;
    default:
        tacc_assert(ASSERT_ICE, 0, "type unsupported as of now");
        return NULL;
    }

    entry = tacc_type_list_get(namespaces->basic_types, base_type);
    ty = entry->content;

    return ty;
}

void tacc_ns_add_typedef(struct tacc_namespaces *namespaces,
                         uint32_t name_ref,
                         struct tacc_type *ty) {
    struct tacc_named_type *named_type;

    tacc_assert(ASSERT_DIAG,
                tacc_ns_get_typedef(namespaces, name_ref) == NULL,
                "redefinition of typedef");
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

struct tacc_val *tacc_const_eval(struct tacc_namespaces *namespaces,
                                 struct tacc_expr *expr) {
    struct tacc_eval_context ctx;

    ctx.basic_types = namespaces->basic_types;
    ctx.global_objects = namespaces->global_objects;
    ctx.target = namespaces->target;

    return tacc_expr_const_eval(expr, &ctx);
}
