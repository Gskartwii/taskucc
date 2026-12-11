#ifndef TACC_TARGET_ELF_H
#define TACC_TARGET_ELF_H

#include "dynbuf.h"
#include "util.h"

tacc_bool tacc_target_elf_is_32(void);
uint8_t tacc_target_elf_abiversion(void);
uint16_t tacc_target_elf_machine(void);
uint32_t tacc_target_elf_flags(void);
uint16_t tacc_target_elf_ehsize(void);
uint16_t tacc_target_elf_shentsize(void);
void tacc_target_elf_output_addr(struct tacc_buf *buf, uint32_t addr);
void tacc_target_elf_output_xword(struct tacc_buf *buf, uint32_t xword);
void tacc_target_elf_output_off(struct tacc_buf *buf, uint32_t offset);

#endif
