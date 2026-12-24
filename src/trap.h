#ifndef TRAP_H
#define TRAP_H

#include <stdint.h>

typedef enum {
    EXC_INST_ADDR_MISALIGNED = 0,
    EXC_INST_ACCESS_FAULT = 1,
    EXC_ILLEGAL_INSTRUCTION = 2,
    EXC_BREAKPOINT = 3,
    EXC_LOAD_ADDR_MISALIGNED = 4,
    EXC_LOAD_ACCESS_FAULT = 5,
    EXC_STORE_AMO_ADDR_MISALIGNED = 6,
    EXC_STORE_AMO_ACCESS_FAULT = 7,
    EXC_USER_ECALL = 8,
    EXC_SUPERVISOR_ECALL = 9,
    EXC_MACHINE_ECALL = 11,
    EXC_INST_PAGE_FAULT = 12,
    EXC_LOAD_PAGE_FAULT = 13,
    EXC_STORE_AMO_PAGE_FAULT = 15,
    EXC_NONE = -1
} Cause_t;

typedef struct Exception_t {
    Cause_t cause;
    uint64_t tval;
} Exception_t;

typedef struct Cpu_t Cpu_t; // forward declaration

void trapEnter(Cpu_t *cpu, Exception_t exc);

#endif