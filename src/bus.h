#ifndef BUS_H
#define BUS_H

#include "dram.h"
#include "status.h"
#include <stdint.h>

static const uint64_t DRAM_BASE = 0x80000000;
static const uint64_t DRAM_SIZE = (uint64_t)1024 * 1024 * 128; // 128MiB

typedef struct bus_t {
    dram_t dram;
} bus_t;

Status_t busInit(bus_t *bus, uint8_t *code, size_t size);
Status_t busLoad(uint64_t *dest, bus_t *bus, uint64_t addr, uint64_t size);
Status_t busStore(bus_t *bus, uint64_t addr, uint64_t size, uint64_t value);
void busFree(bus_t *bus);

#endif
