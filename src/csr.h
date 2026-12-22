#ifndef CSR_H
#define CSR_H

#include "status.h"
#include <stdint.h>

// CSRs addresses
#define CSR_MSTATUS   0x300ULL
#define CSR_MISA      0x301ULL
#define CSR_MTVEC     0x305ULL
#define CSR_MEPC      0x341ULL
#define CSR_MCAUSE    0x342ULL
#define CSR_MTVAL     0x343ULL
#define CSR_MIE       0x304ULL
#define CSR_MSCRATCH  0x340ULL
#define CSR_MVENDORID 0xf11ULL
#define CSR_MARCHID   0xf12ULL
#define CSR_MIMPID    0xf13ULL
#define CSR_MHARTID   0xf14ULL
#define CSR_MINSTRET  0xb02ULL
#define CSR_INSTRET   0xc02ULL
#define CSR_MCYCLE    0xb00ULL
#define CSR_CYCLE     0xc00ULL
#define CSR_PMPCFG0   0x3a0ULL // PMP not enforced yet
#define CSR_PMPADDR0  0x3b0ULL
#define CSR_TSELECT   0x7a0ULL
#define CSR_TDATA1    0x7a1ULL
#define CSR_TDATA2    0x7a2ULL

#define MSTATUS_MIE   0x8ULL
#define MSTATUS_MPIE  0x80ULL
#define MSTATUS_MPP   0x1800ULL
#define MTVEC_MODE    0x3ULL
#define MEPC_MASK     (~0x3ULL)
#define MIE_MSIE      0x8ULL
#define MIE_MTIE      0x80ULL
#define MIE_MEIE      0x800ULL
#define PMPCFG0_MASK  0xffULL
#define PMPADDR0_MASK ((1ULL << 54) - 1)

typedef struct Csr_t {
    uint64_t mstatus, mtvec, mepc, mcause, mtval, mie, mscratch, minstret, pmpcfg0, pmpaddr0,
        mcycle;
} Csr_t;

void csrInit(Csr_t *csrs);
Status_t csrRead(uint64_t *dest, Csr_t *csr, uint64_t addr);
Status_t csrWrite(Csr_t *csr, uint64_t addr, uint64_t value);

#endif