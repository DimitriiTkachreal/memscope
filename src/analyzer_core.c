#include "analyzer_core.h"

#include <stdlib.h>
#include <string.h>

static void fill_usage(mem_usage *u, uint64_t used, uint32_t limit)
{
    u->used    = used;
    u->limit   = limit;
    u->percent = (double)used * 100.0 / (double)limit;
    /* Integer compare avoids rounding at the threshold. */
    u->warning = used * 100u > (uint64_t)limit * ANALYZER_WARN_PERCENT;
}

analyzer_status analyzer_run(const elf_section_sizes *sections,
                             uint32_t flash_limit, uint32_t ram_limit,
                             analysis_result *result)
{
    uint64_t flash_used;
    uint64_t ram_used;

    memset(result, 0, sizeof(*result));
    if (flash_limit == 0 || ram_limit == 0) {
        return ANALYZER_ERR_LIMIT;
    }

    flash_used = (uint64_t)sections->text + sections->rodata + sections->data;
    ram_used   = (uint64_t)sections->data + sections->bss;

    fill_usage(&result->flash, flash_used, flash_limit);
    fill_usage(&result->ram, ram_used, ram_limit);
    return ANALYZER_OK;
}

static int compare_symbols(const void *pa, const void *pb)
{
    const elf_symbol *a = pa;
    const elf_symbol *b = pb;

    if (a->size != b->size) {
        return a->size < b->size ? 1 : -1;
    }
    return strcmp(a->name, b->name);
}

void analyzer_sort_symbols(elf_symbol *symbols, size_t count)
{
    if (symbols != NULL && count > 1) {
        qsort(symbols, count, sizeof(*symbols), compare_symbols);
    }
}

const char *analyzer_status_str(analyzer_status status)
{
    switch (status) {
    case ANALYZER_OK:        return "OK";
    case ANALYZER_ERR_LIMIT: return "MCU memory limit is zero";
    }
    return "unknown error";
}
