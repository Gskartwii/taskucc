#ifndef TACC_ELF_H
#define TACC_ELF_H

#include "dynarray.h"
#include "dynbuf.h"
#include "dynhash.h"
#include "util.h"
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

/* Binding mechanism of an ELF symbol. */
enum tacc_elf_symbol_bind {
    /* Visible within one ELF file. */
    STB_LOCAL = 0,

    /* Visible to all ELF files. */
    STB_GLOBAL = 1,

    /*
     * Visible to all ELF files, but can be overridden by a non-weak global
     * symbol.
     */
    STB_WEAK = 2,
};

/* Type of an ELF symbol. */
enum tacc_elf_symbol_type {
    /* No type defined. */
    STT_NOTYPE = 0,

    /* Object: plain data. */
    STT_OBJECT = 1,

    /* Function. */
    STT_FUNC = 2,
};

/* A symbol defined within an ELF section. */
struct tacc_elf_symbol {
    /* The name of the symbol to be output into the ELF file. */
    struct tacc_string *name;

    /* The index of the section containing this symbol. */
    uint32_t section_index;

    /*
     * The index of this symbol in the symbol table. Only filled in when the
     * symbol table is finalized, as part of symtab serialization.
     */
    uint32_t symbol_index;

    /* The size of the symbol, if known. */
    uint32_t size;

    /*
     * The offset, in bytes, from the start of the section to the symbol
     * definition.
     */
    uint32_t section_offset;

    /* The symbol binding type. */
    enum tacc_elf_symbol_bind binding;

    /* The symbol type. */
    enum tacc_elf_symbol_type ty;

    /* If true, the definition of the symbol has been encountered. */
    tacc_bool def_found;
};

/*
 * A relocation entry modifying, marking that a given symbol's place should be
 * taken into consideration when linking.
 */
struct tacc_elf_relocation {
    /*
     * Offset at which data should be fixed up, as bytes from the beginning of
     * the related section.
     */
    uint32_t modified_offset;

    /* The relocation type identifier. */
    uint32_t reloc_type;

    /* Symbol from whose address the fixup is derived. */
    struct tacc_elf_symbol *symbol;

    /*
     * For RELA relocations, the addend encoded into the relocation entry.
     * For REL relocations, this is NULL; the addend is instead encoded in the
     * bytes of the data that will be fixed up.
     */
    struct tacc_u64 *addend;
};

/* An ELF section. */
struct tacc_elf_section {
    /* The content of the section. */
    struct tacc_buf *content;
    /* List of relocation data for this section. */
    struct tacc_elf_relocation_list *relocations;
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

DECL_DYNHASH_OVER(tacc_elf_symbol_map,
                  tacc_elf_symbol_map_entry,
                  struct tacc_elf_symbol *,
                  tacc_elf_symbol_map_new,
                  tacc_elf_symbol_map_init,
                  tacc_elf_symbol_map_get,
                  tacc_elf_symbol_map_insert,
                  tacc_elf_symbol_map_fill_count,
                  tacc_elf_symbol_map_free)

DECL_DYNARRAY_OVER(tacc_elf_symbol_list,
                   tacc_elf_symbol_list_entry,
                   struct tacc_elf_symbol *,
                   tacc_elf_symbol_list_new,
                   tacc_elf_symbol_list_init,
                   tacc_elf_symbol_list_get,
                   tacc_elf_symbol_list_push,
                   tacc_elf_symbol_list_pop,
                   tacc_elf_symbol_list_len,
                   tacc_elf_symbol_list_free)

DECL_DYNARRAY_OVER(tacc_elf_relocation_list,
                   tacc_elf_relocation_list_entry,
                   struct tacc_elf_relocation *,
                   tacc_elf_relocation_list_new,
                   tacc_elf_relocation_list_init,
                   tacc_elf_relocation_list_get,
                   tacc_elf_relocation_list_push,
                   tacc_elf_relocation_list_pop,
                   tacc_elf_relocation_list_len,
                   tacc_elf_relocation_list_free)

/* An ELF object file. */
struct tacc_elf {
    /* The sections of the ELF object. */
    struct tacc_elf_section_list *sections;

    /* The symbols of the ELF object. */
    struct tacc_elf_symbol_map *symbols;

    /*
     * The STB_LOCAL symbols of the ELF object, as filled in by symtab
     * finalization.
     */
    struct tacc_elf_symbol_list *local_symbols;
    /*
     * The STB_GLOBAL / STB_WEAK symbols of the ELF object, as filled in by
     * symtab finalization.
     */
    struct tacc_elf_symbol_list *global_symbols;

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
struct tacc_elf_relocation *tacc_elf_relocation_new(void);
/*
 * Create a new section with a given name, and insert it into the section list.
 * Return a borrowed reference to the new section.
 */
struct tacc_elf_section *tacc_elf_new_section(struct tacc_elf *elf, char *name);
struct tacc_elf_symbol *tacc_elf_symbol_get(struct tacc_elf *elf,
                                            char *symbol_name);

/* Create default sections: data, text, strtab, symtab. */
void tacc_elf_init_sections(struct tacc_elf *elf);
/*
 * Serialize the ELF object into a stream. The stream should be writable and in
 * binary mode.
 */
void tacc_elf_serialize(struct tacc_elf *elf, FILE *out);
void tacc_elf_section_free(struct tacc_elf_section *section);
void tacc_elf_relocation_free(struct tacc_elf_relocation *relocation);
void tacc_elf_free(struct tacc_elf *elf);

#endif
