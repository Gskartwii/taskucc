#include "type.h"
#include "dynarray.h"
#include "soft_u64.h"
#include <string.h>

MK_DYNARRAY_OVER(tacc_type_list,
                 tacc_type_list_entry,
                 struct tacc_type *,
                 tacc_type_list_new,
                 tacc_type_list_init,
                 tacc_type_list_get,
                 tacc_type_list_push,
                 tacc_type_list_pop,
                 tacc_type_list_len,
                 tacc_type_free,
                 tacc_type_list_free)

MK_DYNARRAY_OVER(tacc_field_list,
                 tacc_field_list_entry,
                 struct tacc_field *,
                 tacc_field_list_new,
                 tacc_field_list_init,
                 tacc_field_list_get,
                 tacc_field_list_push,
                 tacc_field_list_pop,
                 tacc_field_list_len,
                 tacc_field_free,
                 tacc_field_list_free)

tacc_bool tacc_type_is_character(struct tacc_type *type) {
    return type->kind == TYK_CHAR || type->kind == TYK_UCHAR ||
           type->kind == TYK_SCHAR;
}

tacc_bool tacc_type_is_signed(struct tacc_type *type) {
    if (!tacc_type_is_integral(type)) {
        return 0;
    }
    return type->extra.int_repr->is_signed;
}

size_t tacc_type_bit_width(struct tacc_type *type) {
    if (type->kind == TYK_PTR) {
        return type->extra.pointer.repr->bit_width;
    }
    if (type->kind == TYK_LVALUE) {
        return type->extra.lvalue->repr->bit_width;
    }

    if (tacc_type_kind_is_floating(type->kind)) {
        return type->extra.float_repr->bit_width;
    }

    tacc_assert(ASSERT_ICE,
                tacc_type_kind_is_integral(type->kind),
                "cannot take bit width val for non-integral type");
    return type->extra.int_repr->bit_width;
}

size_t tacc_type_size(struct tacc_type *type) {
    struct tacc_int_type *ty;

    switch (type->kind) {
    case TYK_FLOAT:
    case TYK_DOUBLE:
    case TYK_LONGDOUBLE:
        return type->extra.float_repr->bit_width >> ((unsigned) 3);
    case TYK_VOID:
        tacc_assert(ASSERT_DIAG, 0, "cannot take size of void");
        return 0;
    case TYK_PTR:
        return type->extra.pointer.repr->bit_width >> ((unsigned) 3);
    case TYK_LVALUE:
        return type->extra.lvalue->repr->bit_width >> ((unsigned) 3);
    case TYK_STRUCT:
    case TYK_UNION:
        return type->extra.structure->size;
    case TYK_ENUM:
        return tacc_type_size(type->extra.enumeration->underlying_type);
    case TYK_ARRAY:
        tacc_assert(ASSERT_TODO,
                    type->extra.array->dimension->high == 0,
                    "array too large for sizeof");
        /* TODO: overflow in multiplication? */
        return tacc_type_size(type->extra.array->element_type) *
               type->extra.array->dimension->low;
    case TYK_INCOMPLETE_ARRAY:
        tacc_assert(
            ASSERT_DIAG, 0, "cannot take size of incomplete array type");
        return 0;
    case TYK_VLA:
        tacc_assert(ASSERT_DIAG, 0, "cannot take constant size of VLA.");
        return 0;
    case TYK_DECAYING_VLA:
        tacc_assert(
            ASSERT_DIAG, 0, "cannot take constant size of decaying VLA.");
        return 0;
    case TYK_FN:
        tacc_assert(ASSERT_DIAG, 0, "cannot take size of function");
        return 0;
    default:
        ty = type->extra.int_repr;
        break;
    }

    return ty->bit_width >> ((unsigned) 3);
}

size_t tacc_type_alignment_p2(struct tacc_type *type) {
    struct tacc_int_type *ty;

    switch (type->kind) {
    case TYK_FLOAT:
    case TYK_DOUBLE:
    case TYK_LONGDOUBLE:
        return type->extra.float_repr->alignment_p2;
    case TYK_VOID:
        tacc_assert(ASSERT_DIAG, 0, "cannot take alignment of void");
        return 0;
    case TYK_PTR:
        return type->extra.pointer.repr->alignment_p2;
    case TYK_LVALUE:
        return type->extra.lvalue->repr->alignment_p2;
    case TYK_STRUCT:
    case TYK_UNION:
        return type->extra.structure->alignment_p2;
    case TYK_ENUM:
        return tacc_type_alignment_p2(type->extra.enumeration->underlying_type);
    case TYK_ARRAY:
    case TYK_INCOMPLETE_ARRAY:
    case TYK_VLA:
    case TYK_DECAYING_VLA:
        return tacc_type_alignment_p2(type->extra.array->element_type);
    case TYK_FN:
        tacc_assert(ASSERT_DIAG, 0, "cannot take alignment of function");
        return 0;
    default:
        ty = type->extra.int_repr;
        break;
    }

    return ty->alignment_p2;
}

tacc_bool tacc_type_is_subset(struct tacc_type *subset,
                              struct tacc_type *superset) {
    struct tacc_u64 *max_val_superset;
    struct tacc_u64 *min_val_superset;
    struct tacc_u64 *max_val_subset;
    struct tacc_u64 *min_val_subset;

    if (tacc_type_is_signed(subset)) {
        if (!tacc_type_is_signed(superset)) {
            return 0;
        }
        min_val_subset = subset->extra.int_repr->min;
        min_val_superset = superset->extra.int_repr->min;
        if (tacc_u64_slt(min_val_superset, min_val_subset)) {
            return 0;
        }
    }

    max_val_subset = subset->extra.int_repr->max;
    max_val_superset = superset->extra.int_repr->max;
    if (tacc_u64_ugt(max_val_superset, max_val_subset)) {
        return 0;
    }
    return 1;
}

tacc_bool tacc_int_type_has_compatible_repr(struct tacc_type *a,
                                            struct tacc_type *b) {
    struct tacc_u64 *max_val_b;
    struct tacc_u64 *min_val_b;
    struct tacc_u64 *max_val_a;
    struct tacc_u64 *min_val_a;

    if (tacc_type_is_signed(a)) {
        if (!tacc_type_is_signed(b)) {
            return 0;
        }
        min_val_a = a->extra.int_repr->min;
        min_val_b = b->extra.int_repr->min;
        if (!tacc_u64_eq(min_val_b, min_val_a)) {
            return 0;
        }
    } else if (tacc_type_is_signed(b)) {
        return 0;
    }

    max_val_a = a->extra.int_repr->max;
    max_val_b = b->extra.int_repr->max;
    if (!tacc_u64_eq(max_val_b, max_val_a)) {
        return 0;
    }
    return 1;
}

tacc_bool tacc_type_is_compatible(struct tacc_type *a, struct tacc_type *b) {
    struct tacc_function_type *a_fn;
    struct tacc_function_type *b_fn;
    struct tacc_type_list_entry *a_entry;
    struct tacc_type_list_entry *b_entry;
    size_t i;

    if (a == b) {
        return 1;
    }
    if (a->kind != b->kind) {
        return 0;
    }
    if (a->kind == TYK_PTR) {
        return tacc_type_is_compatible(a->extra.pointer.pointee,
                                       b->extra.pointer.pointee);
    }
    if (a->kind == TYK_FN) {
        if (b->kind != TYK_FN) {
            return 0;
        }
        a_fn = a->extra.function;
        b_fn = a->extra.function;
        if (!tacc_type_is_compatible(a_fn->return_type, b_fn->return_type)) {
            return 0;
        }
        if (a_fn->param_types == NULL || b_fn->param_types == NULL) {
            return 1;
        }
        if (a_fn->is_vararg != b_fn->is_vararg) {
            return 0;
        }
        if (tacc_type_list_len(a_fn->param_types) !=
            tacc_type_list_len(b_fn->param_types)) {
            return 0;
        }
        for (i = 0; i < tacc_type_list_len(a_fn->param_types); i = i + 1) {
            a_entry = tacc_type_list_get(a_fn->param_types, i);
            b_entry = tacc_type_list_get(b_fn->param_types, i);
            if (!tacc_type_is_compatible(a_entry->content, b_entry->content)) {
                return 0;
            }
        }
        return 1;
    }
    tacc_assert(ASSERT_TODO,
                tacc_type_is_arithmetic(a),
                "compatibility of non-arithmetic types");
    return 0;
}

enum tacc_int_rank tacc_type_rank(enum tacc_type_kind kind) {
    switch (kind) {
    case TYK_BOOL:
        return IRANK_BOOL;
    case TYK_CHAR:
    case TYK_UCHAR:
    case TYK_SCHAR:
        return IRANK_CHAR;
    case TYK_USHORT:
    case TYK_SSHORT:
        return IRANK_SHORT;
    case TYK_UINT:
    case TYK_SINT:
        return IRANK_INT;
    case TYK_ULONG:
    case TYK_SLONG:
        return IRANK_LONG;
    case TYK_ULONGLONG:
    case TYK_SLONGLONG:
        return IRANK_LLONG;
    default:
        tacc_assert(ASSERT_ICE, 0, "cannot compute rank for non-integral type");
        return 0;
    }
}

enum tacc_type_kind tacc_type_to_unsigned(enum tacc_type_kind kind) {
    switch (kind) {
    case TYK_CHAR:
    case TYK_UCHAR:
    case TYK_SCHAR:
        return TYK_UCHAR;
    case TYK_USHORT:
    case TYK_SSHORT:
        return TYK_USHORT;
    case TYK_UINT:
    case TYK_SINT:
        return TYK_UINT;
    case TYK_ULONG:
    case TYK_SLONG:
        return TYK_ULONG;
    case TYK_ULONGLONG:
    case TYK_SLONGLONG:
        return TYK_ULONGLONG;
    case TYK_BOOL:
        return TYK_BOOL;
    default:
        tacc_assert(
            ASSERT_ICE, 0, "can't convert non-integral type kind to unsigned");
        return 0;
    }
}

void tacc_struct_union_type_free(struct tacc_struct_union_type *type) {
    tacc_field_list_free(type->fields);
    tacc_free(type->fields);
    tacc_free(type);
}

void tacc_enumeration_type_free(struct tacc_enumeration_type *type) {
    tacc_free(type);
}

void tacc_type_free(struct tacc_type *type) {
    switch (type->kind) {
    case TYK_LVALUE:
        tacc_free(type->extra.lvalue);
        break;
    case TYK_ARRAY:
    case TYK_INCOMPLETE_ARRAY:
    case TYK_VLA:
    case TYK_DECAYING_VLA:
        tacc_array_type_free(type->extra.array);
        break;
    case TYK_FN:
        tacc_function_type_free(type->extra.function);
        break;
    case TYK_STRUCT:
    case TYK_UNION:
        if (type->extra.structure != NULL) {
            tacc_struct_union_type_free(type->extra.structure);
        }
        break;
    case TYK_ENUM:
        if (type->extra.enumeration != NULL) {
            tacc_enumeration_type_free(type->extra.enumeration);
        }
        break;
    default:
        break;
    }

    if (type->derived_ptr != NULL) {
        tacc_type_free(type->derived_ptr);
    }
    if (type->derived_lvalue != NULL) {
        tacc_type_free(type->derived_lvalue);
    }
    tacc_type_list_free(type->derived_types);
    tacc_free(type->derived_types);
    tacc_free(type);
}

struct tacc_type *tacc_type_new(void) {
    struct tacc_type *type;

    type = tacc_malloc(sizeof(struct tacc_type));
    type->kind = TYK_SINT;
    type->name_ref = 0;
    type->derived_types = tacc_type_list_new();
    type->derived_ptr = NULL;
    type->derived_lvalue = NULL;

    return type;
}

struct tacc_array_type *tacc_array_type_new(void) {
    struct tacc_array_type *type;

    type = tacc_malloc(sizeof(struct tacc_array_type));
    type->element_type = NULL;
    type->dimension = NULL;

    return type;
}

struct tacc_function_type *tacc_function_type_new(void) {
    struct tacc_function_type *type;

    type = tacc_malloc(sizeof(struct tacc_function_type));
    type->param_types = NULL;
    type->is_vararg = 0;
    type->return_type = NULL;

    return type;
}

struct tacc_type *tacc_get_basic_type(struct tacc_type_list *basic_types,
                                      enum tacc_type_kind kind) {
    struct tacc_type_list_entry *ty_entry;
    size_t i;

    for (i = 0; i < tacc_type_list_len(basic_types); i = i + 1) {
        ty_entry = tacc_type_list_get(basic_types, i);
        if (ty_entry->content->kind == kind) {
            return ty_entry->content;
        }
    }
    tacc_assert(ASSERT_ICE, 0, "couldn't find registred type for basic type");
    return NULL;
}

tacc_bool tacc_type_kind_is_integral(enum tacc_type_kind type_kind) {
    switch (type_kind) {
    case TYK_CHAR:
    case TYK_UCHAR:
    case TYK_SCHAR:
    case TYK_USHORT:
    case TYK_SSHORT:
    case TYK_UINT:
    case TYK_SINT:
    case TYK_ULONG:
    case TYK_SLONG:
    case TYK_ULONGLONG:
    case TYK_SLONGLONG:
    case TYK_BOOL:
    case TYK_ENUM:
        return 1;
    default:
        return 0;
    }
}

tacc_bool tacc_type_kind_is_floating(enum tacc_type_kind type_kind) {
    switch (type_kind) {
    case TYK_FLOAT:
    case TYK_DOUBLE:
    case TYK_LONGDOUBLE:
        return 1;
    default:
        return 0;
    }
}

tacc_bool tacc_type_kind_is_array(enum tacc_type_kind type_kind) {
    switch (type_kind) {
    case TYK_ARRAY:
    case TYK_INCOMPLETE_ARRAY:
    case TYK_VLA:
    case TYK_DECAYING_VLA:
        return 1;
    default:
        return 0;
    }
}

tacc_bool tacc_type_is_floating(struct tacc_type *ty) {
    return tacc_type_kind_is_floating(ty->kind);
}

tacc_bool tacc_type_kind_is_arithmetic(enum tacc_type_kind kind) {
    if (tacc_type_kind_is_integral(kind)) {
        return 1;
    }
    if (tacc_type_kind_is_floating(kind)) {
        return 1;
    }
    return 0;
}

tacc_bool tacc_type_is_arithmetic(struct tacc_type *type) {
    return tacc_type_kind_is_arithmetic(type->kind);
}

tacc_bool tacc_type_is_array(struct tacc_type *type) {
    return tacc_type_kind_is_array(type->kind);
}

tacc_bool tacc_type_is_integral(struct tacc_type *type) {
    if (tacc_type_kind_is_integral(type->kind)) {
        return 1;
    }
    return 0;
}

tacc_bool tacc_type_kind_is_scalar(enum tacc_type_kind type_kind) {
    if (tacc_type_kind_is_arithmetic(type_kind)) {
        return 1;
    }
    return type_kind == TYK_PTR;
}

tacc_bool tacc_type_is_scalar(struct tacc_type *type) {
    return tacc_type_kind_is_scalar(type->kind);
}

void tacc_array_type_free(struct tacc_array_type *array_type) {
    if (array_type->dimension != NULL) {
        tacc_free(array_type->dimension);
    }
    tacc_free(array_type);
}

void tacc_function_type_free(struct tacc_function_type *function_type) {
    /*
     * do not use tacc_type_list_free, that would free the borrowed contents.
     * Only free the list.
     */
    if (function_type->param_types != NULL) {
        tacc_free(function_type->param_types->list->buffer);
        tacc_free(function_type->param_types->list);
        tacc_free(function_type->param_types);
    }
    tacc_free(function_type);
}

static struct tacc_type *tacc_mk_basic_type(struct tacc_int_type *repr,
                                            enum tacc_type_kind kind) {
    struct tacc_type *type;

    type = tacc_type_new();
    type->kind = kind;
    type->extra.int_repr = repr;

    return type;
}

static struct tacc_type *tacc_mk_basic_ftype(struct tacc_float_type *repr,
                                             enum tacc_type_kind kind) {
    struct tacc_type *type;

    type = tacc_type_new();
    type->kind = kind;
    type->extra.float_repr = repr;

    return type;
}

struct tacc_type *tacc_type_to_pointer(struct tacc_ptr_type *repr,
                                       struct tacc_type *base_type,
                                       size_t indirection_level) {
    struct tacc_type *ty;
    size_t i;

    ty = base_type;
    for (i = 0; i < indirection_level; i = i + 1) {
        if (ty->derived_ptr != NULL) {
            ty = ty->derived_ptr;
            continue;
        }
        ty->derived_ptr = tacc_type_new();
        ty->derived_ptr->kind = TYK_PTR;
        ty->derived_ptr->extra.pointer.pointee = ty;
        ty->derived_ptr->extra.pointer.repr = repr;
        ty = ty->derived_ptr;
    }

    return ty;
}

struct tacc_type *tacc_type_to_lvalue(struct tacc_ptr_type *repr,
                                      struct tacc_type *base_type) {
    tacc_assert(
        ASSERT_ICE, base_type->kind != TYK_LVALUE, "making lvalue to lvalue!");
    if (base_type->derived_lvalue != NULL) {
        return base_type->derived_lvalue;
    }
    base_type->derived_lvalue = tacc_type_new();
    base_type->derived_lvalue->kind = TYK_LVALUE;
    base_type->derived_lvalue->extra.lvalue =
        tacc_malloc(sizeof(struct tacc_lvalue_type));
    base_type->derived_lvalue->extra.lvalue->repr = repr;
    base_type->derived_lvalue->extra.lvalue->underlying = base_type;
    base_type->derived_lvalue->extra.lvalue->bitfield_size = 0;
    base_type->derived_lvalue->extra.lvalue->bitfield_offset = 0;

    return base_type->derived_lvalue;
}

struct tacc_type *tacc_type_to_lvalue_bitfield(struct tacc_ptr_type *repr,
                                               struct tacc_type *base_type,
                                               int bitfield_size,
                                               int bitfield_offset) {
    struct tacc_type *derived_lvalue;

    tacc_assert(
        ASSERT_ICE, base_type->kind != TYK_LVALUE, "making lvalue to lvalue!");
    derived_lvalue = tacc_type_new();
    derived_lvalue->kind = TYK_LVALUE;
    derived_lvalue->extra.lvalue = tacc_malloc(sizeof(struct tacc_lvalue_type));
    derived_lvalue->extra.lvalue->repr = repr;
    derived_lvalue->extra.lvalue->underlying = base_type;
    derived_lvalue->extra.lvalue->bitfield_size = bitfield_size;
    derived_lvalue->extra.lvalue->bitfield_offset = bitfield_offset;
    tacc_type_list_push(base_type->derived_types, derived_lvalue);

    return derived_lvalue;
}

struct tacc_type *tacc_type_to_array(struct tacc_type *base_type,
                                     uint32_t length) {
    struct tacc_type *ty;

    ty = tacc_type_new();
    ty->kind = TYK_ARRAY;
    ty->extra.array = tacc_array_type_new();
    ty->extra.array->element_type = base_type;
    ty->extra.array->dimension = tacc_u64_new();
    tacc_u64_from_u32(ty->extra.array->dimension, length);

    tacc_type_list_push(base_type->derived_types, ty);

    return ty;
}

void tacc_gen_basic_types(struct tacc_target *target,
                          struct tacc_type_list *into) {
    tacc_type_list_push(into, tacc_mk_basic_type(target->cchar, TYK_CHAR));
    tacc_type_list_push(into, tacc_mk_basic_type(target->uchar, TYK_UCHAR));
    tacc_type_list_push(into, tacc_mk_basic_type(target->schar, TYK_SCHAR));
    tacc_type_list_push(into, tacc_mk_basic_type(target->ushort, TYK_USHORT));
    tacc_type_list_push(into, tacc_mk_basic_type(target->sshort, TYK_SSHORT));
    tacc_type_list_push(into, tacc_mk_basic_type(target->uint, TYK_UINT));
    tacc_type_list_push(into, tacc_mk_basic_type(target->sint, TYK_SINT));
    tacc_type_list_push(into, tacc_mk_basic_type(target->ulong, TYK_ULONG));
    tacc_type_list_push(into, tacc_mk_basic_type(target->slong, TYK_SLONG));
    tacc_type_list_push(into,
                        tacc_mk_basic_type(target->ullong, TYK_ULONGLONG));
    tacc_type_list_push(into,
                        tacc_mk_basic_type(target->sllong, TYK_SLONGLONG));
    tacc_type_list_push(into, tacc_mk_basic_ftype(target->float_ty, TYK_FLOAT));
    tacc_type_list_push(into,
                        tacc_mk_basic_ftype(target->double_ty, TYK_DOUBLE));
    tacc_type_list_push(
        into, tacc_mk_basic_ftype(target->ldouble_ty, TYK_LONGDOUBLE));
    tacc_type_list_push(into, tacc_mk_basic_type(target->bool_ty, TYK_BOOL));
    tacc_type_list_push(into, tacc_mk_basic_type(NULL, TYK_VOID));
}

struct tacc_enumeration_type *tacc_enumeration_type_new(void) {
    struct tacc_enumeration_type *type;

    type = tacc_malloc(sizeof(struct tacc_enumeration_type));
    type->underlying_type = NULL;

    return type;
}

struct tacc_struct_union_type *tacc_struct_union_type_new(void) {
    struct tacc_struct_union_type *type;

    type = tacc_malloc(sizeof(struct tacc_struct_union_type));
    type->alignment_p2 = 0;
    type->size = 0;
    type->fields = tacc_field_list_new();

    return type;
}

struct tacc_field *tacc_field_new(void) {
    struct tacc_field *type;

    type = tacc_malloc(sizeof(struct tacc_field));
    type->type = NULL;
    type->name = NULL;

    type->is_bitfield = 0;
    type->bit_offset = 0;
    type->bit_width = 0;
    type->offset = 0;
    type->owned_name = 0;

    return type;
}

void tacc_field_free(struct tacc_field *field) {
    if (field->owned_name) {
        tacc_dynstring_free(field->name);
    }

    /* field names are interned and should not be freed here */
    tacc_free(field);
}

struct tacc_field *tacc_field_list_find(struct tacc_field_list *list,
                                        char *field_name) {
    struct tacc_field_list_entry *field_entry;
    struct tacc_field *found;
    size_t i;

    for (i = 0; i < tacc_field_list_len(list); i = i + 1) {
        field_entry = tacc_field_list_get(list, i);
        if (field_entry->content->name == NULL) {
            found = tacc_field_list_find(
                field_entry->content->type->extra.structure->fields,
                field_name);
            if (found != NULL) {
                return found;
            }
            continue;
        }
        if (!strcmp(tacc_dynstring_as_str(field_entry->content->name),
                    field_name)) {
            return field_entry->content;
        }
    }

    return NULL;
}

int tacc_field_list_find_offset(struct tacc_field_list *list,
                                char *field_name) {
    struct tacc_field_list_entry *field_entry;
    int found;
    size_t i;

    for (i = 0; i < tacc_field_list_len(list); i = i + 1) {
        field_entry = tacc_field_list_get(list, i);
        if (field_entry->content->name == NULL) {
            found = tacc_field_list_find_offset(
                field_entry->content->type->extra.structure->fields,
                field_name);
            if (found != -1) {
                return (int) (field_entry->content->offset) + found;
            }
            continue;
        }
        if (!strcmp(tacc_dynstring_as_str(field_entry->content->name),
                    field_name)) {
            return (int) (field_entry->content->offset);
        }
    }

    return -1;
}

tacc_bool tacc_type_kind_needs_promotions(enum tacc_type_kind kind) {
    return kind == TYK_CHAR || kind == TYK_SCHAR || kind == TYK_UCHAR ||
           kind == TYK_BOOL || kind == TYK_USHORT || kind == TYK_SSHORT;
}

enum tacc_type_kind
tacc_type_usual_arithmetic_conversions(enum tacc_conversion_kind *kind_out,
                                       struct tacc_type *left,
                                       struct tacc_type *right,
                                       struct tacc_type_list *basic_types) {
    enum tacc_type_kind a_type;
    enum tacc_type_kind b_type;
    enum tacc_int_rank a_rank;
    enum tacc_int_rank b_rank;
    enum tacc_type_kind common_type;

    a_type = left->kind;
    b_type = right->kind;

    if (a_type == TYK_LONGDOUBLE) {
        *kind_out = CONV_RIGHT;
        return TYK_LONGDOUBLE;
    }
    if (b_type == TYK_LONGDOUBLE) {
        *kind_out = CONV_LEFT;
        return TYK_LONGDOUBLE;
    }
    if (a_type == TYK_DOUBLE) {
        *kind_out = CONV_RIGHT;
        return TYK_DOUBLE;
    }
    if (b_type == TYK_DOUBLE) {
        *kind_out = CONV_LEFT;
        return TYK_DOUBLE;
    }
    if (a_type == TYK_FLOAT) {
        *kind_out = CONV_RIGHT;
        return TYK_FLOAT;
    }
    if (b_type == TYK_FLOAT) {
        *kind_out = CONV_LEFT;
        return TYK_FLOAT;
    }

    tacc_assert(ASSERT_ICE,
                tacc_type_is_integral(left) && tacc_type_is_integral(right),
                "arith conversions for non-arithmetic types");

    if (tacc_type_kind_needs_promotions(a_type)) {
        if (tacc_type_kind_needs_promotions(b_type)) {
            *kind_out = CONV_BOTH;
            return TYK_SINT;
        }
        if (b_type == TYK_SINT) {
            *kind_out = CONV_LEFT;
            return TYK_SINT;
        }
        a_type = TYK_SINT;
        left = tacc_get_basic_type(basic_types, TYK_SINT);
    } else if (tacc_type_kind_needs_promotions(b_type)) {
        if (a_type == TYK_SINT) {
            *kind_out = CONV_RIGHT;
            return TYK_SINT;
        }
        b_type = TYK_SINT;
        right = tacc_get_basic_type(basic_types, TYK_SINT);
    }

    if (a_type == b_type) {
        *kind_out = CONV_NONE;
        return a_type;
    }

    a_rank = tacc_type_rank(a_type);
    b_rank = tacc_type_rank(b_type);

    if (tacc_type_is_signed(left) == tacc_type_is_signed(right)) {
        /* same signedness => convert to the higher-ranked of the types */
        if (a_rank <= b_rank) {
            *kind_out = CONV_LEFT;
            return b_type;
        }
        *kind_out = CONV_RIGHT;
        return a_type;
    }
    if (!tacc_type_is_signed(left) && (b_rank <= a_rank)) {
        *kind_out = CONV_RIGHT;
        return a_type;
    }
    if (!tacc_type_is_signed(right) && (a_rank <= b_rank)) {
        *kind_out = CONV_LEFT;
        return b_type;
    }
    if (tacc_type_is_signed(left) && tacc_type_is_subset(right, left)) {
        *kind_out = CONV_RIGHT;
        return a_type;
    }
    if (tacc_type_is_signed(right) && tacc_type_is_subset(right, left)) {
        *kind_out = CONV_LEFT;
        return b_type;
    }
    if (tacc_type_is_signed(right)) {
        common_type = b_type;
    } else {
        common_type = a_type;
    }
    common_type = tacc_type_to_unsigned(common_type);
    *kind_out = CONV_BOTH;
    return common_type;
}

struct tacc_type *tacc_type_normalize_function_param(struct tacc_ptr_type *repr,
                                                     struct tacc_type *ty) {
    switch (ty->kind) {
    case TYK_CHAR:
    case TYK_UCHAR:
    case TYK_SCHAR:
    case TYK_USHORT:
    case TYK_SSHORT:
    case TYK_UINT:
    case TYK_SINT:
    case TYK_ULONG:
    case TYK_SLONG:
    case TYK_ULONGLONG:
    case TYK_SLONGLONG:
    case TYK_FLOAT:
    case TYK_DOUBLE:
    case TYK_LONGDOUBLE:
    case TYK_BOOL:
    case TYK_PTR:
    case TYK_UNION:
    case TYK_ENUM:
    case TYK_STRUCT:
        return ty;
    case TYK_VOID:
        tacc_assert(ASSERT_DIAG, 0, "void cannot appear as function param");
        return NULL;
    case TYK_ARRAY:
    case TYK_INCOMPLETE_ARRAY:
    case TYK_VLA:
    case TYK_DECAYING_VLA:
        return tacc_type_to_pointer(repr, ty->extra.array->element_type, 1);
    case TYK_FN:
        return tacc_type_to_pointer(repr, ty, 1);
    default:
        tacc_assert(ASSERT_ICE, 0, "unknown tyk");
        return NULL;
    }
}

tacc_bool tacc_type_is_ptr_to(struct tacc_type *ty, enum tacc_type_kind kind) {
    if (ty->kind != TYK_PTR) {
        return 0;
    }
    return ty->extra.pointer.pointee->kind == kind;
}
