#ifndef TACC_ELF_H
#define TACC_ELF_H

#include "dynarray.h"
#include "dynbuf.h"
#include <stdio.h>

enum tacc_elf_section_type {
    SHT_NULL = 0,
    SHT_PROGBITS = 1,
    SHT_SYMTAB = 2,
    SHT_STRTAB = 3,
    SHT_RELA = 4,
    SHT_NOBITS = 8,
    SHT_REL = 9,
};

enum tacc_elf_section_flags {
    SHF_WRITE = 1,
    SHF_ALLOC = 2,
    SHF_EXECINSTR = 4,
    SHF_STRINGS = 32,
};

struct tacc_elf_section {
    struct tacc_buf *content;
    struct tacc_elf_section *relocation_section;
    struct tacc_string *name;
    uint32_t section_index;
    uint32_t section_name_index;
    enum tacc_elf_section_type type;
    uint32_t flags;
    uint32_t file_offset;
    uint32_t entity_size;
    uint32_t alignment;
    uint32_t link;
    uint32_t info;
};

DECL_DYNARRAY_OVER(tacc_elf_section_list,
                   tacc_elf_section_list_entry,
                   struct tacc_elf_section *,
                   tacc_elf_section_list_new,
                   tacc_elf_section_list_init,
                   tacc_elf_section_list_get,
                   tacc_elf_section_list_push,
                   tacc_elf_section_list_pop,
                   tacc_elf_section_list_len,
                   tacc_elf_section_list_free)

struct tacc_elf {
    struct tacc_elf_section_list *sections;

    struct tacc_elf_section *strtab;
    struct tacc_elf_section *symtab;
    struct tacc_elf_section *shstrtab;
    struct tacc_elf_section *text;
    struct tacc_elf_section *data;
};

struct tacc_elf *tacc_elf_new(void);
struct tacc_elf_section *tacc_elf_new_section(struct tacc_elf *elf, char *name);
void tacc_elf_init_sections(struct tacc_elf *elf);
void tacc_elf_serialize(struct tacc_elf *elf, FILE *out);
void tacc_elf_section_free(struct tacc_elf_section *section);
void tacc_elf_free(struct tacc_elf *elf);

#endif
