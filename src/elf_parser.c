#include "elf_parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ELFCLASS32  1
#define ELFDATA2LSB 1
#define EI_CLASS    4
#define EI_DATA     5

#define EHDR_SIZE 52u
#define SHDR_SIZE 40u
#define SYM_SIZE  16u

#define SHT_SYMTAB 2u
#define STT_OBJECT 1u
#define STT_FUNC   2u
#define ELF32_ST_TYPE(info) ((info) & 0x0Fu)

/* Whole file loaded into memory. */
typedef struct {
    const uint8_t *data;
    size_t         size;
} elf_buffer;

static uint16_t read_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t read_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* True if [offset, offset + len) lies inside the buffer. */
static int in_bounds(const elf_buffer *buf, uint32_t offset, uint32_t len)
{
    return (size_t)offset <= buf->size && (size_t)len <= buf->size - offset;
}

static elf_status read_file(const char *path, uint8_t **out, size_t *out_size)
{
    FILE   *fp;
    long    len;
    uint8_t *data;

    fp = fopen(path, "rb");
    if (fp == NULL) {
        return ELF_ERR_OPEN;
    }
    if (fseek(fp, 0, SEEK_END) != 0 || (len = ftell(fp)) < 0 ||
        fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return ELF_ERR_OPEN;
    }
    data = malloc(len > 0 ? (size_t)len : 1u);
    if (data == NULL) {
        fclose(fp);
        return ELF_ERR_NOMEM;
    }
    if (fread(data, 1, (size_t)len, fp) != (size_t)len) {
        free(data);
        fclose(fp);
        return ELF_ERR_OPEN;
    }
    fclose(fp);
    *out = data;
    *out_size = (size_t)len;
    return ELF_OK;
}

static elf_status parse_ehdr(const elf_buffer *buf, Elf32_Ehdr *eh)
{
    const uint8_t *p = buf->data;

    if (buf->size < 4 || p[0] != 0x7F || p[1] != 'E' || p[2] != 'L' ||
        p[3] != 'F') {
        return ELF_ERR_MAGIC;
    }
    if (buf->size < EI_NIDENT || p[EI_CLASS] != ELFCLASS32) {
        return ELF_ERR_CLASS;
    }
    if (p[EI_DATA] != ELFDATA2LSB || buf->size < EHDR_SIZE) {
        return ELF_ERR_FORMAT;
    }
    memcpy(eh->e_ident, p, EI_NIDENT);
    eh->e_type      = read_u16(p + 16);
    eh->e_machine   = read_u16(p + 18);
    eh->e_version   = read_u32(p + 20);
    eh->e_entry     = read_u32(p + 24);
    eh->e_phoff     = read_u32(p + 28);
    eh->e_shoff     = read_u32(p + 32);
    eh->e_flags     = read_u32(p + 36);
    eh->e_ehsize    = read_u16(p + 40);
    eh->e_phentsize = read_u16(p + 42);
    eh->e_phnum     = read_u16(p + 44);
    eh->e_shentsize = read_u16(p + 46);
    eh->e_shnum     = read_u16(p + 48);
    eh->e_shstrndx  = read_u16(p + 50);

    if (eh->e_shnum == 0 || eh->e_shentsize < SHDR_SIZE ||
        eh->e_shstrndx >= eh->e_shnum ||
        !in_bounds(buf, eh->e_shoff,
                   (uint32_t)eh->e_shnum * eh->e_shentsize)) {
        return ELF_ERR_FORMAT;
    }
    return ELF_OK;
}

static void parse_shdr(const uint8_t *p, Elf32_Shdr *sh)
{
    sh->sh_name      = read_u32(p);
    sh->sh_type      = read_u32(p + 4);
    sh->sh_flags     = read_u32(p + 8);
    sh->sh_addr      = read_u32(p + 12);
    sh->sh_offset    = read_u32(p + 16);
    sh->sh_size      = read_u32(p + 20);
    sh->sh_link      = read_u32(p + 24);
    sh->sh_info      = read_u32(p + 28);
    sh->sh_addralign = read_u32(p + 32);
    sh->sh_entsize   = read_u32(p + 36);
}

/* Reads all section headers into a new array. */
static elf_status load_shdrs(const elf_buffer *buf, const Elf32_Ehdr *eh,
                             Elf32_Shdr **out)
{
    Elf32_Shdr *shdrs;
    uint16_t    i;

    shdrs = malloc(eh->e_shnum * sizeof(*shdrs));
    if (shdrs == NULL) {
        return ELF_ERR_NOMEM;
    }
    for (i = 0; i < eh->e_shnum; i++) {
        parse_shdr(buf->data + eh->e_shoff + (size_t)i * eh->e_shentsize,
                   &shdrs[i]);
    }
    *out = shdrs;
    return ELF_OK;
}

/* Returns NUL-terminated string at offset in string table, or NULL. */
static const char *strtab_get(const elf_buffer *buf, const Elf32_Shdr *strtab,
                              uint32_t offset)
{
    const char *start;

    if (offset >= strtab->sh_size ||
        !in_bounds(buf, strtab->sh_offset, strtab->sh_size)) {
        return NULL;
    }
    start = (const char *)buf->data + strtab->sh_offset + offset;
    if (memchr(start, '\0', strtab->sh_size - offset) == NULL) {
        return NULL;
    }
    return start;
}

/* Matches ".text" and ".text.*" for prefix ".text". */
static int section_matches(const char *name, const char *prefix)
{
    size_t len = strlen(prefix);

    return strncmp(name, prefix, len) == 0 &&
           (name[len] == '\0' || name[len] == '.');
}

static void sum_sections(const elf_buffer *buf, const Elf32_Ehdr *eh,
                         const Elf32_Shdr *shdrs, elf_section_sizes *sizes)
{
    const Elf32_Shdr *shstrtab = &shdrs[eh->e_shstrndx];
    uint16_t          i;

    for (i = 0; i < eh->e_shnum; i++) {
        const char *name = strtab_get(buf, shstrtab, shdrs[i].sh_name);

        if (name == NULL) {
            continue;
        }
        if (section_matches(name, ".text")) {
            sizes->text += shdrs[i].sh_size;
        } else if (section_matches(name, ".rodata")) {
            sizes->rodata += shdrs[i].sh_size;
        } else if (section_matches(name, ".data")) {
            sizes->data += shdrs[i].sh_size;
        } else if (section_matches(name, ".bss")) {
            sizes->bss += shdrs[i].sh_size;
        }
    }
}

static void parse_sym(const uint8_t *p, Elf32_Sym *sym)
{
    sym->st_name  = read_u32(p);
    sym->st_value = read_u32(p + 4);
    sym->st_size  = read_u32(p + 8);
    sym->st_info  = p[12];
    sym->st_other = p[13];
    sym->st_shndx = read_u16(p + 14);
}

static char *dup_string(const char *s)
{
    size_t len = strlen(s) + 1;
    char  *copy = malloc(len);

    if (copy != NULL) {
        memcpy(copy, s, len);
    }
    return copy;
}

/* Collects named object and function symbols from .symtab. */
static elf_status load_symbols(const elf_buffer *buf, const Elf32_Ehdr *eh,
                               const Elf32_Shdr *shdrs, elf_image *img)
{
    const Elf32_Shdr *symtab = NULL;
    const Elf32_Shdr *strtab;
    uint32_t          entsize;
    uint32_t          count;
    uint32_t          i;
    uint16_t          s;

    for (s = 0; s < eh->e_shnum; s++) {
        if (shdrs[s].sh_type == SHT_SYMTAB) {
            symtab = &shdrs[s];
            break;
        }
    }
    if (symtab == NULL) {
        return ELF_OK; /* stripped image */
    }
    if (symtab->sh_link >= eh->e_shnum ||
        (symtab->sh_entsize != 0 && symtab->sh_entsize < SYM_SIZE) ||
        !in_bounds(buf, symtab->sh_offset, symtab->sh_size)) {
        return ELF_ERR_FORMAT;
    }
    strtab  = &shdrs[symtab->sh_link];
    entsize = symtab->sh_entsize != 0 ? symtab->sh_entsize : SYM_SIZE;
    count   = symtab->sh_size / entsize;

    img->symbols = calloc(count != 0 ? count : 1u, sizeof(*img->symbols));
    if (img->symbols == NULL) {
        return ELF_ERR_NOMEM;
    }
    for (i = 0; i < count; i++) {
        Elf32_Sym   sym;
        const char *name;
        unsigned    type;
        elf_symbol *out;

        parse_sym(buf->data + symtab->sh_offset + (size_t)i * entsize, &sym);
        type = ELF32_ST_TYPE(sym.st_info);
        if (type != STT_OBJECT && type != STT_FUNC) {
            continue;
        }
        name = strtab_get(buf, strtab, sym.st_name);
        if (name == NULL || name[0] == '\0') {
            continue;
        }
        out = &img->symbols[img->symbol_count];
        out->name = dup_string(name);
        if (out->name == NULL) {
            return ELF_ERR_NOMEM;
        }
        out->addr = sym.st_value;
        out->size = sym.st_size;
        out->type = type == STT_FUNC ? ELF_SYM_FUNC : ELF_SYM_OBJECT;
        img->symbol_count++;
    }
    return ELF_OK;
}

elf_status elf_load(const char *path, elf_image *img)
{
    uint8_t    *data = NULL;
    elf_buffer  buf;
    Elf32_Ehdr  eh;
    Elf32_Shdr *shdrs = NULL;
    elf_status  st;

    memset(img, 0, sizeof(*img));
    st = read_file(path, &data, &buf.size);
    if (st != ELF_OK) {
        return st;
    }
    buf.data = data;

    st = parse_ehdr(&buf, &eh);
    if (st == ELF_OK) {
        st = load_shdrs(&buf, &eh, &shdrs);
    }
    if (st == ELF_OK) {
        sum_sections(&buf, &eh, shdrs, &img->sections);
        st = load_symbols(&buf, &eh, shdrs, img);
    }

    free(shdrs);
    free(data);
    if (st != ELF_OK) {
        elf_free(img);
    }
    return st;
}

void elf_free(elf_image *img)
{
    size_t i;

    if (img == NULL) {
        return;
    }
    for (i = 0; i < img->symbol_count; i++) {
        free(img->symbols[i].name);
    }
    free(img->symbols);
    memset(img, 0, sizeof(*img));
}

const char *elf_status_str(elf_status status)
{
    switch (status) {
    case ELF_OK:         return "OK";
    case ELF_ERR_OPEN:   return "cannot open or read file";
    case ELF_ERR_MAGIC:  return "not an ELF file";
    case ELF_ERR_CLASS:  return "not a 32-bit ELF file";
    case ELF_ERR_FORMAT: return "malformed ELF structure";
    case ELF_ERR_NOMEM:  return "out of memory";
    }
    return "unknown error";
}
