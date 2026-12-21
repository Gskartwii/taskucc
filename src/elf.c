#include "elf.h"
#include "dynhash.h"
#include "dynstring.h"
#include "soft_u64.h"
#include "target/elf.h"

static void tacc_elf_symbol_free(struct tacc_elf_symbol *symbol);

MK_DYNARRAY_OVER(tacc_elf_section_list,
                 tacc_elf_section_list_entry,
                 struct tacc_elf_section *,
                 tacc_elf_section_list_new,
                 tacc_elf_section_list_init,
                 tacc_elf_section_list_get,
                 tacc_elf_section_list_push,
                 tacc_elf_section_list_pop,
                 tacc_elf_section_list_len,
                 tacc_elf_section_free,
                 tacc_elf_section_list_free)

MK_DYNARRAY_OVER(tacc_elf_symbol_list,
                 tacc_elf_symbol_list_entry,
                 struct tacc_elf_symbol *,
                 tacc_elf_symbol_list_new,
                 tacc_elf_symbol_list_init,
                 tacc_elf_symbol_list_get,
                 tacc_elf_symbol_list_push,
                 tacc_elf_symbol_list_pop,
                 tacc_elf_symbol_list_len,
                 tacc_elf_symbol_free,
                 tacc_elf_symbol_list_free)

MK_DYNARRAY_OVER(tacc_elf_relocation_list,
                 tacc_elf_relocation_list_entry,
                 struct tacc_elf_relocation *,
                 tacc_elf_relocation_list_new,
                 tacc_elf_relocation_list_init,
                 tacc_elf_relocation_list_get,
                 tacc_elf_relocation_list_push,
                 tacc_elf_relocation_list_pop,
                 tacc_elf_relocation_list_len,
                 tacc_elf_relocation_free,
                 tacc_elf_relocation_list_free)

MK_DYNHASH_OVER(tacc_elf_symbol_map,
                name->string,
                tacc_elf_symbol_map_entry,
                struct tacc_elf_symbol *,
                tacc_elf_symbol_map_new,
                tacc_elf_symbol_map_init,
                tacc_elf_symbol_map_get,
                tacc_elf_symbol_map_insert,
                tacc_elf_symbol_map_fill_count,
                tacc_elf_symbol_free,
                tacc_elf_symbol_map_free)

static void tacc_elf_output_16(struct tacc_buf *buf, uint16_t val) {
    tacc_buf_w16(buf, val);
}

static void tacc_elf_output_32(struct tacc_buf *buf, uint32_t val) {
    tacc_buf_w32(buf, val);
}

static void tacc_elf_output_64(struct tacc_buf *buf,
                               uint32_t val_low,
                               uint32_t val_high) {
    tacc_buf_w64(buf, val_low, val_high);
}

static struct tacc_elf_section *tacc_elf_section_new(void) {
    struct tacc_elf_section *section;

    section = tacc_malloc(sizeof(struct tacc_elf_section));
    section->section_index = 0;
    section->section_name_index = 0;
    section->file_offset = 0;
    section->name = NULL;
    section->alignment = 0;
    section->content = tacc_buf_new();
    section->relocations = NULL;
    section->type = SHT_NULL;
    section->flags = 0;
    section->entity_size = 0;
    section->link = 0;
    section->info = 0;

    return section;
}

struct tacc_elf_relocation *tacc_elf_relocation_new(void) {
    struct tacc_elf_relocation *relocation;

    relocation = tacc_malloc(sizeof(struct tacc_elf_relocation));
    relocation->addend = NULL;
    relocation->modified_offset = 0;
    relocation->reloc_type = 0;
    relocation->symbol = NULL;

    return relocation;
}

struct tacc_elf_section *tacc_elf_new_section(struct tacc_elf *elf,
                                              char *name) {
    struct tacc_elf_section *section;

    section = tacc_elf_section_new();
    section->name = tacc_dynstring_new();
    tacc_dynstring_concat(section->name, name);
    section->section_index =
        1 + (uint32_t) (tacc_elf_section_list_len(elf->sections));
    tacc_elf_section_list_push(elf->sections, section);

    return section;
}

struct tacc_elf *tacc_elf_new(void) {
    struct tacc_elf *elf;

    elf = tacc_malloc(sizeof(struct tacc_elf));
    elf->data = NULL;
    elf->shstrtab = NULL;
    elf->text = NULL;
    elf->strtab = NULL;
    elf->symtab = NULL;
    elf->sections = tacc_elf_section_list_new();
    elf->symbols = tacc_elf_symbol_map_new(4096);
    elf->local_symbols = tacc_elf_symbol_list_new();
    elf->global_symbols = tacc_elf_symbol_list_new();

    return elf;
}

void tacc_elf_init_sections(struct tacc_elf *elf) {
    elf->data = tacc_elf_new_section(elf, ".data");
    elf->data->type = SHT_PROGBITS;
    elf->data->flags = SHF_WRITE | SHF_ALLOC;

    elf->text = tacc_elf_new_section(elf, ".text");
    elf->text->type = SHT_PROGBITS;
    elf->data->flags = SHF_EXECINSTR | SHF_ALLOC;

    elf->strtab = tacc_elf_new_section(elf, ".strtab");
    elf->strtab->type = SHT_STRTAB;
    elf->strtab->flags = SHF_STRINGS;
    tacc_buf_w8(elf->strtab->content, 0);

    elf->symtab = tacc_elf_new_section(elf, ".symtab");
    elf->symtab->type = SHT_SYMTAB;

    if (tacc_target_elf_is_32()) {
        tacc_elf_output_32(elf->symtab->content, 0); /* st_name */
        tacc_elf_output_32(elf->symtab->content, 0); /* st_value */
        tacc_elf_output_32(elf->symtab->content, 0); /* st_size */
        tacc_buf_w8(elf->symtab->content, 0);        /* st_info */
        tacc_buf_w8(elf->symtab->content, 0);        /* st_other */
        tacc_elf_output_16(elf->symtab->content, 0); /* st_shndx */
    } else {
        tacc_elf_output_32(elf->symtab->content, 0);          /* st_name */
        tacc_buf_w8(elf->symtab->content, 0);                 /* st_info */
        tacc_buf_w8(elf->symtab->content, 0);                 /* st_other */
        tacc_elf_output_16(elf->symtab->content, 0);          /* st_shndx */
        tacc_target_elf_output_addr(elf->symtab->content, 0); /* st_value */
        tacc_elf_output_64(elf->symtab->content, 0, 0);       /* st_size */
    }
    elf->symtab->entity_size = (uint32_t) (tacc_buf_len(elf->symtab->content));
    elf->symtab->link = elf->strtab->section_index;
    elf->symtab->info = 1;
}

static struct tacc_elf_symbol *tacc_elf_symbol_new(void) {
    struct tacc_elf_symbol *symbol;

    symbol = tacc_malloc(sizeof(struct tacc_elf_symbol));
    symbol->binding = STB_LOCAL;
    symbol->ty = STT_NOTYPE;
    symbol->def_found = 0;
    symbol->name = NULL;
    symbol->section_index = 0;
    symbol->section_offset = 0;
    symbol->symbol_index = 0;
    symbol->size = 0;

    return symbol;
}

static void tacc_elf_symbol_free(struct tacc_elf_symbol *symbol) {
    tacc_dynstring_free(symbol->name);
    tacc_free(symbol);
}

struct tacc_elf_symbol *tacc_elf_symbol_get(struct tacc_elf *elf,
                                            char *symbol_name) {
    struct tacc_elf_symbol_map_entry *existing_entry;
    struct tacc_elf_symbol *new_entry;

    existing_entry = tacc_elf_symbol_map_get(elf->symbols, symbol_name);
    if (existing_entry != NULL) {
        return existing_entry->content;
    }

    new_entry = tacc_elf_symbol_new();
    new_entry->name = tacc_dynstring_new();
    tacc_dynstring_concat(new_entry->name, symbol_name);
    tacc_elf_symbol_map_insert(elf->symbols, new_entry);

    return new_entry;
}

static struct tacc_buf *tacc_elf_output_hdr(struct tacc_elf *elf,
                                            uint32_t shoff) {
    size_t i;
    uint32_t num_sections;
    struct tacc_buf *buf;

    buf = tacc_buf_new();

    tacc_buf_w8(buf, 0x7f);
    tacc_buf_w8(buf, 'E');
    tacc_buf_w8(buf, 'L');
    tacc_buf_w8(buf, 'F');

    /* ELFCLASS */
    if (tacc_target_elf_is_32()) {
        tacc_buf_w8(buf, 1);
    } else {
        tacc_buf_w8(buf, 2);
    }

    tacc_buf_w8(buf, 1 /* ELFDATA2LSB */);
    tacc_buf_w8(buf, 1 /* EV_CURRENT */);
    tacc_buf_w8(buf, 3 /* ELFOSABI_GNU */);
    tacc_buf_w8(buf, tacc_target_elf_abiversion());

    /* padding */
    for (i = 9; i < 16; i = i + 1) {
        tacc_buf_w8(buf, 0);
    }

    tacc_elf_output_16(buf, 1 /* ET_REL */);              /* e_type */
    tacc_elf_output_16(buf, tacc_target_elf_machine());   /* e_machine */
    tacc_elf_output_32(buf, 1 /* EV_CURRENT */);          /* e_version */
    tacc_target_elf_output_addr(buf, 0);                  /* e_entry */
    tacc_target_elf_output_off(buf, 0);                   /* e_phoff */
    tacc_target_elf_output_off(buf, shoff);               /* e_shoff */
    tacc_elf_output_32(buf, tacc_target_elf_flags());     /* e_flags */
    tacc_elf_output_16(buf, tacc_target_elf_ehsize());    /* e_ehsize */
    tacc_elf_output_16(buf, 0);                           /* e_phentsize */
    tacc_elf_output_16(buf, 0);                           /* e_phnum */
    tacc_elf_output_16(buf, tacc_target_elf_shentsize()); /* e_shentsize */

    /* +1 for NULL section */
    num_sections = (uint32_t) (tacc_elf_section_list_len(elf->sections)) + 1;
    if (num_sections >= 0xFF00) {
        tacc_elf_output_16(buf, 0); /* e_shnum */
    } else {
        tacc_elf_output_16(buf, (uint16_t) num_sections); /* e_shnum */
    }
    if (elf->shstrtab->section_index >= 0xFF00) {
        tacc_elf_output_16(buf, 0xFFFF);
    } else {
        tacc_elf_output_16(
            buf, (uint16_t) (elf->shstrtab->section_index)); /* e_shstrndx */
    }

    return buf;
}

static void tacc_elf_symtab_finalize(struct tacc_elf *elf) {
    struct tacc_elf_symbol_map_entry *entry;
    struct tacc_elf_symbol_list_entry *global_entry;
    size_t i;
    size_t count_locals;

    for (i = 0; i < 4096; i = i + 1) {
        /* TODO: better iterator? */
        entry = tacc_dynhash_probe(elf->symbols->map, i);
        if (entry->content == NULL) {
            continue;
        }
        if (!entry->content->def_found &&
            entry->content->binding == STB_LOCAL) {
            entry->content->binding = STB_GLOBAL;
        }
        if (entry->content->binding == STB_LOCAL) {
            entry->content->symbol_index =
                (uint32_t) (tacc_elf_symbol_list_len(elf->local_symbols)) + 1;
            tacc_elf_symbol_list_push(elf->local_symbols, entry->content);
        } else {
            tacc_elf_symbol_list_push(elf->global_symbols, entry->content);
        }
    }
    count_locals = tacc_elf_symbol_list_len(elf->local_symbols);
    for (i = 0; i < tacc_elf_symbol_list_len(elf->global_symbols); i = i + 1) {
        global_entry = tacc_elf_symbol_list_get(elf->global_symbols, i);
        global_entry->content->symbol_index = (uint32_t) (count_locals + i) + 1;
    }
}

static void tacc_elf_symtab_serialize(struct tacc_elf *elf) {
    struct tacc_elf_section *symtab;
    struct tacc_elf_section *strtab;
    struct tacc_elf_symbol_list_entry *entry;
    size_t i;
    size_t count_locals;
    uint32_t name_offset;
    uint8_t st_info;

    symtab = elf->symtab;
    strtab = elf->strtab;
    count_locals = tacc_elf_symbol_list_len(elf->local_symbols);
    /* index of first non-local symbol */
    symtab->info = (uint32_t) (count_locals + 1);

    for (i = 0; i < tacc_elf_symbol_map_fill_count(elf->symbols); i = i + 1) {
        if (i < count_locals) {
            entry = tacc_elf_symbol_list_get(elf->local_symbols, i);
        } else {
            entry =
                tacc_elf_symbol_list_get(elf->global_symbols, i - count_locals);
        }

        name_offset = (uint32_t) (tacc_buf_len(strtab->content));
        tacc_buf_push_str(strtab->content,
                          tacc_dynstring_as_str(entry->content->name));
        tacc_buf_w32(symtab->content, name_offset);

        st_info =
            (uint8_t) ((entry->content->binding << 4) | (entry->content->ty));

        if (tacc_target_elf_is_32()) {
            tacc_target_elf_output_addr(elf->symtab->content,
                                        entry->content->section_offset);
            tacc_elf_output_32(elf->symtab->content, entry->content->size);
            tacc_buf_w8(elf->symtab->content, st_info);
            tacc_buf_w8(elf->symtab->content, 0); /* st_other */
            tacc_elf_output_16(elf->symtab->content,
                               (uint16_t) (entry->content->section_index));
        } else {
            tacc_buf_w8(elf->symtab->content, st_info);
            tacc_buf_w8(elf->symtab->content, 0); /* st_other */
            tacc_elf_output_16(elf->symtab->content,
                               (uint16_t) (entry->content->section_index));
            tacc_target_elf_output_addr(elf->symtab->content,
                                        entry->content->section_offset);
            tacc_target_elf_output_xword(elf->symtab->content,
                                         entry->content->size);
        }
    }
}

static void tacc_elf_relocs_serialize(struct tacc_elf *elf) {
    struct tacc_elf_section_list_entry *section_entry;
    struct tacc_elf_section *section;
    struct tacc_elf_relocation_list_entry *reloc_entry;
    struct tacc_elf_section *reloc_section;
    struct tacc_elf_relocation_list *relocs;
    struct tacc_string *reloc_section_name;
    tacc_bool is_rela;
    tacc_bool is_32;
    size_t i;
    size_t j;

    is_rela = tacc_target_elf_is_rela();
    is_32 = tacc_target_elf_is_32();

    for (i = 0; i < tacc_elf_section_list_len(elf->sections); i = i + 1) {
        section_entry = tacc_elf_section_list_get(elf->sections, i);
        section = section_entry->content;
        /* we will be mutating elf->sections, which invalidates section_entry */
        section_entry = NULL;

        relocs = section->relocations;
        if (relocs == NULL) {
            continue;
        }
        reloc_section_name = tacc_dynstring_new();
        if (is_rela) {
            tacc_dynstring_concat(reloc_section_name, ".rela");
        } else {
            tacc_dynstring_concat(reloc_section_name, ".rel");
        }
        tacc_dynstring_join(reloc_section_name, section->name);
        /* mutates elf->sections, but that's okay */
        reloc_section = tacc_elf_new_section(
            elf, tacc_dynstring_as_str(reloc_section_name));
        reloc_section->info = section->section_index;
        reloc_section->link = elf->symtab->section_index;
        if (is_rela) {
            reloc_section->type = SHT_RELA;
            if (is_32) {
                reloc_section->entity_size = 12;
            } else {
                reloc_section->entity_size = 24;
            }
        } else {
            reloc_section->type = SHT_REL;
            if (is_32) {
                reloc_section->entity_size = 8;
            } else {
                reloc_section->entity_size = 16;
            }
        }
        tacc_dynstring_free(reloc_section_name);
        reloc_section_name = NULL;

        for (j = 0; j < tacc_elf_relocation_list_len(relocs); j = j + 1) {
            reloc_entry = tacc_elf_relocation_list_get(relocs, j);
            tacc_target_elf_output_addr(reloc_section->content,
                                        reloc_entry->content->modified_offset);
            if (is_32) {
                tacc_buf_w32(
                    reloc_section->content,
                    reloc_entry->content->reloc_type |
                        (reloc_entry->content->symbol->symbol_index << 8));
            } else {
                tacc_buf_w32(reloc_section->content,
                             reloc_entry->content->reloc_type);
                tacc_buf_w32(reloc_section->content,
                             reloc_entry->content->symbol->symbol_index);
            }
            if (is_rela) {
                tacc_assert(ASSERT_ICE,
                            reloc_entry->content->addend != NULL,
                            "need addend for RELA relocation output");
                if (is_32) {
                    tacc_buf_w32(reloc_section->content,
                                 reloc_entry->content->addend->low);
                } else {
                    tacc_buf_w32(reloc_section->content,
                                 reloc_entry->content->addend->low);
                    tacc_buf_w32(reloc_section->content,
                                 reloc_entry->content->addend->high);
                }
            }
        }
    }
}

void tacc_elf_serialize(struct tacc_elf *elf, FILE *out) {
    struct tacc_buf *buf;
    struct tacc_buf *header;
    struct tacc_elf_section_list_entry *section_entry;
    size_t i;
    uint32_t header_len;

    header_len = tacc_target_elf_ehsize();
    buf = tacc_buf_new();

    tacc_elf_symtab_finalize(elf);
    tacc_elf_symtab_serialize(elf);
    tacc_elf_relocs_serialize(elf);

    elf->shstrtab = tacc_elf_new_section(elf, ".shstrtab");
    elf->shstrtab->type = SHT_STRTAB;
    elf->shstrtab->flags = SHF_STRINGS;
    tacc_buf_w8(elf->shstrtab->content, 0);
    for (i = 0; i < tacc_elf_section_list_len(elf->sections); i = i + 1) {
        section_entry = tacc_elf_section_list_get(elf->sections, i);
        section_entry->content->file_offset =
            header_len + (uint32_t) (tacc_buf_len(buf));

        /*
         * Append to shstrtab first. This section might be shstrtab itself, so
         * do this before appending the content to the output buf.
         */
        section_entry->content->section_name_index =
            (uint32_t) (tacc_buf_len(elf->shstrtab->content));
        tacc_buf_push_str(elf->shstrtab->content,
                          tacc_dynstring_as_str(section_entry->content->name));

        if (section_entry->content->type != SHT_NOBITS) {
            tacc_buf_append(buf, section_entry->content->content);
        }
    }

    header =
        tacc_elf_output_hdr(elf, header_len + (uint32_t) (tacc_buf_len(buf)));
    fwrite(header->buf, sizeof(char), header->len, out);
    fwrite(buf->buf, sizeof(char), buf->len, out);
    tacc_buf_free(header);
    header = NULL;
    tacc_buf_free(buf);
    buf = NULL;

    /* write NULL section entity first... */
    buf = tacc_buf_new();
    tacc_elf_output_32(buf, 0 /* sh_name */);
    tacc_elf_output_32(buf, 0 /* sh_type */);
    tacc_elf_output_32(buf, 0 /* sh_flags */);
    if (!tacc_target_elf_is_32()) {
        tacc_elf_output_32(buf, 0 /* sh_flags continued */);
    }
    tacc_target_elf_output_addr(buf, 0 /* sh_addr */);
    tacc_target_elf_output_off(buf, 0 /* sh_offset */);
    if (tacc_elf_section_list_len(elf->sections) >= 0xFF00) {
        tacc_elf_output_32(buf,
                           (uint32_t) (tacc_elf_section_list_len(
                               elf->sections)) /* sh_size */);
    } else {
        tacc_elf_output_32(buf, 0 /* sh_size */);
    }
    if (!tacc_target_elf_is_32()) {
        tacc_elf_output_32(buf, 0 /* sh_size continued */);
    }
    if (elf->shstrtab->section_index >= 0xFF00) {
        tacc_elf_output_32(buf, elf->shstrtab->section_index /* sh_link */);
    } else {
        tacc_elf_output_32(buf, 0 /* sh_link */);
    }
    tacc_elf_output_32(buf, 0 /* sh_info */);
    tacc_elf_output_32(buf, 0 /* sh_addralign */);
    if (!tacc_target_elf_is_32()) {
        tacc_elf_output_32(buf, 0 /* sh_addralign continued */);
    }
    tacc_elf_output_32(buf, 0 /* sh_entsize */);
    if (!tacc_target_elf_is_32()) {
        tacc_elf_output_32(buf, 0 /* sh_entsize continued */);
    }

    /* then write the rest of the shents */
    for (i = 0; i < tacc_elf_section_list_len(elf->sections); i = i + 1) {
        section_entry = tacc_elf_section_list_get(elf->sections, i);
        tacc_elf_output_32(buf, section_entry->content->section_name_index);
        tacc_elf_output_32(buf, section_entry->content->type);
        tacc_elf_output_32(buf, section_entry->content->flags);
        if (!tacc_target_elf_is_32()) {
            tacc_elf_output_32(buf, 0 /* sh_flags continued */);
        }
        /* output addr 0 for now */
        tacc_target_elf_output_addr(buf, 0 /* sh_addr */);
        tacc_target_elf_output_off(buf, section_entry->content->file_offset);
        tacc_elf_output_32(
            buf, (uint32_t) (tacc_buf_len(section_entry->content->content)));
        if (!tacc_target_elf_is_32()) {
            tacc_elf_output_32(buf, 0 /* sh_size continued */);
        }
        tacc_elf_output_32(buf, section_entry->content->link);
        tacc_elf_output_32(buf, section_entry->content->info);
        tacc_elf_output_32(buf, section_entry->content->alignment);
        if (!tacc_target_elf_is_32()) {
            tacc_elf_output_32(buf, 0 /* sh_addralign continued */);
        }
        tacc_elf_output_32(buf, section_entry->content->entity_size);
        if (!tacc_target_elf_is_32()) {
            tacc_elf_output_32(buf, 0 /* sh_entsize continued */);
        }
    }
    fwrite(buf->buf, sizeof(char), buf->len, out);
    tacc_buf_free(buf);
}

void tacc_elf_free(struct tacc_elf *elf) {
    tacc_elf_section_list_free(elf->sections);
    tacc_elf_symbol_map_free(elf->symbols);
    tacc_free(elf->symbols);
    tacc_free(elf->local_symbols->list->buffer);
    tacc_free(elf->local_symbols->list);
    tacc_free(elf->local_symbols);
    tacc_free(elf->global_symbols->list->buffer);
    tacc_free(elf->global_symbols->list);
    tacc_free(elf->global_symbols);
    tacc_free(elf->sections);
    tacc_free(elf);
}

void tacc_elf_section_free(struct tacc_elf_section *section) {
    if (section->relocations != NULL) {
        tacc_elf_relocation_list_free(section->relocations);
        tacc_free(section->relocations);
    }
    tacc_buf_free(section->content);
    tacc_dynstring_free(section->name);
    tacc_free(section);
}

void tacc_elf_relocation_free(struct tacc_elf_relocation *relocation) {
    if (relocation->addend != NULL) {
        tacc_free(relocation->addend);
    }
    tacc_free(relocation);
}
