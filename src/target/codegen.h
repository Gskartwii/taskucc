#ifndef TACC_TARGET_CODEGEN
#define TACC_TARGET_CODEGEN

#include "../codegen.h"
#include "call_itf.h"
#include "compile.h"
#include "machine.h"

struct tacc_cg_state;
struct tacc_target_cg_state;

struct tacc_target_cg_state *tacc_target_cg_state_new(void);
void tacc_target_cg_int(struct tacc_cg_state *state, struct tacc_val *val);
void tacc_target_cg_float(struct tacc_cg_state *state, int index);
void tacc_target_cg_string(struct tacc_cg_state *state,
                           int index,
                           struct tacc_type *ty);
void tacc_target_cg_adjust_top_for_return(struct tacc_cg_state *state,
                                          struct tacc_callitf *itf);
void tacc_target_cg_jump_to_return(struct tacc_cg_state *state);
void tacc_target_cg_prelude(struct tacc_compiler *compiler);
void tacc_target_cg_state_free(struct tacc_target_cg_state *state);
tacc_bool tacc_type_needs_reg_pair(struct tacc_type *ty);
void tacc_target_cg_ext_top(struct tacc_cg_state *state,
                            struct tacc_type *to_type,
                            tacc_bool is_sext);
void tacc_target_cg_convert_float(struct tacc_cg_state *state,
                                  struct tacc_type *to_type);
void tacc_target_cg_narrow_top(struct tacc_cg_state *state,
                               struct tacc_type *to_type,
                               tacc_bool is_sext);
void tacc_target_cg_move_reg_reg(struct tacc_cg_state *state,
                                 uint32_t from_reg,
                                 uint32_t to_reg);
void tacc_target_cg_xchg_reg_reg(struct tacc_cg_state *state,
                                 uint32_t reg_a,
                                 uint32_t reg_b);
void tacc_target_cg_move_f_reg_reg(struct tacc_cg_state *state,
                                   uint32_t from_reg,
                                   uint32_t to_reg,
                                   struct tacc_type *as_ty);
void tacc_target_cg_dup(struct tacc_cg_state *state);
void tacc_target_cg_addrof_var(struct tacc_cg_state *state,
                               struct tacc_local_var *var);
void tacc_target_cg_deref_int(struct tacc_cg_state *state,
                              struct tacc_type *int_type);
void tacc_target_cg_deref_float(struct tacc_cg_state *state,
                                struct tacc_type *float_type);

enum tacc_cg_membase {
    /* sp/fp: descriptor is a signed offset (cast to int32_t) */
    MEMBASE_SP,
    MEMBASE_FP,

    /* descriptor is a register id */
    MEMBASE_REG,
};

void tacc_target_cg_memcpy(struct tacc_cg_state *state,
                           enum tacc_cg_membase src_base,
                           uint32_t src_descriptor,
                           enum tacc_cg_membase dst_base,
                           uint32_t dst_descriptor,
                           size_t size,
                           size_t alignment);
void tacc_target_cg_deref_into_scratch(struct tacc_cg_state *state,
                                       struct tacc_type *type);
void tacc_target_cg_store_int(struct tacc_cg_state *state,
                              struct tacc_type *int_type);
void tacc_target_cg_store_float(struct tacc_cg_state *state,
                                struct tacc_type *float_type);
void tacc_target_cg_finalize(struct tacc_cg_state *state);
void tacc_target_cg_addrof_obj(struct tacc_cg_state *state,
                               struct tacc_global_object *object);
void tacc_target_cg_alloc_stack(struct tacc_cg_state *state, size_t space);
void tacc_target_cg_dealloc_stack(struct tacc_cg_state *state, size_t space);
void tacc_target_cg_load_scratch_part(struct tacc_cg_state *state,
                                      int offset,
                                      uint32_t to_reg,
                                      struct tacc_type *as_type);
void tacc_target_cg_move_scratch_to_stack(struct tacc_cg_state *state,
                                          int from_fp_offset,
                                          int to_sp_offset,
                                          size_t size);
void tacc_target_cg_addrof_scratch(struct tacc_cg_state *state,
                                   uint32_t to_reg,
                                   int offset);
void tacc_target_cg_store_reg_to_scratch(struct tacc_cg_state *state,
                                         int offset,
                                         uint32_t reg,
                                         struct tacc_type *ty,
                                         tacc_bool in_prelude);
void tacc_target_cg_store_f_reg_to_scratch(struct tacc_cg_state *state,
                                           int offset,
                                           uint32_t reg,
                                           struct tacc_type *ty,
                                           tacc_bool in_prelude);
void tacc_target_cg_store_reg_pair_to_scratch(struct tacc_cg_state *state,
                                              int offset,
                                              uint32_t reg,
                                              uint32_t reg_2);
void tacc_target_cg_call_top(struct tacc_cg_state *state,
                             struct tacc_callitf *itf);
void tacc_target_cg_normalize_retval(struct tacc_cg_state *state,
                                     struct tacc_callitf *itf,
                                     struct tacc_type *return_ty);
uint32_t tacc_target_cg_reg_class_of_type(struct tacc_type *ty);
void tacc_target_cg_copy_param(struct tacc_cg_state *state,
                               struct tacc_callitf_part *param,
                               struct tacc_local_var *locvar);
void tacc_target_cg_prepare_arg(struct tacc_cg_state *state,
                                struct tacc_slot *slot,
                                struct tacc_callitf_part *itf_part);
void tacc_target_cg_binop(struct tacc_cg_state *state,
                          enum tacc_expr_kind binop_kind,
                          struct tacc_type *output_type);
void tacc_target_cg_float_binop(struct tacc_cg_state *state,
                                enum tacc_expr_kind binop_kind,
                                struct tacc_type *output_type);
int tacc_target_cg_branch_if_false(struct tacc_cg_state *state,
                                   int to_label_maybe);
uint32_t tacc_target_cg_branch_if_false_saving_reg(struct tacc_cg_state *state,
                                                   int to_label);
uint32_t tacc_target_cg_branch_if_true_saving_reg(struct tacc_cg_state *state,
                                                  int to_label);
int tacc_target_cg_branch(struct tacc_cg_state *state, int to_label_maybe);
int tacc_target_cg_emit_label(struct tacc_cg_state *state, int label_id_maybe);
void tacc_target_cg_branch_named_label(struct tacc_cg_state *state,
                                       struct tacc_string *name);
void tacc_target_cg_emit_named_label(struct tacc_cg_state *state,
                                     struct tacc_string *name);

struct tacc_type *tacc_target_new_va_list_type(struct tacc_compiler *compiler);
void tacc_target_cg_va_start(struct tacc_cg_state *state);
void tacc_target_cg_va_copy(struct tacc_cg_state *state);
void tacc_target_cg_va_arg(struct tacc_cg_state *state,
                           struct tacc_type *arg_type);

#endif
