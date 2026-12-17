#include "bus.h"

Status_t busInit(bus_t *bus, uint8_t *code, size_t size) {
    dram_t dram;
    Status_t res = dramInit(&dram, code, size);
    if (res != SUCCESS)
        return res;
    bus->dram = &dram;
    return SUCCESS;
}

Status_t busLoad(uint64_t *dest, bus_t *bus, uint64_t addr, uint64_t size) {
    if (addr < DRAM_BASE || addr + size - 1 < DRAM_BASE)
        return INVALID_ADDR_ERR;
    return dramLoad(dest, bus->dram, addr - DRAM_BASE, size);
}

Status_t busStore(bus_t *bus, uint64_t addr, uint64_t size, uint64_t value) {
    if (addr < DRAM_BASE || addr + size - 1 < DRAM_BASE)
        return INVALID_ADDR_ERR;
    return dramStore(bus->dram, addr - DRAM_BASE, size, value);
}

void busFree(bus_t *bus) { dramFree(bus->dram); }
