#ifndef TACC_TARGET_CODEGEN
#define TACC_TARGET_CODEGEN

#include "../codegen.h"
#include "call_itf.h"
#include "compile.h"
#include "machine.h"

struct tacc_cg_state;
struct tacc_target_cg_state;

struct tacc_target_cg_state *tacc_target_cg_state_new(void);
/* Emit code to load an integer to vstack. */
void tacc_target_cg_int(struct tacc_cg_state *state, struct tacc_val *val);
/*
 * Emit code to load a floating-point number to vstack, given its index in the
 * data section.
 */
void tacc_target_cg_float(struct tacc_cg_state *state, int index);
/*
 * Emit code to load a pointer to a string to vstack, given its index in the
 * data section.
 */
void tacc_target_cg_string(struct tacc_cg_state *state,
                           int index,
                           struct tacc_type *ty);
/*
 * Emit code to ensure the value at the top of vstack is located where the call
 * interface specifies the return value is stored.
 */
void tacc_target_cg_adjust_top_for_return(struct tacc_cg_state *state,
                                          struct tacc_callitf *itf);
/* Emit code to jump to the function coda. */
void tacc_target_cg_jump_to_return(struct tacc_cg_state *state);
/* Emit target-specific asm for the object file's prelude, if any. */
void tacc_target_cg_prelude(struct tacc_compiler *compiler);
void tacc_target_cg_state_free(struct tacc_target_cg_state *state);
/*
 * If a value of the type, when loaded to registers, takes up a pair of integer
 * registers, returns true.
 */
tacc_bool tacc_type_needs_reg_pair(struct tacc_type *ty);
/*
 * Emit code to sign-extend or zero-extend the top of vstack to the specified
 * type.
 */
void tacc_target_cg_ext_top(struct tacc_cg_state *state,
                            struct tacc_type *to_type,
                            tacc_bool is_sext);
/*
 * Emit code to convert top of vstack, a floating-point value, to another
 * floating-point type.
 */
void tacc_target_cg_convert_float(struct tacc_cg_state *state,
                                  struct tacc_type *to_type);
/*
 * Emit code to narrow the top of vstack to the specified type, specifying
 * whether the result should be sign-extended to native integer register width.
 */
void tacc_target_cg_narrow_top(struct tacc_cg_state *state,
                               struct tacc_type *to_type,
                               tacc_bool is_sext);
/* Emit code to copy from an integer register to another integer register. */
void tacc_target_cg_move_reg_reg(struct tacc_cg_state *state,
                                 uint32_t from_reg,
                                 uint32_t to_reg);
/* Emit code to copy from an swap the contents of two integer registers. */
void tacc_target_cg_xchg_reg_reg(struct tacc_cg_state *state,
                                 uint32_t reg_a,
                                 uint32_t reg_b);
/*
 * Emit code to copy from an floating-point register to another floating-point
 * register.
 */
void tacc_target_cg_move_f_reg_reg(struct tacc_cg_state *state,
                                   uint32_t from_reg,
                                   uint32_t to_reg,
                                   struct tacc_type *as_ty);
/*
 * Emit code to push a copy of top of vstack onto vstack, stored in a separate
 * location (such as a different integer register).
 */
void tacc_target_cg_dup(struct tacc_cg_state *state);
/*
 * Emit code to take the address of a local variable, pushing the resulting
 * pointer to the top of vstack.
 */
void tacc_target_cg_addrof_var(struct tacc_cg_state *state,
                               int offset,
                               struct tacc_type *ty);
/*
 * Emit code to take the dereference a pointer to an integer or to a pointer,
 * replacing the top of vstack with the resulting integer/pointer.
 */
void tacc_target_cg_deref_int(struct tacc_cg_state *state,
                              struct tacc_type *int_type);
/*
 * Emit code to take the dereference a pointer to a floating-point number,
 * replacing the top of vstack with the resulting number.
 */
void tacc_target_cg_deref_float(struct tacc_cg_state *state,
                                struct tacc_type *float_type);

/* Base address used for compiler-internal memcpy. */
enum tacc_cg_membase {
    /* Stack pointer. */
    MEMBASE_SP,
    /* Frame pointer. */
    MEMBASE_FP,

    /* General-purpose integer register. */
    MEMBASE_REG,
};

/*
 * Emit code to copy a specific number of bytes from a source to a
 * non-overlapping destination.
 *
 * If src_base/dst_base is MEMBASE_SP or MEMBASE_FP, then the respective
 * src_descriptor/dst_descriptor is a signed offset from that base register.
 * Otherwise, a descriptor is a register identifier.
 */
void tacc_target_cg_memcpy(struct tacc_cg_state *state,
                           enum tacc_cg_membase src_base,
                           uint32_t src_descriptor,
                           enum tacc_cg_membase dst_base,
                           uint32_t dst_descriptor,
                           size_t size,
                           size_t alignment);

/* Emit code to zero out a region of bytes in the stack frame. */
void tacc_target_cg_clear(struct tacc_cg_state *state,
                          int offset,
                          size_t size,
                          size_t alignment);
/*
 * Emit code to take the dereference a pointer to an object, replacing the top
 * of vstack with the resulting value. This is used for copying structs, for
 * instance.
 */
void tacc_target_cg_deref_into_scratch(struct tacc_cg_state *state,
                                       struct tacc_type *type);
/*
 * Emit code to store the integer at top of vstack to memory behind the aligned
 * pointer in second-from-top of vstack. Both vstack values are consumed.
 */
void tacc_target_cg_store_int(struct tacc_cg_state *state,
                              struct tacc_type *int_type);
/*
 * Emit code to store the floating-point number at top of vstack to memory
 * behind the aligned pointer in second-from-top of vstack. Both vstack values
 * are consumed.
 */
void tacc_target_cg_store_float(struct tacc_cg_state *state,
                                struct tacc_type *float_type);
/*
 * Emit code to store the struct or union at top of vstack to memory behind the
 * aligned pointer in second-from-top of vstack. Both vstack values are
 * consumed.
 */
void tacc_target_cg_store_aggregate(struct tacc_cg_state *state,
                                    struct tacc_type *aggr_type);
/*
 * Emit code for both the prelude and coda of the function. When this function
 * is called, the whole body of the function has been processed.
 */
void tacc_target_cg_finalize(struct tacc_cg_state *state);
/*
 * Emit code to take the address of a global object, pushing the resulting
 * pointer to the top of vstack.
 */
void tacc_target_cg_addrof_obj(struct tacc_cg_state *state,
                               struct tacc_global_object *object);
/* Emit code to allocate stack memory by adjusting the stack pointer. */
void tacc_target_cg_alloc_stack(struct tacc_cg_state *state, size_t space);
/* Emit code to deallocate stack memory by adjusting the stack pointer. */
void tacc_target_cg_dealloc_stack(struct tacc_cg_state *state, size_t space);
/*
 * Emit code to load a spilled integer from scratch memory into an integer
 * register.
 */
void tacc_target_cg_load_scratch_part(struct tacc_cg_state *state,
                                      int offset,
                                      uint32_t to_reg,
                                      struct tacc_type *as_type);
/*
 * Emit code to load a spilled integer pair from scratch memory into a pair of
 * integer registers.
 */
void tacc_target_cg_load_scratch_pair(struct tacc_cg_state *state,
                                      int offset,
                                      uint32_t to_reg,
                                      uint32_t to_reg_2,
                                      struct tacc_type *as_type);
/* Emit code to copy data from scratch memory into a stack-allocated region. */
void tacc_target_cg_move_scratch_to_stack(struct tacc_cg_state *state,
                                          int from_fp_offset,
                                          int to_sp_offset,
                                          size_t size);
/*
 * Emit code to take the address of a scratch region, storing the pointer to an
 * integer register.
 */
void tacc_target_cg_addrof_scratch(struct tacc_cg_state *state,
                                   uint32_t to_reg,
                                   int offset);
/*
 * Emit code to store the content of an integer register into a scratch region.
 */
void tacc_target_cg_store_reg_to_scratch(struct tacc_cg_state *state,
                                         int offset,
                                         uint32_t reg,
                                         struct tacc_type *ty);
/*
 * Emit code to store the content of a floating-point register into a scratch
 * region.
 */
void tacc_target_cg_store_f_reg_to_scratch(struct tacc_cg_state *state,
                                           int offset,
                                           uint32_t reg,
                                           struct tacc_type *ty);
/*
 * Emit code to store the content of a pair of integer registers into a scratch
 * region.
 */
void tacc_target_cg_store_reg_pair_to_scratch(struct tacc_cg_state *state,
                                              int offset,
                                              uint32_t reg,
                                              uint32_t reg_2);
/*
 * Emit code to call a function whose entry point address is stored in a pointer
 * at the top of vstack (likely spilled into scratch).
 *
 * The function arguments are already stored in ABI-compatible locations, and
 * this function must only emit the call.
 */
void tacc_target_cg_call_top(struct tacc_cg_state *state,
                             struct tacc_callitf *itf);
/*
 * Emit code to move the value at the top of vstack into a target-specific
 * return value location.
 */
void tacc_target_cg_normalize_retval(struct tacc_cg_state *state,
                                     struct tacc_callitf *itf,
                                     struct tacc_type *return_ty);
/*
 * Emit code to copy (a fragment of) a parameter to this callee function into a
 * local variable storage area allocated for that parameter, from a
 * target-specific location specified by the ABI.
 */
void tacc_target_cg_copy_param(struct tacc_cg_state *state,
                               struct tacc_callitf_part *param,
                               struct tacc_local_var *locvar);
/*
 * Emit code to copy (a fragment of) an argument to a function into a
 * target-specific location specified by the ABI.
 */
void tacc_target_cg_prepare_arg(struct tacc_cg_state *state,
                                struct tacc_slot *slot,
                                struct tacc_callitf_part *itf_part);
/*
 * Emit code to compute an operation involving two integer operands: the top of
 * vstack (right operand) and the second-from-top of vstack (left operand). Pop
 * both from vstack and push the result onto vstack.
 */
void tacc_target_cg_binop(struct tacc_cg_state *state,
                          enum tacc_expr_kind binop_kind,
                          struct tacc_type *output_type);
/*
 * Emit code to compute a binary operation involving two floating-point
 * operands: the top of vstack (right operand) and the second-from-top of vstack
 * (left operand). Pop both from vstack and push the result onto vstack.
 */
void tacc_target_cg_float_binop(struct tacc_cg_state *state,
                                enum tacc_expr_kind binop_kind,
                                struct tacc_type *output_type);
/*
 * Emit code to branch to a label if the integer at top of vstack equals zero.
 * If to_label_maybe is 0, allocate a new label and return its index.
 */
int tacc_target_cg_branch_if_false(struct tacc_cg_state *state,
                                   int to_label_maybe);
/*
 * Allocate a register in which to keep the integer at top of vstack. Emit code
 * to branch to a label if the integer equals zero.
 */
uint32_t tacc_target_cg_branch_if_false_saving_reg(struct tacc_cg_state *state,
                                                   int to_label);
/*
 * Allocate a register in which to keep the integer at top of vstack. Emit code
 * to branch to a label if the integer does not equal zero.
 */
uint32_t tacc_target_cg_branch_if_true_saving_reg(struct tacc_cg_state *state,
                                                  int to_label);
/*
 * Emit code to branch to a label unconditionally. If to_label_maybe is 0,
 * allocate a new label and return its index.
 */
int tacc_target_cg_branch(struct tacc_cg_state *state, int to_label_maybe);
/* Emit code to define a function-local label with the given index. */
int tacc_target_cg_emit_label(struct tacc_cg_state *state, int label_id_maybe);
/* Emit code to unconditionally branch to a named function-local label. */
void tacc_target_cg_branch_named_label(struct tacc_cg_state *state,
                                       struct tacc_string *name);
/* Emit code to define a named function-local label. */
void tacc_target_cg_emit_named_label(struct tacc_cg_state *state,
                                     struct tacc_string *name);

/* Construct the ABI-specific va_list type. */
struct tacc_type *
tacc_target_new_va_list_type(struct tacc_namespaces *namespaces);
/*
 * Emit code to implement __builtin_va_start(ap). A pointer to ap is stored at
 * the top of vstack, and it is consumed by this function.
 */
void tacc_target_cg_va_start(struct tacc_cg_state *state);
/*
 * Emit code to implement __builtin_va_copy(ap, ap2). The source, ap2, is stored
 * directly at the top of vstack (not through a pointer), and it is consumed by
 * this function. A pointer to the destination, ap, is stored as the
 * second-from-top of vstack, and it is also consumed by this function.
 */
void tacc_target_cg_va_copy(struct tacc_cg_state *state);
/*
 * Emit code to implement __builtin_va_arg(ap, arg_type). A pointer to ap is
 * stored at the top of vstack, and it is consumed by this function. The
 * extracted argument is pushed onto the vstack.
 */
void tacc_target_cg_va_arg(struct tacc_cg_state *state,
                           struct tacc_type *arg_type);

#endif
