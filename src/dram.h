#ifndef DRAM_H
#define DRAM_H

#include "status.h"
#include <stddef.h>
#include <stdint.h>

typedef struct dram_t {
    uint8_t *dram;
} dram_t;

Status_t dramInit(dram_t *dram, uint64_t dramSize, uint8_t *code, size_t size);
Status_t dramLoad(uint64_t *dest, dram_t *dram, uint64_t offs, uint64_t size);
Status_t dramStore(dram_t *dram, uint64_t offs, uint64_t size, uint64_t value);
void dramFree(dram_t *dram);

#endif