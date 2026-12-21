#ifndef BUS_H
#define BUS_H

#include "dram.h"
#include "status.h"
#include <stdint.h>

static const uint64_t DRAM_BASE = 0x80000000;
static const uint64_t DRAM_SIZE = (uint64_t)1024 * 1024 * 128; // 128MiB

typedef struct Bus_t {
    Dram_t dram;
} Bus_t;

Status_t busInit(Bus_t *bus);
Status_t busLoad(uint64_t *dest, Bus_t *bus, uint64_t addr, uint8_t size);
Status_t busStore(Bus_t *bus, uint64_t addr, uint8_t size, uint64_t value);
Status_t busWrite(Bus_t *bus, uint64_t addr, const uint8_t *buf, size_t size);
void busFree(Bus_t *bus);

#endif
