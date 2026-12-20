#ifndef CPU_H
#define CPU_H

#include "bus.h"
#include <stdint.h>

typedef struct cpu_t {
    uint64_t regs[32];
    uint64_t pc;
    bus_t bus;
} cpu_t;

Status_t cpuInit(cpu_t *cpu, uint8_t *code, uint64_t size);
void cpuDumpRegisters(cpu_t *cpu);
Status_t cpuLoad(uint64_t *dest, cpu_t *cpu, uint64_t addr, uint8_t size);
Status_t cpuStore(cpu_t *cpu, uint64_t addr, uint8_t size, uint64_t value);
Status_t cpuFetch(uint32_t *inst, cpu_t *cpu);
Status_t cpuExecute(cpu_t *cpu, uint32_t inst);
void cpuFree(cpu_t *cpu);

#endif