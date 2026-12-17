#ifndef TACC_CALL_ITF_H
#define TACC_CALL_ITF_H

#include "dynarray.h"
#include "util.h"
#include <stddef.h>
#include <stdint.h>

/*
 * Kind of place where a fragment of a function parameter might be transmitted
 * per the ABI.
 *
 * Targets may define their own places outside of these.
 */
enum tacc_callitf_place_kind {
    /* In an integer register. */
    CALLITF_PLACE_REGISTER,
    /* In a floating-point register. */
    CALLITF_PLACE_FLOAT_REGISTER,
    /* On the stack. */
    CALLITF_PLACE_STACK,
    /*
     * By reference, where a pointer to the fragment is located in an integer
     * register.
     */
    CALLITF_PLACE_BYREF_REGISTER,
    /* First target-specific location. */
    CALLITF_PLACE_FIRST_TARGET_SPECIAL,
};

/*
 * Method of transmitting the return value of the function per the ABI.
 */
enum tacc_callitf_retval_kind {
    /* No return value; the function returns void. */
    CALLITF_RETVAL_NONE,
    /* In an integer register. */
    CALLITF_RETVAL_REGISTER,
    /* In a floating-point register. */
    CALLITF_RETVAL_FLOAT_REGISTER,
    /* In a pair of integer registers. */
    CALLITF_RETVAL_REGISTER_PAIR,
    /*
     * Stored via an out-parameter, which is passed in an integer register by
     * the caller.
     */
    CALLITF_RETVAL_OUTPARAM,
    /* First target-specific means. */
    CALLITF_RETVAL_FIRST_TARGET_SPECIAL,
};

/*
 * Description of where (a fragment of) a function parameter is
 * transmitted per the ABI.
 */
struct tacc_callitf_place {
    /* The kind of place where the fragment is transmitted. */
    enum tacc_callitf_place_kind kind;
    union {
        /*
         * For CALLITF_PLACE_REGISTER, CALLITF_PLACE_FLOAT_REGISTER,
         * CALLITF_PLACE_BYREF_REGISTER; the register.
         */
        struct {
            uint32_t reg;
        } reg;
        /* For CALLITF_PLACE_STACK, the stack location. */
        struct {
            /*
             * Offset in bytes from frame pointer to the stack location, at
             * entry to callee.
             */
            int offset;
            /* Size of stack region allocated for this fragment. */
            size_t size;
            /* log2(alignment) of stack region allocated for this fragment. */
            size_t align_p2;
        } stack;
    } extra;
};

/*
 * Complete description of (a fragment of) a function parameter per the ABI.
 */
struct tacc_callitf_part {
    /* Index of the parameter in the parameter list. */
    size_t param_idx;
    /*
     * Offset in bytes from the start of the parameter to the start of this
     * fragment, as given by the ABI layout of the parameter's type.
     *
     * Note this does not necessarily correspond to how the parameter would be
     * laid out if it were stored in e.g. an .rdata object.
     */
    size_t offset_from_param_start;
    /* How the fragment is transmitted. */
    struct tacc_callitf_place place;
    /*
     * A type that most closely approximates the layout of this parameter
     * fragment.
     */
    struct tacc_type *access_as_type;
};

DECL_DYNARRAY_OVER(tacc_callitf_part_list,
                   tacc_callitf_part_list_entry,
                   struct tacc_callitf_part *,
                   tacc_callitf_part_list_new,
                   tacc_callitf_part_list_init,
                   tacc_callitf_part_list_get,
                   tacc_callitf_part_list_push,
                   tacc_callitf_part_list_pop,
                   tacc_callitf_part_list_len,
                   tacc_callitf_part_list_free)

/*
 * Description of how to pass and receive arguments for a given function call,
 * or based on a function's prototype, per the ABI.
 */
struct tacc_callitf {
    /*
     * Fragments that describe the ABI conventions for this function's
     * parameters.
     *
     * When derived from a function's type, they describe the named arguments
     * only. When derived from a function call, they describe both the named
     * arguments and anonymous arguments. For functions that take (void) or
     * solely named arguments, these are the same. They may differ for functions
     * taking a variadic argument list or for functions with no definite
     * parameter list.
     */
    struct tacc_callitf_part_list *param_parts;
    enum tacc_callitf_retval_kind retval_kind;

    /*
     * For CALLITF_RETVAL_REGISTER, CALLITF_RETVAL_FLOAT_REGISTER, the register
     * containing the entirety of the return value. For
     * CALLITF_RETVAL_REGISTER_PAIR, the register containing the lower half of
     * the return value.
     */
    uint32_t retval_reg;
    /*
     * For CALLITF_RETVAL_REGISTER_PAIR, the register containing the higher half
     * of the return value.
     */
    uint32_t retval_reg_2;

    /*
     * The difference S - F in bytes, where S is the stack pointer before the
     * function is called, and F is the frame pointer when registers have been
     * saved by the callee.
     *
     * The registers saved by the callee can include the callee-saved registers
     * and those saved for the purposes of va_list. In addition, the region
     * between S and F could also contain a return address and an old frame
     * pointer.
     */
    size_t implicit_stack_use;

    /*
     * If true, local variables and scratch values are located above the frame
     * pointer in the address space (as on AArch64). If false, they are located
     * below it (as on RISC-V and x86).
     */
    tacc_bool frame_grows_upward;

    /*
     * Number of bytes that should be initially reserved as persistent storage
     * on the stack frame.
     */
    int frame_offset;

    /* Target-specific additional information. */
    struct tacc_target_callitf *target_extra;
};

struct tacc_callitf *tacc_callitf_new(void);
struct tacc_callitf_part *tacc_callitf_part_new(void);
void tacc_callitf_free(struct tacc_callitf *itf);

#endif
