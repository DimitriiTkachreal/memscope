/* Checks elf_load error codes on invalid input files. */

#include "elf_parser.h"

#include <stdio.h>
#include <string.h>

static int failures;

static int write_file(const char *path, const void *data, size_t len)
{
    FILE *fp = fopen(path, "wb");
    int   ok;

    if (fp == NULL) {
        return 0;
    }
    ok = fwrite(data, 1, len, fp) == len;
    return fclose(fp) == 0 && ok;
}

static void expect(const char *what, const char *path, elf_status expected)
{
    elf_image  img;
    elf_status st = elf_load(path, &img);

    if (st != expected) {
        fprintf(stderr, "FAIL %s: got \"%s\", expected \"%s\"\n", what,
                elf_status_str(st), elf_status_str(expected));
        failures++;
    } else if (img.symbols != NULL || img.symbol_count != 0) {
        fprintf(stderr, "FAIL %s: image not empty after error\n", what);
        failures++;
    } else {
        printf("ok   %s -> %s\n", what, elf_status_str(st));
    }
    elf_free(&img);
}

int main(void)
{
    static const char text[] = "This is a plain text file, not firmware.\n";
    uint8_t elf64[64];

    memset(elf64, 0, sizeof(elf64));
    elf64[0] = 0x7F;
    elf64[1] = 'E';
    elf64[2] = 'L';
    elf64[3] = 'F';
    elf64[4] = 2; /* ELFCLASS64 */
    elf64[5] = 1;

    if (!write_file("not_elf.txt", text, sizeof(text) - 1) ||
        !write_file("elf64.bin", elf64, sizeof(elf64)) ||
        !write_file("empty.bin", "", 0)) {
        fprintf(stderr, "FAIL cannot create test files\n");
        return 1;
    }

    expect("non-ELF text file", "not_elf.txt", ELF_ERR_MAGIC);
    expect("empty file", "empty.bin", ELF_ERR_MAGIC);
    expect("ELF64 header", "elf64.bin", ELF_ERR_CLASS);
    expect("missing file", "no_such_file.elf", ELF_ERR_OPEN);

    remove("not_elf.txt");
    remove("elf64.bin");
    remove("empty.bin");
    return failures == 0 ? 0 : 1;
}
