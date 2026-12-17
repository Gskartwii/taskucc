#ifndef TACC_ELF_H
#define TACC_ELF_H

#include "dynarray.h"
#include "dynbuf.h"
#include <stdio.h>

/* Type of an ELF section. */
enum tacc_elf_section_type {
    /* An empty section with no content. */
    SHT_NULL = 0,
    /* A section with arbitrary content. */
    SHT_PROGBITS = 1,
    /* A symbol table. */
    SHT_SYMTAB = 2,
    /* A string table. */
    SHT_STRTAB = 3,
    /* A relocation table with addends. */
    SHT_RELA = 4,
    /* A section containing zero-initialized data. */
    SHT_NOBITS = 8,
    /* A relocation table without addends. */
    SHT_REL = 9,
};

/* Flags applying to an ELF section. */
enum tacc_elf_section_flags {
    /* The data in the section is writable at runtime. */
    SHF_WRITE = 1,
    /* The data in the section should be loaded into memory at runtime. */
    SHF_ALLOC = 2,
    /* The data in the section is executable at runtime. */
    SHF_EXECINSTR = 4,
    /* The section consists of NULL-terminated strings. */
    SHF_STRINGS = 32,
};

/* An ELF section. */
struct tacc_elf_section {
    /* The content of the section. */
    struct tacc_buf *content;
    /*
     * The section holding relocation data for this section, or NULL if this
     * section has nothing relocatable. Borrowed.
     */
    struct tacc_elf_section *relocation_section;
    /* The name of this section. */
    struct tacc_string *name;
    /*
     * The 0-based index of this section. The initial NULL section is not
     * counted in this indexing; this is the index within tacc_elf->sections.
     */
    uint32_t section_index;
    /*
     * The offset from the start of the shstrtab section to the name of this
     * section.
     */
    uint32_t section_name_index;
    /* The ELF type of this section. */
    enum tacc_elf_section_type type;
    /* The ELF flags of this section. */
    uint32_t flags;
    /*
     * The offset from the beginning of the ELF file to the start of this
     * section, in bytes.
     */
    uint32_t file_offset;
    /*
     * The size of one table element stored in this section, or 0 if not
     * applicable.
     */
    uint32_t entity_size;
    /* log2(the required alignment) for this section. */
    uint32_t alignment;
    /* The sh_link field to output for this section. */
    uint32_t link;
    /* The sh_info field to output for this section. */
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

/* An ELF object file. */
struct tacc_elf {
    /* The sections of the ELF object. */
    struct tacc_elf_section_list *sections;

    /* The string table section. Borrowed. */
    struct tacc_elf_section *strtab;
    /* The symbol table section. Borrowed. */
    struct tacc_elf_section *symtab;
    /* The section string table section. Borrowed. */
    struct tacc_elf_section *shstrtab;
    /* The text section. Borrowed. */
    struct tacc_elf_section *text;
    /* The data section. Borrowed. */
    struct tacc_elf_section *data;
};

struct tacc_elf *tacc_elf_new(void);
/*
 * Create a new section with a given name, and insert it into the section list.
 * Return a borrowed reference to the new section.
 */
struct tacc_elf_section *tacc_elf_new_section(struct tacc_elf *elf, char *name);
/* Create default sections: data, text, strtab, symtab. */
void tacc_elf_init_sections(struct tacc_elf *elf);
/*
 * Serialize the ELF object into a stream. The stream should be writable and in
 * binary mode.
 */
void tacc_elf_serialize(struct tacc_elf *elf, FILE *out);
void tacc_elf_section_free(struct tacc_elf_section *section);
void tacc_elf_free(struct tacc_elf *elf);

#endif
