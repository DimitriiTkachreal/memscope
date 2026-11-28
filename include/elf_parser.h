#ifndef MEMSCOPE_ELF_PARSER_H
#define MEMSCOPE_ELF_PARSER_H

/* A2: ELF32 firmware image parsing. Own definitions, no <elf.h>. */

#include <stddef.h>
#include <stdint.h>

#define EI_NIDENT 16

/* ELF32 file header. */
typedef struct {
    uint8_t  e_ident[EI_NIDENT];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint32_t e_entry;
    uint32_t e_phoff;
    uint32_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} Elf32_Ehdr;

/* ELF32 section header. */
typedef struct {
    uint32_t sh_name;
    uint32_t sh_type;
    uint32_t sh_flags;
    uint32_t sh_addr;
    uint32_t sh_offset;
    uint32_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint32_t sh_addralign;
    uint32_t sh_entsize;
} Elf32_Shdr;

/* ELF32 symbol table entry. */
typedef struct {
    uint32_t st_name;
    uint32_t st_value;
    uint32_t st_size;
    uint8_t  st_info;
    uint8_t  st_other;
    uint16_t st_shndx;
} Elf32_Sym;

typedef enum {
    ELF_OK = 0,
    ELF_ERR_OPEN,   /* file cannot be opened or read */
    ELF_ERR_MAGIC,  /* no 0x7F 'E' 'L' 'F' signature */
    ELF_ERR_CLASS,  /* not ELFCLASS32 */
    ELF_ERR_FORMAT, /* truncated or inconsistent structure */
    ELF_ERR_NOMEM   /* allocation failed */
} elf_status;

typedef enum {
    ELF_SYM_OBJECT,
    ELF_SYM_FUNC
} elf_sym_type;

typedef struct {
    char        *name;
    uint32_t     addr;
    uint32_t     size;
    elf_sym_type type;
} elf_symbol;

/* Summed sizes of output sections, bytes. */
typedef struct {
    uint32_t text;
    uint32_t data;
    uint32_t bss;
    uint32_t rodata;
} elf_section_sizes;

typedef struct elf_image {
    elf_section_sizes sections;
    elf_symbol       *symbols;
    size_t            symbol_count;
} elf_image;

/* Parses file at path into img. On error img is left empty. */
elf_status elf_load(const char *path, elf_image *img);

/* Releases memory owned by img and resets it. */
void elf_free(elf_image *img);

/* Returns a static description of status. */
const char *elf_status_str(elf_status status);

#endif /* MEMSCOPE_ELF_PARSER_H */
