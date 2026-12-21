#ifndef DRAM_H
#define DRAM_H

#include "status.h"
#include <stddef.h>
#include <stdint.h>

typedef struct dram_t {
    uint8_t *dram;
} dram_t;

Status_t dramInit(dram_t *dram, uint64_t dramSize);
Status_t dramLoad(uint64_t *dest, dram_t *dram, uint64_t offs, uint8_t size);
Status_t dramStore(dram_t *dram, uint64_t offs, uint8_t size, uint64_t value);
Status_t dramWrite(dram_t *dram, uint64_t offs, const uint8_t *buf, size_t size);
void dramFree(dram_t *dram);

#endif