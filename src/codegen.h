#ifndef TACC_CODEGEN_H
#define TACC_CODEGEN_H

#include "call_itf.h"
#include "compile.h"
#include "decl.h"
#include "dynarray.h"
#include "machine.h"
#include "predef_func.h"
#include "type.h"

/* Kind of place where a value can be stored during code generation. */
enum tacc_place_kind {
    /* Nowhere; the value is of type void. */
    PLACE_NONE,
    /* In an integer register. */
    PLACE_REGISTER,
    /* In a pair of integer registers. */
    PLACE_REGISTER_PAIR,
    /* On the stack frame in temporary scratch storage. */
    PLACE_SCRATCH,
    /* In a floating-point register. */
    PLACE_FLOAT_REGISTER,
};

/* An entry on the virtual codegen stack. */
struct tacc_slot {
    /*
     * The place where the value corresponding to this stack entry is
     * materialized in the program.
     */
    enum tacc_place_kind place_kind;
    /* Type of the value. */
    struct tacc_type *ty;
    union {
        /*
         * For PLACE_REGISTER and PLACE_FLOAT_REGISTER, the register where the
         * value is stored.
         */
        uint32_t reg;
        struct {
            /*
             * For PLACE_REGISTER_PAIR, the register where the lower half of the
             * value is stored.
             */
            uint32_t reg;
            /*
             * For PLACE_REGISTER_PAIR, the register where the higher half of
             * the value is stored.
             */
            uint32_t reg_2;
        } pair;
        /*
         * For PLACE_SCRATCH, the offset from the frame pointer where the first
         * byte of the value is stored.
         */
        int offset;
    } place;
};

/* Description of a local variable in the function. */
struct tacc_local_var {
    /* Unique identifier of the local variable in the AST. */
    uint32_t name_ref;
    /* Type of the local variable. */
    struct tacc_type *ty;
    /*
     * The offset from the frame pointer where the first byte of the variable is
     * stored.
     */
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

/* Description of a switch case label in the context of code generation. */
struct tacc_cg_switch_case {
    /* The constant integer that can be matched against. */
    struct tacc_val *discriminator;
    /*
     * Index of a function-local asm label that marks the point following the
     * label.
     */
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

/* Description of a switch statement in the context of code generation. */
struct tacc_cg_switch {
    /*
     * Index of a function-local asm label that marks the point the default
     * label. If no default label has been encountered, 0.
     */
    int default_label;
    /* Case labels that bind to this switch statement. */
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

/* Code generation state corresponding to a single function. */
struct tacc_cg_state {
    /* The type of the function. */
    struct tacc_function_type *func_type;
    /* Target-specific data relating to this function. */
    struct tacc_target_cg_state *target_state;
    /* The overall compiler state. */
    struct tacc_compiler *compiler;
    /* Virtual stack for compiling temporary values. */
    struct tacc_slot_list *stack;
    /* Buffer containing textual asm code for this function. */
    struct tacc_string *code_buffer;
    /*
     * Buffer containing the prologue/prelude as textual asm code. Populated
     * after all of the function has been otherwise compiled, but nevertheless
     * comes first in the final program.
     */
    struct tacc_string *prelude_buffer;
    /* Names of the named function parameters. */
    struct tacc_ident_list *param_names;
    /* Local variables defined within this function. */
    struct tacc_local_var_map *locals;
    /* Description of this function's ABI. */
    struct tacc_callitf *interface;
    /*
     * Indexes of local labels that a `continue` statement can target. Innermost
     * last.
     */
    struct tacc_label_list *continue_stack;
    /*
     * Indexes of local labels that a `break` statement can target. Innermost
     * last.
     */
    struct tacc_label_list *break_stack;
    /* Switch statements that are currently active. Innermost last. */
    struct tacc_cg_switch_list *switch_stack;

    /*
     * Number of bytes on the stack that was occupied for local variables and
     * temporaries, at its highest.
     */
    size_t stack_alloc_high_water_mark;
    /*
     * Number of bytes on the stack occupied persistently (mostly, for local
     * variables).
     */
    size_t persistent_alloc_size;
    /* Number of bytes on the stack occupied for temporaries. */
    size_t scratch_allocation_size;

    /* Unique identifier corresponding to the name of this function. */
    uint32_t func_name;
    /* Running index of local labels. */
    int label_counter;

    /* Whether code should be currently emitted into prelude_buffer. */
    tacc_bool in_prelude;

    /* The context in which to evaluate constant expressions and types. */
    struct tacc_eval_context *eval_ctx;
};

struct tacc_cg_state *tacc_cg_state_new(struct tacc_compiler *compiler);
struct tacc_local_var *tacc_local_var_new(void);

/* Compile a function into prelude_buffer and code_buffer. */
void tacc_cg_compile_function(struct tacc_cg_state *state,
                              struct tacc_funcdef *func_def,
                              struct tacc_function_type *func_type);
/* Emit code to spill a temporary value to memory. */
void tacc_cg_slot_spill(struct tacc_cg_state *state, struct tacc_slot *slot);
/* Create a vstack entry of type PLACE_REGISTER. */
void tacc_cg_push_reg(struct tacc_cg_state *state,
                      uint32_t reg,
                      struct tacc_type *ty);
/* Create a vstack entry of type PLACE_FLOAT_REGISTER. */
void tacc_cg_push_freg(struct tacc_cg_state *state,
                       uint32_t reg,
                       struct tacc_type *ty);
/* Create a vstack entry of type PLACE_SCRATCH. */
void tacc_cg_push_scratch(struct tacc_cg_state *state,
                          int offset,
                          struct tacc_type *ty);
/* Create a vstack entry of type PLACE_REGISTER_PAIR. */
void tacc_cg_push_reg_pair(struct tacc_cg_state *state,
                           uint32_t reg,
                           uint32_t reg_2,
                           struct tacc_type *ty);
/* Create a vstack entry of type PLACE_NONE. */
void tacc_cg_push_void(struct tacc_cg_state *state);

/* Output textual assembly code into the currently active code buffer. */
#ifndef __M2__
__attribute__((format(printf, 2, 3)))
#endif
void tacc_cg_output(struct tacc_cg_state *state, char *fmt, ...);

/* Mark the prelude buffer as active. */
void tacc_cg_enter_prelude(struct tacc_cg_state *state);
/* Mark the ordinary code buffer as active. */
void tacc_cg_leave_prelude(struct tacc_cg_state *state);

/* Top of the vstack. */
struct tacc_slot *tacc_cg_get_top(struct tacc_cg_state *state);
/* Second from top of the vstack. */
struct tacc_slot *tacc_cg_get_over(struct tacc_cg_state *state);
/* Type of top of top of the vstack. */
struct tacc_type *tacc_cg_top_type(struct tacc_cg_state *state);
/* Type of second from top of the vstack. */
struct tacc_type *tacc_cg_over_type(struct tacc_cg_state *state);
/* If the vstack is empty, returns true. */
tacc_bool tacc_cg_stack_is_empty(struct tacc_cg_state *state);
/*
 * Emit code to create a copy of the top of the vstack, pushing the new
 * value.
 */
void tacc_cg_dup(struct tacc_cg_state *state);
/* Swap the top two elements on the vstack, without emitting code. */
void tacc_cg_swap(struct tacc_cg_state *state);
/*
 * Rotate the top three elements on the vstack, without emitting code.
 *
 * If before the call, the stack is, from top to bottom, 1 2 3, then after the
 * call, it will be 3 1 2.
 */
void tacc_cg_rot(struct tacc_cg_state *state);
/* Remove the top from the vstack, without emitting code. */
void tacc_cg_pop(struct tacc_cg_state *state);
void tacc_cg_state_free(struct tacc_cg_state *state);
void tacc_slot_free(struct tacc_slot *slot);
/* Emit the prelude and coda of the function. */
void tacc_cg_finalize(struct tacc_cg_state *state);
/*
 * Emit code to load the address of a predefined function, and place that
 * function on top of the vstack.
 */
struct tacc_type *tacc_cg_push_func(struct tacc_cg_state *state,
                                    enum tacc_predef_func_id predef_func_id);
/* Emit code to convert the top of the vstack to the desired type. */
void tacc_cg_convert_top(struct tacc_cg_state *state,
                         struct tacc_type *to_type);

/*
 * Find one free integer register within the desired bitset. If no such register
 * is free according to the vstack, values may be spilled.
 */
uint32_t tacc_target_cg_alloc_reg(struct tacc_cg_state *state,
                                  uint32_t desired_registers);
/*
 * Find one free floating-point register within the desired bitset. If no such
 * register is free according to the vstack, values may be spilled.
 */
uint32_t tacc_target_cg_alloc_freg(struct tacc_cg_state *state,
                                   uint32_t desired_registers);
/*
 * Emit code to copy (a fragment of) a parameter from its ABI-designated place
 * to within a local variable's bounds.
 */
void tacc_cg_copy_param(struct tacc_cg_state *state,
                        struct tacc_callitf_part *param,
                        struct tacc_local_var *locvar);
/*
 * If vstack top is stored in scratch memory, emit code to load it into a pair
 * of integer registers. Otherwise ensure it is already in a pair of integer
 * registers, and move it if necessary.
 *
 * Before the call, lo_reg and hi_reg give bitsets describing the acceptable
 * registers for each half of the value. After the call, they will contain the
 * specific selected registers.
 *
 * Code may be emitted to move values out of clashing registers, to load the top
 * from memory to registers or to move the value from an unacceptable register
 * pair to an acceptable one.
 */
void tacc_cg_ensure_top_is_pair(struct tacc_cg_state *state,
                                uint32_t *lo_reg,
                                uint32_t *hi_reg);
/*
 * If vstack second from top is stored in scratch memory, emit code to load it
 * into a pair of integer registers. Otherwise ensure it is already in a pair of
 * integer registers, and move it if necessary.
 *
 * Before the call, lo_reg and hi_reg give bitsets describing the acceptable
 * registers for each half of the value. After the call, they will contain the
 * specific selected registers.
 *
 * Code may be emitted to move values out of clashing registers, to load the
 * second from top from memory to registers or to move the value from an
 * unacceptable register pair to an acceptable one.
 */
void tacc_cg_ensure_over_is_pair(struct tacc_cg_state *state,
                                 uint32_t *lo_reg,
                                 uint32_t *hi_reg);
/*
 * Emit code to dereference the pointer stored at top of vstack. This replaces
 * the vstack top with the value stored behind the pointer.
 */
void tacc_cg_deref(struct tacc_cg_state *state);
/*
 * Emit code to call the function at vstack top. This consumes the vstack top
 * and `num_args` further values. A single value is pushed on the vstack,
 * corresponding to the return value of the called function. If the called
 * function returns void, a PLACE_NONE value is pushed to the vstack instead.
 */
void tacc_cg_call(struct tacc_cg_state *state,
                  struct tacc_type *fn_type,
                  size_t num_args);
/*
 * If vstack top is stored in scratch memory, emit code to load it into an
 * integer register. Otherwise ensure it is already in an integer register
 * and move it if necessary. Return the chosen register.
 *
 * Code may be emitted to move values out of clashing registers, to load the
 * top from memory to registers or to move the value from an unacceptable
 * register to an acceptable one.
 */
uint32_t tacc_cg_ensure_top_is_single(struct tacc_cg_state *state,
                                      uint32_t acceptable_registers);
/*
 * If vstack top is stored in scratch memory, emit code to load it into an
 * floating-point register. Otherwise ensure it is already in an floating-point
 * register and move it if necessary. Return the chosen register.
 *
 * Code may be emitted to move values out of clashing registers, to load the
 * top from memory to registers or to move the value from an unacceptable
 * register to an acceptable one.
 */
uint32_t tacc_cg_ensure_top_is_single_f(struct tacc_cg_state *state,
                                        uint32_t acceptable_registers);
/*
 * If vstack second from top is stored in scratch memory, emit code to load it
 * into an integer register. Otherwise ensure it is already in an integer
 * register and move it if necessary. Return the chosen register.
 *
 * Code may be emitted to move values out of clashing registers, to load the
 * second from top from memory to registers or to move the value from an
 * unacceptable register to an acceptable one.
 */
uint32_t tacc_cg_ensure_over_is_single(struct tacc_cg_state *state,
                                       uint32_t acceptable_registers);
/*
 * If vstack second from top is stored in scratch memory, emit code to load it
 * into an floating-point register. Otherwise ensure it is already in an
 * floating-point register and move it if necessary. Return the chosen register.
 *
 * Code may be emitted to move values out of clashing registers, to load the
 * second from top from memory to registers or to move the value from an
 * unacceptable register to an acceptable one.
 */
uint32_t tacc_cg_ensure_over_is_single_f(struct tacc_cg_state *state,
                                         uint32_t acceptable_registers);
/*
 * If vstack top is stored in scratch memory, return its offset from the frame
 * pointer. Otherwise, emit code to spill it and return the offset of the spill
 * region from the frame pointer.
 */
int tacc_cg_ensure_top_is_scratch(struct tacc_cg_state *state);
/*
 * Allocate stack frame memory on the stack frame of this function that persists
 * across statements. Return the offset from the frame pointer to the first byte
 * of the allocation. No code is emitted here.
 */
int tacc_cg_alloc_persistent(struct tacc_cg_state *state, struct tacc_type *ty);
/*
 * Allocate stack frame memory for a local variable. No code is emitted here.
 */
struct tacc_local_var *tacc_cg_alloc_variable(struct tacc_cg_state *state,
                                              struct tacc_type *ty,
                                              uint32_t name_ref);
/*
 * Allocate stack frame memory on the stack frame of this function that may not
 * persist across statements. Return the offset from the frame pointer to the
 * first byte of the allocation. No code is emitted here.
 */
int tacc_cg_alloc_scratch(struct tacc_cg_state *state,
                          size_t size,
                          size_t align_p2);

/* Emit code to spill all values on the vstack to scratch memory. */
void tacc_cg_flush_stack(struct tacc_cg_state *state);

void tacc_local_var_free(struct tacc_local_var *var);

/*
 * Emit code to load a constant TYK_SINT into a register, pushing it onto the
 * vstack.
 */
void tacc_cg_const_sint(struct tacc_cg_state *state, int32_t val);

/* Generate a label index that is unique within this function. */
int tacc_cg_new_label(struct tacc_cg_state *state);

/* Get a borrowed pointer to the name of this function. */
char *tacc_cg_func_name_as_str(struct tacc_cg_state *state);

/* Get a primitive type given its kind, as in tacc_get_basic_type. */
struct tacc_type *tacc_cg_basic_type(struct tacc_cg_state *state,
                                     enum tacc_type_kind kind);
/* Get a borrowed pointer to an interned string. */
struct tacc_string *tacc_cg_get_name(struct tacc_cg_state *state,
                                     uint32_t name_ref);

#endif
