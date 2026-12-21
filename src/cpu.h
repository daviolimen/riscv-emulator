#ifndef CPU_H
#define CPU_H

#include "bus.h"
#include "csr.h"
#include "trap.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct Cpu_t {
    uint64_t regs[32], pc, nextPc;
    Csr_t csr;
    Bus_t *bus;
    struct {
        bool valid;
        uint64_t addr;
    } reservation;
} Cpu_t;

Status_t cpuInit(Cpu_t *cpu, Bus_t *bus);
void cpuDumpRegisters(Cpu_t *cpu);
void cpuStep(Cpu_t *cpu);
void cpuFree(Cpu_t *cpu);

#endif