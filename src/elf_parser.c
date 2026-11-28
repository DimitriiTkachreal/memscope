#include "elf_parser.h"

#include <stdlib.h>
#include <string.h>

elf_status elf_load(const char *path, elf_image *img)
{
    (void)path;
    memset(img, 0, sizeof(*img));
    return ELF_ERR_OPEN;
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
