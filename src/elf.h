#ifndef ELF_H
#define ELF_H

#include "bus.h"
#include <elf.h>

Status_t elfLoad(bus_t *bus, const uint8_t *buf, size_t size, uint64_t *entry);

#endif