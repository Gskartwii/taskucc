#ifndef TACC_CODEGEN_H
#define TACC_CODEGEN_H

#include "call_itf.h"
#include "compile.h"
#include "decl.h"
#include "dynarray.h"
#include "machine.h"
#include "predef_func.h"
#include "type.h"

enum tacc_place_kind {
    PLACE_NONE,
    PLACE_REGISTER,
    PLACE_REGISTER_PAIR,
    PLACE_SCRATCH,
    PLACE_FLOAT_REGISTER,
};

struct tacc_slot {
    enum tacc_place_kind place_kind;
    struct tacc_type *ty;
    union {
        uint32_t reg;
        struct {
            uint32_t reg;
            uint32_t reg_2;
        } pair;
        int offset;
    } place;
};

struct tacc_local_var {
    uint32_t name_ref;
    struct tacc_type *ty;
    int offset;
};

DECL_DYNARRAY_OVER(tacc_slot_list,
                   tacc_slot_list_entry,
                   struct tacc_slot *,
                   tacc_slot_list_new,
                   tacc_slot_list_init,
                   tacc_slot_list_get,
                   tacc_slot_list_push,
                   tacc_slot_list_pop,
                   tacc_slot_list_len,
                   tacc_slot_list_free)

DECL_DYNHASH_OVER_U32(tacc_local_var_map,
                      tacc_local_var_map_entry,
                      struct tacc_local_var *,
                      tacc_local_var_map_new,
                      tacc_local_var_map_init,
                      tacc_local_var_map_get,
                      tacc_local_var_map_insert,
                      tacc_local_var_map_fill_count,
                      tacc_local_var_map_free)

DECL_DYNARRAY_OVER(tacc_label_list,
                   tacc_label_list_entry,
                   int,
                   tacc_label_list_new,
                   tacc_label_list_init,
                   tacc_label_list_get,
                   tacc_label_list_push,
                   tacc_label_list_pop,
                   tacc_label_list_len,
                   tacc_label_list_free)

struct tacc_cg_switch_case {
    struct tacc_val *discriminator;
    int label;
};

DECL_DYNARRAY_OVER(tacc_cg_switch_case_list,
                   tacc_cg_switch_case_list_entry,
                   struct tacc_cg_switch_case *,
                   tacc_cg_switch_case_list_new,
                   tacc_cg_switch_case_list_init,
                   tacc_cg_switch_case_list_get,
                   tacc_cg_switch_case_list_push,
                   tacc_cg_switch_case_list_pop,
                   tacc_cg_switch_case_list_len,
                   tacc_cg_switch_case_list_free)

struct tacc_cg_switch {
    int default_label;
    struct tacc_cg_switch_case_list *cases;
};

DECL_DYNARRAY_OVER(tacc_cg_switch_list,
                   tacc_cg_switch_list_entry,
                   struct tacc_cg_switch *,
                   tacc_cg_switch_list_new,
                   tacc_cg_switch_list_init,
                   tacc_cg_switch_list_get,
                   tacc_cg_switch_list_push,
                   tacc_cg_switch_list_pop,
                   tacc_cg_switch_list_len,
                   tacc_cg_switch_list_free)

struct tacc_cg_state {
    struct tacc_function_type *func_type;
    struct tacc_target_cg_state *target_state;
    struct tacc_compiler *compiler;
    struct tacc_slot_list *stack;
    struct tacc_string *code_buffer;
    struct tacc_string *prelude_buffer;
    struct tacc_ident_list *param_names;
    struct tacc_local_var_map *locals;
    struct tacc_callitf *interface;
    struct tacc_label_list *continue_stack;
    struct tacc_label_list *break_stack;
    struct tacc_cg_switch_list *switch_stack;

    size_t num_local_bytes;
    uint32_t clobbered_registers;
    uint32_t func_name;
    int label_counter;
};

struct tacc_cg_state *tacc_cg_state_new(struct tacc_compiler *compiler);
struct tacc_local_var *tacc_local_var_new(void);

void tacc_cg_compile_function(struct tacc_cg_state *state,
                              struct tacc_funcdef *func_def,
                              struct tacc_function_type *func_type);
void tacc_cg_slot_spill(struct tacc_cg_state *state, struct tacc_slot *slot);
void tacc_cg_push_reg(struct tacc_cg_state *state,
                      uint32_t reg,
                      struct tacc_type *ty);
void tacc_cg_push_freg(struct tacc_cg_state *state,
                       uint32_t reg,
                       struct tacc_type *ty);
void tacc_cg_push_scratch(struct tacc_cg_state *state,
                          int offset,
                          struct tacc_type *ty);
void tacc_cg_push_reg_pair(struct tacc_cg_state *state,
                           uint32_t reg,
                           uint32_t reg_2,
                           struct tacc_type *ty);
void tacc_cg_push_void(struct tacc_cg_state *state);

#ifndef __M2__
__attribute__((format(printf, 2, 3)))
#endif
void tacc_cg_output(struct tacc_cg_state *state, char *fmt, ...);

#ifndef __M2__
__attribute__((format(printf, 2, 3)))
#endif
void tacc_cg_output_prelude(struct tacc_cg_state *state, char *fmt, ...);

struct tacc_slot *tacc_cg_get_top(struct tacc_cg_state *state);
struct tacc_slot *tacc_cg_get_over(struct tacc_cg_state *state);
struct tacc_type *tacc_cg_top_type(struct tacc_cg_state *state);
struct tacc_type *tacc_cg_over_type(struct tacc_cg_state *state);
tacc_bool tacc_cg_stack_is_empty(struct tacc_cg_state *state);
void tacc_cg_dup(struct tacc_cg_state *state);
void tacc_cg_swap(struct tacc_cg_state *state);
void tacc_cg_rot(struct tacc_cg_state *state);
void tacc_cg_pop(struct tacc_cg_state *state);
void tacc_cg_state_free(struct tacc_cg_state *state);
void tacc_slot_free(struct tacc_slot *slot);
void tacc_cg_finalize(struct tacc_cg_state *state);
struct tacc_type *tacc_cg_push_func(struct tacc_cg_state *state,
                                    enum tacc_predef_func_id predef_func_id);
void tacc_cg_convert_top(struct tacc_cg_state *state,
                         struct tacc_type *to_type);

uint32_t tacc_target_cg_alloc_reg(struct tacc_cg_state *state,
                                  uint32_t desired_registers);
uint32_t tacc_target_cg_alloc_freg(struct tacc_cg_state *state,
                                   uint32_t desired_registers);
void tacc_cg_move_pair(struct tacc_cg_state *state,
                       struct tacc_slot *slot,
                       uint32_t permissible_low,
                       uint32_t permissible_high);
void tacc_cg_move(struct tacc_cg_state *state,
                  struct tacc_slot *slot,
                  uint32_t permissible_regs);
void tacc_cg_copy_param(struct tacc_cg_state *state,
                        struct tacc_callitf_part *param,
                        struct tacc_local_var *locvar);
void tacc_cg_int_pair(struct tacc_cg_state *state, struct tacc_val *val);
void tacc_cg_ensure_top_is_pair(struct tacc_cg_state *state,
                                uint32_t *lo_reg,
                                uint32_t *hi_reg);
void tacc_cg_ensure_over_is_pair(struct tacc_cg_state *state,
                                 uint32_t *lo_reg,
                                 uint32_t *hi_reg);
void tacc_cg_deref(struct tacc_cg_state *state);
void tacc_cg_call(struct tacc_cg_state *state,
                  struct tacc_type *fn_type,
                  size_t num_args);
uint32_t tacc_cg_ensure_top_is_single(struct tacc_cg_state *state,
                                      uint32_t acceptable_registers);
uint32_t tacc_cg_ensure_top_is_single_f(struct tacc_cg_state *state,
                                        uint32_t acceptable_registers);
uint32_t tacc_cg_ensure_over_is_single(struct tacc_cg_state *state,
                                       uint32_t acceptable_registers);
uint32_t tacc_cg_ensure_over_is_single_f(struct tacc_cg_state *state,
                                         uint32_t acceptable_registers);
int tacc_cg_ensure_top_is_scratch(struct tacc_cg_state *state);
struct tacc_local_var *tacc_cg_alloc_variable(struct tacc_cg_state *state,
                                              struct tacc_type *ty,
                                              uint32_t name_ref);
int tacc_cg_alloc_scratch(struct tacc_cg_state *state,
                          size_t size,
                          size_t align_p2);

void tacc_cg_flush_stack(struct tacc_cg_state *state);

struct tacc_local_var *tacc_cg_add_variable(struct tacc_cg_state *state,
                                            struct tacc_type *ty,
                                            uint32_t name_ref,
                                            int stack_offset);
void tacc_local_var_free(struct tacc_local_var *var);
void tacc_cg_const_sint(struct tacc_cg_state *state, int32_t val);
int tacc_cg_new_label(struct tacc_cg_state *state);
char *tacc_cg_func_name_as_str(struct tacc_cg_state *state);

#endif
