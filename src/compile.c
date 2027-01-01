#include "compile.h"
#include "codegen.h"
#include "decl.h"
#include "dynarray.h"
#include "dynstring.h"
#include "expr.h"
#include "global_object.h"
#include "initializer.h"
#include "machine.h"
#include "namespaces.h"
#include "predef_func.h"
#include "soft_float.h"
#include "soft_u64.h"
#include "target/codegen.h"
#include "type.h"
#include "util.h"
#include <stdarg.h>

static void tacc_ident_free(uint32_t ident) { TACC_UNUSED(ident); }

MK_DYNARRAY_OVER(tacc_ident_list,
                 tacc_ident_list_entry,
                 uint32_t,
                 tacc_ident_list_new,
                 tacc_ident_list_init,
                 tacc_ident_list_get,
                 tacc_ident_list_push,
                 tacc_ident_list_pop,
                 tacc_ident_list_len,
                 tacc_ident_free,
                 tacc_ident_list_free)

#ifndef __M2__
__attribute__((format(printf, 2, 3)))
#endif
void tacc_compile_output_directive(struct tacc_compiler *compiler,
                                   char *directive_fmt,
                                   ...) {
    va_list va;

    TACC_UNUSED(compiler);

    va_start(va, directive_fmt);
    fprintf(compiler->out_file, "\n\t.");
    vfprintf(compiler->out_file, directive_fmt, va);
    va_end(va);
}

#ifndef __M2__
__attribute__((format(printf, 2, 3)))
#endif
void tacc_compile_output(struct tacc_compiler *compiler, char *fmt, ...) {
    va_list va;

    TACC_UNUSED(compiler);

    va_start(va, fmt);
    vfprintf(compiler->out_file, fmt, va);
    va_end(va);
}

static void tacc_compile_output_int(struct tacc_compiler *compiler,
                                    struct tacc_u64 *int_val,
                                    size_t bits) {
    size_t i;
    struct tacc_u64 aux;

    tacc_compile_output_directive(compiler, "byte ");

    for (i = 0; i < bits; i = i + 8) {
        if (i != 0) {
            tacc_compile_output(compiler, ", ");
        }
        tacc_u64_rsh_n(&aux, int_val, (int) i);
        tacc_compile_output(compiler, "%u", (unsigned) (aux.low & 0xFF));
    }
}

static void tacc_compile_serialize_int(char *buf,
                                       struct tacc_type *as_type,
                                       struct tacc_u64 *integer) {
    char *pos;
    size_t length;
    size_t i;
    struct tacc_u64 aux;

    length = tacc_type_size(as_type);
    for (i = 0; i < length; i = i + 1) {
        tacc_u64_rsh_n(&aux, integer, (int) (8 * i));
        pos = buf + i;
        *pos = (char) (aux.low & 0xFF);
    }
}

struct tacc_compile_sym_ref {
    struct tacc_string *name;
    int32_t delta;
};

DECL_DYNARRAY_OVER(tacc_ptr_val_list,
                   tacc_ptr_val_list_entry,
                   struct tacc_ptr_val *,
                   tacc_ptr_val_list_new,
                   tacc_ptr_val_list_init,
                   tacc_ptr_val_list_get,
                   tacc_ptr_val_list_push,
                   tacc_ptr_val_list_pop,
                   tacc_ptr_val_list_len,
                   tacc_ptr_val_list_free)
MK_DYNARRAY_OVER(tacc_ptr_val_list,
                 tacc_ptr_val_list_entry,
                 struct tacc_ptr_val *,
                 tacc_ptr_val_list_new,
                 tacc_ptr_val_list_init,
                 tacc_ptr_val_list_get,
                 tacc_ptr_val_list_push,
                 tacc_ptr_val_list_pop,
                 tacc_ptr_val_list_len,
                 tacc_ptr_val_free,
                 tacc_ptr_val_list_free)

int tacc_compile_emit_string_lit(struct tacc_compiler *compiler,
                                 struct tacc_string *string) {
    int index;
    size_t i;

    index = compiler->local_obj_index;
    compiler->local_obj_index = index + 1;

    tacc_compile_output_directive(compiler, "data");
    tacc_compile_output(compiler, "\n.Lstring_%d:", index);

    for (i = 0; i < tacc_dynstring_len(string); i = i + 1) {
        tacc_compile_output_directive(
            compiler, "byte 0x%x", (unsigned) tacc_dynstring_at(string, i));
    }
    tacc_compile_output_directive(compiler, "byte 0");
    tacc_compile_output(compiler, "\n");

    return index;
}

static void tacc_compile_serialize_ptr(struct tacc_compiler *compiler,
                                       uint16_t *symbol_location,
                                       struct tacc_ptr_val_list *vals,
                                       struct tacc_val *val) {
    int string_lit_id;
    size_t vals_len;

    if (val->string_literal != NULL) {
        string_lit_id =
            tacc_compile_emit_string_lit(compiler, val->string_literal);
        val->value.ptr_value->str = tacc_dynstring_new();
        tacc_dynstring_printf(
            val->value.ptr_value->str, ".Lstring_%d", string_lit_id);
        val->value.ptr_value->is_owned_string = 1;
    }

    vals_len = tacc_ptr_val_list_len(vals);
    tacc_assert(
        ASSERT_ICE, vals_len < 0xFFFF, "too many pointers in one initializer");

    *symbol_location = (uint16_t) (vals_len + 1);
    tacc_ptr_val_list_push(vals, val->value.ptr_value);
}

static void tacc_compile_data(struct tacc_compiler *compiler,
                              struct tacc_type *for_type,
                              struct tacc_string *name,
                              struct tacc_initializer *initializer,
                              enum tacc_storage_class storage,
                              struct tacc_eval_context *ctx) {
    struct tacc_init_command_list *cmd_list;
    struct tacc_init_command_list_entry *entry;
    struct tacc_val *val;
    struct tacc_ptr_val_list *symbol_refs;
    struct tacc_ptr_val_list_entry *symbol_ref;
    struct tacc_u64 aux_u64;
    size_t obj_size;
    size_t i;
    char *obj_buf;
    uint16_t *symbol_mask;
    char *obj_location;
    uint16_t *symbol_location;
    tacc_bool is_integral;

    /* may update for_type to turn it from incomplete to complete array */
    cmd_list = tacc_init_evaluate_initializer(initializer, for_type, ctx);
    obj_size = tacc_type_size(for_type);
    obj_buf = tacc_malloc(obj_size);
    symbol_refs = tacc_ptr_val_list_new();
    symbol_mask = tacc_malloc(2 * obj_size);

    /*
     * TODO: we take sizeof() at eval time; this means types defined therein
     * would be defined at eval time... ugh.
     */
    for (i = 0; i < tacc_init_command_list_len(cmd_list); i = i + 1) {
        entry = tacc_init_command_list_get(cmd_list, i);
        obj_location = obj_buf + entry->content->offset;
        symbol_location =
            (uint16_t *) (((char *) symbol_mask) + entry->content->offset * 2);
        memset(symbol_location, 0, tacc_type_size(entry->content->as_type) * 2);

        if (entry->content->kind == INITCMD_CLEAR) {
            /* request to zero out region */
            memset(obj_location, 0, tacc_type_size(entry->content->as_type));
            continue;
        }
        if (entry->content->kind == INITCMD_INT) {
            tacc_u64_from_i32(&aux_u64, entry->content->stored.stored_int);
            tacc_compile_serialize_int(
                obj_location, entry->content->as_type, &aux_u64);
            continue;
        }

        is_integral = tacc_type_is_integral(entry->content->as_type);
        tacc_assert(ASSERT_TODO,
                    is_integral || entry->content->as_type->kind == TYK_PTR,
                    "non-integral/pointer static initializers");

        val = tacc_expr_const_eval(entry->content->stored.stored_expr, ctx, 0);
        tacc_assert(
            ASSERT_DIAG, val != NULL, "non-constant static initializer");
        if (val->type->kind == TYK_LVALUE) {
            val->type = val->type->extra.lvalue->underlying;
            tacc_assert(
                ASSERT_DIAG,
                val->type->kind == TYK_ARRAY,
                "plain non-stringliteral lvalue is not a static initializer");
            tacc_assert(
                ASSERT_DIAG,
                tacc_type_is_character(val->type->extra.array->element_type),
                "plain non-stringliteral lvalue is not a static initializer");
        }

        if (is_integral) {
            tacc_val_convert(val, entry->content->as_type);
            tacc_compile_serialize_int(
                obj_location, entry->content->as_type, val->value.int_value);
        } else {
            tacc_val_convert(val, entry->content->as_type);
            tacc_compile_serialize_ptr(
                compiler, symbol_location, symbol_refs, val);
            /* serialize_ptr takes ownership of ptr_value */
            val->value.ptr_value = NULL;
        }

        tacc_val_free(val);
        val = NULL;
        continue;
    }
    tacc_init_command_list_free(cmd_list);
    tacc_free(cmd_list);
    cmd_list = NULL;

    tacc_compile_output_directive(compiler, "data");
    if (storage == STORAGE_UNSPECIFIED || storage == STORAGE_EXTERN) {
        tacc_compile_output_directive(
            compiler, "global %s", tacc_dynstring_as_str(name));
    }
    tacc_compile_output_directive(
        compiler, "type %s, %%object", tacc_dynstring_as_str(name));
    tacc_compile_output_directive(
        compiler, "p2align %d", (int) tacc_type_alignment_p2(for_type));
    tacc_compile_output(compiler, "\n%s:", tacc_dynstring_as_str(name));
    for (i = 0; i < obj_size; TACC_UNUSED(0)) {
        obj_location = obj_buf + i;
        symbol_location = (uint16_t *) (((char *) symbol_mask) + i * 2);
        if (*symbol_location != 0) {
            symbol_ref = tacc_ptr_val_list_get(
                symbol_refs, (size_t) ((*symbol_location) - 1));
            tacc_assert(ASSERT_TODO,
                        symbol_ref->content->offset->high == 0,
                        "large/negative offset in ptr initializer");
            tacc_compile_output_directive(
                compiler,
                "%dbyte %s+%x",
                (int) (compiler->target->pointer_ty->bit_width / 8),
                tacc_dynstring_as_str(symbol_ref->content->str),
                symbol_ref->content->offset->low);
            i = i + (compiler->target->pointer_ty->bit_width / 8);
        } else {
            tacc_compile_output_directive(
                compiler, "byte 0x%x", (uint32_t) ((*obj_location) & 0xFF));
            i = i + 1;
        }
    }
    tacc_free(obj_buf);
    tacc_free(symbol_mask);
    tacc_ptr_val_list_free(symbol_refs);
    tacc_free(symbol_refs);
    obj_buf = NULL;
}

static void tacc_compile_function_def(struct tacc_compiler *compiler,
                                      struct tacc_decl *function_def,
                                      struct tacc_eval_context *ctx) {
    struct tacc_string *func_name;
    struct tacc_type *function_type;
    struct tacc_cg_state *state;
    struct tacc_global_object *global_object;
    uint32_t name_ref;

    function_type =
        tacc_eval_declarator(ctx,
                             tacc_eval_type(ctx, function_def->base_type),
                             function_def->extra.func_def->func_declaration);

    name_ref =
        tacc_declarator_name(function_def->extra.func_def->func_declaration);
    global_object = tacc_compile_declare(
        compiler, function_type, name_ref, function_def->storage_class);
    tacc_assert(
        ASSERT_DIAG,
        !global_object->seen_definition,
        "function %s redefined",
        tacc_dynstring_as_str(tacc_get_name(ctx->namespaces, name_ref)));
    global_object->seen_definition = 1;

    if (function_type->extra.function->param_types == NULL) {
        function_type->extra.function->param_types = tacc_type_list_new();
        tacc_assert(ASSERT_TODO,
                    function_def->extra.func_def->old_style_param_list == NULL,
                    "old-style function parameter types");
    }

    state = tacc_cg_state_new(compiler);
    tacc_cg_compile_function(
        state, function_def->extra.func_def, function_type->extra.function);

    tacc_compile_output_directive(compiler, "text");
    func_name = tacc_get_name(
        compiler->namespaces,
        tacc_declarator_name(function_def->extra.func_def->func_declaration));

    if (function_def->storage_class == STORAGE_EXTERN ||
        function_def->storage_class == STORAGE_UNSPECIFIED) {
        tacc_compile_output_directive(
            compiler, "globl %s", tacc_dynstring_as_str(func_name));
    } else {
        tacc_assert(ASSERT_DIAG,
                    function_def->storage_class == STORAGE_STATIC,
                    "unexpected storage class on function definition");
    }

    tacc_compile_output(compiler, "\n%s:", tacc_dynstring_as_str(func_name));
    tacc_cg_finalize(state);
    tacc_compile_output(
        compiler, "%s", tacc_dynstring_as_str(state->prelude_buffer));
    tacc_compile_output(
        compiler, "%s", tacc_dynstring_as_str(state->code_buffer));

    tacc_cg_state_free(state);
    state = NULL;
}

static void tacc_compile_declare_predef(struct tacc_compiler *compiler,
                                        enum tacc_predef_func_id id,
                                        struct tacc_type *arg_ty,
                                        struct tacc_type *ret_ty) {
    struct tacc_global_object *object;
    struct tacc_type *func_ty;

    object = tacc_global_object_new();
    object->is_enumerator = 0;
    object->name_ref = (uint32_t) -id;

    func_ty = tacc_type_new();
    func_ty->kind = TYK_FN;
    func_ty->extra.function = tacc_function_type_new();
    func_ty->extra.function->return_type = ret_ty;
    func_ty->extra.function->param_types = tacc_type_list_new();
    tacc_type_list_push(func_ty->extra.function->param_types, arg_ty);
    object->extra.obj_type = func_ty;

    tacc_ns_add_global_object(compiler->namespaces, object);
    tacc_type_list_push(ret_ty->derived_types, func_ty);
}

static void tacc_compile_declare_predef_2(struct tacc_compiler *compiler,
                                          enum tacc_predef_func_id id,
                                          struct tacc_type *arg_ty_1,
                                          struct tacc_type *arg_ty_2,
                                          struct tacc_type *ret_ty) {
    struct tacc_global_object *object;
    struct tacc_type *func_ty;

    object = tacc_global_object_new();
    object->is_enumerator = 0;
    object->name_ref = (uint32_t) -id;

    func_ty = tacc_type_new();
    func_ty->kind = TYK_FN;
    func_ty->extra.function = tacc_function_type_new();
    func_ty->extra.function->return_type = ret_ty;
    func_ty->extra.function->param_types = tacc_type_list_new();
    tacc_type_list_push(func_ty->extra.function->param_types, arg_ty_1);
    tacc_type_list_push(func_ty->extra.function->param_types, arg_ty_2);
    object->extra.obj_type = func_ty;

    tacc_ns_add_global_object(compiler->namespaces, object);
    tacc_type_list_push(ret_ty->derived_types, func_ty);
}

static void tacc_compile_init_predef(struct tacc_compiler *compiler) {
    struct tacc_type *longdouble;
    struct tacc_type *sfloat;
    struct tacc_type *dfloat;
    struct tacc_type *llongint;
    struct tacc_type *llonguint;
    struct tacc_type *sint;
    struct tacc_type_list *basic_types;

    basic_types = compiler->namespaces->basic_types;
    longdouble = tacc_get_basic_type(basic_types, TYK_LONGDOUBLE);
    sfloat = tacc_get_basic_type(basic_types, TYK_FLOAT);
    dfloat = tacc_get_basic_type(basic_types, TYK_DOUBLE);
    llongint = tacc_get_basic_type(basic_types, TYK_SLONGLONG);
    llonguint = tacc_get_basic_type(basic_types, TYK_ULONGLONG);
    sint = tacc_get_basic_type(basic_types, TYK_SINT);

    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_fixtfdi");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_fixunstfdi");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_floatditf");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_floatunsditf");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_fixtfsi");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_trunctfsf2");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_trunctfdf2");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_extendsftf2");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_extenddftf2");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_muldi3");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_divdi3");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_udivdi3");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_moddi3");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_umoddi3");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_addtf3");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_subtf3");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_multf3");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_divtf3");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_eqtf2");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_netf2");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_letf2");
    tacc_ns_add_predef_name(compiler->namespaces, "__taccrt_lttf2");

    tacc_compile_declare_predef(
        compiler, PREDEF__TACCRT_FIXTFDI, longdouble, llongint);
    tacc_compile_declare_predef(
        compiler, PREDEF__TACCRT_FIXUNSTFDI, longdouble, llonguint);
    tacc_compile_declare_predef(
        compiler, PREDEF__TACCRT_FLOATDITF, llongint, longdouble);
    tacc_compile_declare_predef(
        compiler, PREDEF__TACCRT_FLOATUNSDITF, llonguint, longdouble);
    tacc_compile_declare_predef(
        compiler, PREDEF__TACCRT_FIXTFSI, longdouble, sint);
    tacc_compile_declare_predef(
        compiler, PREDEF__TACCRT_TRUNCTFSF2, longdouble, sfloat);
    tacc_compile_declare_predef(
        compiler, PREDEF__TACCRT_TRUNCTFDF2, longdouble, dfloat);
    tacc_compile_declare_predef(
        compiler, PREDEF__TACCRT_EXTENDSFTF2, sfloat, longdouble);
    tacc_compile_declare_predef(
        compiler, PREDEF__TACCRT_EXTENDDFTF2, dfloat, longdouble);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_MULDI3, llongint, llongint, llongint);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_DIVDI3, llongint, llongint, llongint);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_UDIVDI3, llonguint, llonguint, llonguint);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_MODDI3, llongint, llongint, llongint);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_UMODDI3, llonguint, llonguint, llonguint);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_ADDTF3, longdouble, longdouble, longdouble);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_SUBTF3, longdouble, longdouble, longdouble);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_MULTF3, longdouble, longdouble, longdouble);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_DIVTF3, longdouble, longdouble, longdouble);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_EQTF2, longdouble, longdouble, sint);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_NETF2, longdouble, longdouble, sint);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_LETF2, longdouble, longdouble, sint);
    tacc_compile_declare_predef_2(
        compiler, PREDEF__TACCRT_LTTF2, longdouble, longdouble, sint);
}

static void tacc_compile_init_builtin_types(struct tacc_compiler *compiler) {
    tacc_type_list_push(compiler->namespaces->builtin_types,
                        tacc_target_new_va_list_type(compiler->namespaces));
}

void tacc_compile_prelude(struct tacc_compiler *compiler) {
    tacc_compile_init_predef(compiler);
    tacc_compile_init_builtin_types(compiler);
    tacc_target_cg_prelude(compiler);
}

static void tacc_compile_typedef(struct tacc_compiler *compiler,
                                 struct tacc_decl *decl,
                                 struct tacc_eval_context *ctx) {
    struct tacc_type *type;
    struct tacc_type *derived_type;
    struct tacc_init_declarator_list_entry *entry;
    struct tacc_init_declarator *declarator;
    uint32_t ty_name;
    size_t i;

    type = tacc_eval_type(ctx, decl->base_type);

    for (i = 0; i < tacc_init_declarator_list_len(decl->extra.declarators);
         i = i + 1) {
        entry = tacc_init_declarator_list_get(decl->extra.declarators, i);
        ty_name = tacc_declarator_name(entry->content->declarator);
        declarator = entry->content;
        tacc_assert(ASSERT_DIAG,
                    declarator->initializer == NULL,
                    "initializer on a typedef");
        derived_type = tacc_eval_declarator(ctx, type, declarator->declarator);

        tacc_ns_add_typedef(compiler->namespaces, ty_name, derived_type);
    }
}

struct tacc_global_object *
tacc_compile_declare(struct tacc_compiler *compiler,
                     struct tacc_type *derived_type,
                     uint32_t name,
                     enum tacc_storage_class storage) {
    struct tacc_global_object *global_object;

    global_object = tacc_ns_resolve_global(compiler->namespaces, name);

    if (global_object == NULL) {
        global_object = tacc_global_object_new();
        global_object->is_enumerator = 0;
        global_object->name_ref = name;
        global_object->extra.obj_type = derived_type;
        tacc_ns_add_global_object(compiler->namespaces, global_object);
    } else {
        tacc_assert(ASSERT_DIAG,
                    !global_object->is_enumerator,
                    "enumerator name reused for external definition");
        tacc_assert(ASSERT_DIAG,
                    tacc_type_is_compatible(global_object->extra.obj_type,
                                            derived_type),
                    "global object redefinition has incompatible type");
        /* TODO: check that storage classes are compatible */
    }

    if (derived_type->kind == TYK_FN) {
        if (storage == STORAGE_STATIC) {
            return global_object;
        }
        tacc_assert(ASSERT_DIAG,
                    storage == STORAGE_EXTERN || storage == STORAGE_UNSPECIFIED,
                    "bad storage class on function declaration");
        tacc_compile_output_directive(
            compiler,
            "globl %s",
            tacc_dynstring_as_str(tacc_get_name(compiler->namespaces, name)));
    }

    return global_object;
}

void tacc_compile_top_decl(struct tacc_compiler *compiler,
                           struct tacc_decl *decl,
                           struct tacc_eval_context *ctx) {
    struct tacc_type *type;
    struct tacc_type *derived_type;
    struct tacc_global_object *global_object;
    size_t i;
    struct tacc_init_declarator_list_entry *entry;
    struct tacc_init_declarator *declarator;
    uint32_t data_name;

    if (decl->kind == DECL_FUNCTION_DEF) {
        tacc_compile_function_def(compiler, decl, ctx);
        tacc_compile_output(compiler, "\n");
        return;
    }
    if (decl->storage_class == STORAGE_TYPEDEF) {
        tacc_compile_typedef(compiler, decl, ctx);
        return;
    }
    type = tacc_eval_type(ctx, decl->base_type);
    for (i = 0; i < tacc_init_declarator_list_len(decl->extra.declarators);
         i = i + 1) {
        entry = tacc_init_declarator_list_get(decl->extra.declarators, i);
        data_name = tacc_declarator_name(entry->content->declarator);
        declarator = entry->content;
        derived_type = tacc_eval_declarator(ctx, type, declarator->declarator);
        global_object = tacc_compile_declare(
            compiler, derived_type, data_name, decl->storage_class);

        if (derived_type->kind == TYK_FN) {
            tacc_assert(ASSERT_DIAG,
                        declarator->initializer == NULL,
                        "attempt to initialize a function");
            continue;
        }

        if (declarator->initializer == NULL) {
            if (decl->storage_class != STORAGE_EXTERN &&
                !global_object->seen_definition) {
                tacc_global_object_list_push(compiler->maybe_tentative_globals,
                                             global_object);
            }
        } else {
            tacc_assert(ASSERT_DIAG,
                        !global_object->seen_definition,
                        "two initializers for global object");
            global_object->seen_definition = 1;
            tacc_compile_data(compiler,
                              derived_type,
                              tacc_get_name(compiler->namespaces, data_name),
                              declarator->initializer,
                              decl->storage_class,
                              ctx);
        }
    }
    tacc_compile_output(compiler, "\n");
}

int tacc_compile_emit_local_float(struct tacc_compiler *compiler,
                                  struct tacc_f128 *float_value) {
    int index;
    struct tacc_u64 u64_part;
    struct tacc_u64 u64_part_2;
    uint16_t f80_high16;

    index = compiler->local_obj_index;
    compiler->local_obj_index = index + 1;

    tacc_compile_output_directive(compiler, "data");
    tacc_compile_output_directive(
        compiler,
        "p2align %d",
        (int) (compiler->target->ldouble_ty->alignment_p2));
    tacc_compile_output(compiler, "\n.Lfloat_%d:", index);
    if (compiler->target->ldouble_ty->bit_width == 80) {
        tacc_f128_serialize_round_f80(&u64_part, &f80_high16, float_value);
        /* little endian */
        tacc_compile_output_int(compiler, &u64_part, 64);
        tacc_compile_output_directive(
            compiler, "byte %u", (unsigned) (f80_high16 & 0xFF));
        tacc_compile_output_directive(
            compiler,
            "byte %u",
            (unsigned) ((f80_high16 >> ((unsigned) 8)) & 0xFF));
    } else {
        tacc_f128_serialize_f128(&u64_part, &u64_part_2, float_value);
        tacc_compile_output_int(compiler, &u64_part, 64);
        tacc_compile_output_int(compiler, &u64_part_2, 64);
    }
    tacc_compile_output(compiler, "\n");

    return index;
}

void tacc_compile_coda(struct tacc_compiler *compiler) {
    struct tacc_global_object_list_entry *entry;
    struct tacc_type *ty;
    size_t i;

    for (i = 0;
         i < tacc_global_object_list_len(compiler->maybe_tentative_globals);
         i = i + 1) {
        entry =
            tacc_global_object_list_get(compiler->maybe_tentative_globals, i);
        if (entry->content->seen_definition) {
            /* defined after being initially tentative */
            continue;
        }
        ty = entry->content->extra.obj_type;
        tacc_compile_output_directive(compiler, "data");
        tacc_compile_output_directive(
            compiler, "p2align %d", (int) tacc_type_alignment_p2(ty));
        tacc_compile_output(
            compiler,
            "\n%s:",
            tacc_dynstring_as_str(
                tacc_get_name(compiler->namespaces, entry->content->name_ref)));
        tacc_compile_output_directive(
            compiler, "zero %d", (int) tacc_type_size(ty));
    }
    tacc_compile_output(compiler, "\n");
}
