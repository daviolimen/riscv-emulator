#include "dram.h"
#include <stdlib.h>
#include <string.h>

Status_t dramInit(Dram_t *dram, uint64_t dramSize) {
    dram->dram = calloc(dramSize, 1);
    if (dram->dram == NULL) {
        return ALLOCATION_ERR;
    }
    return SUCCESS;
}

Status_t dramLoad(uint64_t *dest, Dram_t *dram, uint64_t offs, uint8_t size) {
    if (size != 1 && size != 2 && size != 4 && size != 8)
        return INVALID_SIZE_ERR;
    *dest = 0;
    for (size_t i = 0; i < size; i++) {
        *dest |= ((uint64_t)dram->dram[offs + i]) << (i << 3);
    }
    return SUCCESS;
}

Status_t dramStore(Dram_t *dram, uint64_t offs, uint8_t size, uint64_t value) {
    if (size != 1 && size != 2 && size != 4 && size != 8)
        return INVALID_SIZE_ERR;
    for (size_t i = 0; i < size; i++) {
        dram->dram[offs + i] = (uint8_t)((value >> (i << 3)) & 0xff);
    }
    return SUCCESS;
}

Status_t dramWrite(Dram_t *dram, uint64_t offs, const uint8_t *buf, size_t size) {
    memcpy(dram->dram + offs, buf, size);
    return SUCCESS;
}

void dramFree(Dram_t *dram) { free(dram->dram); }
