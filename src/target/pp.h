#ifndef TACC_TARGET_PP_H
#define TACC_TARGET_PP_H

#include "tasku_pp.h"

/*
 * Generate target-specific definitions for the preprocessor, such as
 * defining __x86_64__ to 1.
 */
void tacc_target_pp_init_defines(struct tacc_pp_state *state);

#endif
