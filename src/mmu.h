#ifndef MMU_H
#define MMU_H

#include "cpu.h"

#define PTE_VALID    0x1
#define PTE_READ     0x2
#define PTE_WRITE    0x4
#define PTE_EXEC     0x8
#define PTE_USER     0x10
#define PTE_GLOBAL   0x20
#define PTE_ACCESSED 0x40
#define PTE_DIRTY    0x80
#define PTE_PPN      (((1ULL << 44) - 1) << 10)
#define PTE_RESERVED (0xffcULL << 52)

#define VIRT_ADDR_VPN2 (0x1ffULL << 30)
#define VIRT_ADDR_VPN1 (0x1ffULL << 21)
#define VIRT_ADDR_VPN0 (0x1ffULL << 12)
#define VIRT_ADDR_OFFS 0xfffULL

Exception_t virtAddrTranslate(uint64_t *physAddr, Cpu_t *cpu, uint64_t virtAddr,
                              uint8_t accessType);

#endif