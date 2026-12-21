#ifndef CSR_H
#define CSR_H

#include "status.h"
#include <stdint.h>

// CSRs addresses
#define CSR_MHARTID  0xf14ULL
#define CSR_MSTATUS  0x300ULL
#define CSR_MTVEC    0x305ULL
#define CSR_MEPC     0x341ULL
#define CSR_MCAUSE   0x342ULL
#define CSR_MTVAL    0x343ULL
#define CSR_MIE      0x304ULL
#define CSR_MSCRATCH 0x340ULL

#define MSTATUS_MIE  0x8ULL
#define MSTATUS_MPIE 0x80ULL
#define MSTATUS_MPP  0x1800ULL
#define MTVEC_MODE   0x3ULL
#define MEPC_MASK    (~0x3ULL)
#define MIE_MSIE     0x8ULL
#define MIE_MTIE     0x80ULL
#define MIE_MEIE     0x800ULL

typedef struct Csr_t {
    uint64_t mstatus, mtvec, mepc, mcause, mtval, mie, mscratch;
} Csr_t;

void csrInit(Csr_t *csrs);
Status_t csrRead(uint64_t *dest, Csr_t *csr, uint64_t addr);
Status_t csrWrite(Csr_t *csr, uint64_t addr, uint64_t value);

#endif