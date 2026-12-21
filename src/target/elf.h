#ifndef TACC_TARGET_ELF_H
#define TACC_TARGET_ELF_H

#include "dynbuf.h"
#include "util.h"

/* If the target uses ELFCLASS32, return 1. */
tacc_bool tacc_target_elf_is_32(void);
/* Return the value of the ELF header at EI_ABIVERSION. */
uint8_t tacc_target_elf_abiversion(void);
/* Return the value of e_machine. */
uint16_t tacc_target_elf_machine(void);
/* Return the value of e_flags. */
uint32_t tacc_target_elf_flags(void);
/* Return the value of e_ehsize. */
uint16_t tacc_target_elf_ehsize(void);
/* Return the value of e_shehsize. */
uint16_t tacc_target_elf_shentsize(void);
/* Emit an ElfN_Addr value into the buffer, possibly zero-extended from addr. */
void tacc_target_elf_output_addr(struct tacc_buf *buf, uint32_t addr);
/*
 * Emit an ElfN_Xword value into the buffer, possibly zero-extended from xword.
 */
void tacc_target_elf_output_xword(struct tacc_buf *buf, uint32_t xword);
/*
 * Emit an ElfN_Off value into the buffer, possibly zero-extended from offset.
 */
void tacc_target_elf_output_off(struct tacc_buf *buf, uint32_t offset);
/* If the target machine uses RELA relocations, returns true. */
tacc_bool tacc_target_elf_is_rela(void);

#endif
