#ifndef DRAM_H
#define DRAM_H

#include "status.h"
#include <stddef.h>
#include <stdint.h>

typedef struct Dram_t {
    uint8_t *dram;
} Dram_t;

Status_t dramInit(Dram_t *dram, uint64_t dramSize);
Status_t dramLoad(uint64_t *dest, Dram_t *dram, uint64_t offs, uint8_t size);
Status_t dramStore(Dram_t *dram, uint64_t offs, uint8_t size, uint64_t value);
Status_t dramWrite(Dram_t *dram, uint64_t offs, const uint8_t *buf, size_t size);
void dramFree(Dram_t *dram);

#endif