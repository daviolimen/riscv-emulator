#include "bus.h"
#include <string.h>

Status_t busInit(Bus_t *bus) {
    Status_t res = dramInit(&bus->dram, DRAM_SIZE);
    if (res != SUCCESS)
        return res;
    return SUCCESS;
}

Status_t busLoad(uint64_t *dest, Bus_t *bus, uint64_t addr, uint8_t size) {
    if (addr < DRAM_BASE || addr + size - 1 < DRAM_BASE || addr + size - 1 >= DRAM_BASE + DRAM_SIZE)
        return INVALID_ADDR_ERR;
    return dramLoad(dest, &bus->dram, addr - DRAM_BASE, size);
}

Status_t busStore(Bus_t *bus, uint64_t addr, uint8_t size, uint64_t value) {
    if (addr < DRAM_BASE || addr + size - 1 < DRAM_BASE || addr + size - 1 >= DRAM_BASE + DRAM_SIZE)
        return INVALID_ADDR_ERR;
    return dramStore(&bus->dram, addr - DRAM_BASE, size, value);
}

Status_t busWrite(Bus_t *bus, uint64_t addr, const uint8_t *buf, size_t size) {
    if (addr < DRAM_BASE || addr + size - 1 < DRAM_BASE || addr + size - 1 >= DRAM_BASE + DRAM_SIZE)
        return INVALID_ADDR_ERR;
    return dramWrite(&bus->dram, addr - DRAM_BASE, buf, size);
}

void busFree(Bus_t *bus) { dramFree(&bus->dram); }
