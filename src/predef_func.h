#ifndef TACC_PREDEF_FUNC_H
#define TACC_PREDEF_FUNC_H

/*
 * An identifier of a predefined helper function that is implemented in taccrt.
 */
enum tacc_predef_func_id {
    /* __taccrt_fixtfdi: Convert long double to long long. */
    PREDEF__TACCRT_FIXTFDI,
    /* __taccrt_fixunstfdi: Convert long double to unsigned long long. */
    PREDEF__TACCRT_FIXUNSTFDI,
    /* __taccrt_floatditf: Convert long long to long double. */
    PREDEF__TACCRT_FLOATDITF,
    /* __taccrt_floatunsditf: Convert unsigned long long to long double. */
    PREDEF__TACCRT_FLOATUNSDITF,
    /* __taccrt_fixtfsi: Convert long double to int. */
    PREDEF__TACCRT_FIXTFSI,
    /* __taccrt_trunctfsf2: Convert long double to float. */
    PREDEF__TACCRT_TRUNCTFSF2,
    /* __taccrt_trunctfdf2: Convert long double to double. */
    PREDEF__TACCRT_TRUNCTFDF2,
    /* __taccrt_extendsftf2: Convert float to long double. */
    PREDEF__TACCRT_EXTENDSFTF2,
    /* __taccrt_extenddftf2: Convert double to long double. */
    PREDEF__TACCRT_EXTENDDFTF2,
    /* __taccrt_muldi3: Product of long long int operands. */
    PREDEF__TACCRT_MULDI3,
    /* __taccrt_divdi3: Division of long long int operands. */
    PREDEF__TACCRT_DIVDI3,
    /* __taccrt_udivdi3: Division of unsigned long long int operands. */
    PREDEF__TACCRT_UDIVDI3,
    /* __taccrt_moddi3: Remainder of long long int operands. */
    PREDEF__TACCRT_MODDI3,
    /* __taccrt_umoddi3: Remainder of unsigned long long int operands. */
    PREDEF__TACCRT_UMODDI3,
    /* __taccrt_addtf3: Sum to long double operands. */
    PREDEF__TACCRT_ADDTF3,
    /* __taccrt_subtf3: Subtraction of long double operands. */
    PREDEF__TACCRT_SUBTF3,
    /* __taccrt_multf3: Product of long double operands. */
    PREDEF__TACCRT_MULTF3,
    /* __taccrt_divtf3: Division of long double operands. */
    PREDEF__TACCRT_DIVTF3,
    /* __taccrt_eqtf2: Return true if two long double operands are equal. */
    PREDEF__TACCRT_EQTF2,
    /* __taccrt_netf2: Return true if two long double operands are not equal. */
    PREDEF__TACCRT_NETF2,
    /*
     * __taccrt_letf2: Return true if the first long double operand is less than
     * or equal to the second.
     */
    PREDEF__TACCRT_LETF2,
    /*
     * __taccrt_letf2: Return true if the first long double operand is less than
     * the second.
     */
    PREDEF__TACCRT_LTTF2,
};

/* Name of a builtin type. */
enum tacc_builtin_type_name {
    /* `__builtin_va_list` */
    BUILTINTY_VA_LIST,
};

#endif
