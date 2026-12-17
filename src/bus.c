#include "bus.h"

Status_t busInit(bus_t *bus, uint8_t *code, size_t size) { return dramInit(bus->dram, code, size); }

Status_t busLoad(uint64_t *dest, bus_t *bus, uint64_t addr, uint64_t size) {
    if (addr < DRAM_BASE)
        return INVALID_ADDR_ERR;
    return dramLoad(dest, bus->dram, addr, size);
}

Status_t busStore(bus_t *bus, uint64_t addr, uint64_t size, uint64_t value) {
    if (addr < DRAM_BASE)
        return INVALID_ADDR_ERR;
    return dramStore(bus->dram, addr, size, value);
}
