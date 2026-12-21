#ifndef CPU_H
#define CPU_H

#include "bus.h"
#include "csr.h"
#include "trap.h"
#include <stdint.h>

typedef struct Cpu_t {
    uint64_t regs[32];
    uint64_t pc, nextPc;
    Csr_t csr;
    Bus_t *bus;
} Cpu_t;

Status_t cpuInit(Cpu_t *cpu, Bus_t *bus);
void cpuDumpRegisters(Cpu_t *cpu);
void cpuStep(Cpu_t *cpu);
void cpuFree(Cpu_t *cpu);

#endif