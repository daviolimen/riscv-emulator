#include "dram.h"
#include <stdlib.h>
#include <string.h>

Status_t dramInit(dram_t *dram, uint64_t dramSize, uint8_t *code, size_t size) {
    if (size > dramSize) {
        return BIG_CODE_ERR;
    }
    dram->dram = calloc(dramSize, 1);
    if (dram->dram == NULL) {
        return ALLOCATION_ERR;
    }
    memcpy(dram->dram, code, size);
    return SUCCESS;
}

Status_t dramLoad(uint64_t *dest, dram_t *dram, uint64_t offs, uint64_t size) {
    if (size != 1 && size != 2 && size != 4 && size != 8)
        return INVALID_SIZE_ERR;
    *dest = 0;
    for (size_t i = 0; i < size; i++) {
        *dest |= ((uint64_t)dram->dram[offs + i]) << (i << 3);
    }
    return SUCCESS;
}

Status_t dramStore(dram_t *dram, uint64_t offs, uint64_t size, uint64_t value) {
    if (size != 1 && size != 2 && size != 4 && size != 8)
        return INVALID_SIZE_ERR;
    for (size_t i = 0; i < size; i++) {
        dram->dram[offs + i] = (uint8_t)((value >> (i << 3)) & 0xff);
    }
    return SUCCESS;
}

void dramFree(dram_t *dram) { free(dram->dram); }
