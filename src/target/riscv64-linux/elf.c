#include "target/elf.h"

tacc_bool tacc_target_elf_is_32(void) { return 0; }

uint8_t tacc_target_elf_abiversion(void) { return 0; }

uint16_t tacc_target_elf_machine(void) { return 0xF3; }

uint32_t tacc_target_elf_flags(void) {
    /* C extension + lp64d ABI */
    return 0x5;
}

uint16_t tacc_target_elf_ehsize(void) { return 64; }

uint16_t tacc_target_elf_shentsize(void) { return 64; }

void tacc_target_elf_output_addr(struct tacc_buf *buf, uint32_t addr) {
    tacc_buf_w64(buf, addr, 0);
}

void tacc_target_elf_output_xword(struct tacc_buf *buf, uint32_t xword) {
    tacc_buf_w64(buf, xword, 0);
}

void tacc_target_elf_output_off(struct tacc_buf *buf, uint32_t offset) {
    tacc_buf_w64(buf, offset, 0);
}

tacc_bool tacc_target_elf_is_rela(void) {
    return 1;
}
