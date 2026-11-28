#ifndef MEMSCOPE_ANALYZER_CORE_H
#define MEMSCOPE_ANALYZER_CORE_H

/* A4: Flash and RAM usage analysis. */

#include "elf_parser.h"

#include <stdint.h>

/* Usage strictly above this percentage sets the warning flag. */
#define ANALYZER_WARN_PERCENT 90u

typedef enum {
    ANALYZER_OK = 0,
    ANALYZER_ERR_LIMIT /* zero Flash or RAM limit */
} analyzer_status;

typedef struct {
    uint64_t used;    /* bytes */
    uint32_t limit;   /* bytes */
    double   percent; /* used / limit * 100 */
    int      warning; /* nonzero above ANALYZER_WARN_PERCENT */
} mem_usage;

typedef struct analysis_result {
    mem_usage flash; /* .text + .rodata + .data */
    mem_usage ram;   /* .data + .bss */
} analysis_result;

/* Computes Flash and RAM usage of sections against limits in bytes. */
analyzer_status analyzer_run(const elf_section_sizes *sections,
                             uint32_t flash_limit, uint32_t ram_limit,
                             analysis_result *result);

/* Sorts symbols in place by size descending, ties by name ascending. */
void analyzer_sort_symbols(elf_symbol *symbols, size_t count);

/* Returns a static description of status. */
const char *analyzer_status_str(analyzer_status status);

#endif /* MEMSCOPE_ANALYZER_CORE_H */
