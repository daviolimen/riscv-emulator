#ifndef CSR_H
#define CSR_H

#include "status.h"
#include <stdint.h>

// CSRs addresses
#define CSR_SSTATUS    0x100ULL
#define CSR_SIE        0x104ULL
#define CSR_STVEC      0x105ULL
#define CSR_SCOUNTEREN 0x106ULL
#define CSR_SSCRATCH   0x140ULL
#define CSR_SEPC       0x141ULL
#define CSR_SCAUSE     0x142ULL
#define CSR_STVAL      0x143ULL
#define CSR_SIP        0x144ULL
#define CSR_SATP       0x180ULL
#define CSR_MSTATUS    0x300ULL
#define CSR_MISA       0x301ULL
#define CSR_MEDELEG    0x302ULL
#define CSR_MIDELEG    0x303ULL
#define CSR_MIE        0x304ULL
#define CSR_MTVEC      0x305ULL
#define CSR_MCOUNTEREN 0x306ULL
#define CSR_MSCRATCH   0x340ULL
#define CSR_MEPC       0x341ULL
#define CSR_MCAUSE     0x342ULL
#define CSR_MTVAL      0x343ULL
#define CSR_MIP        0x344ULL
#define CSR_MVENDORID  0xf11ULL
#define CSR_MARCHID    0xf12ULL
#define CSR_MIMPID     0xf13ULL
#define CSR_MHARTID    0xf14ULL
#define CSR_MINSTRET   0xb02ULL
#define CSR_INSTRET    0xc02ULL
#define CSR_MCYCLE     0xb00ULL
#define CSR_CYCLE      0xc00ULL
#define CSR_PMPCFG0    0x3a0ULL // PMP not enforced yet
#define CSR_PMPADDR0   0x3b0ULL
#define CSR_TSELECT    0x7a0ULL
#define CSR_TDATA1     0x7a1ULL
#define CSR_TDATA2     0x7a2ULL

// CSR bits and masks
#define MSTATUS_SIE  0x2ULL
#define MSTATUS_MIE  0x8ULL
#define MSTATUS_SPIE 0x20ULL
#define MSTATUS_MPIE 0x80ULL
#define MSTATUS_SPP  0x100ULL
#define MSTATUS_MPP  0x1800ULL
#define MSTATUS_MPRV 0x20000ULL
#define MSTATUS_SUM  0x40000ULL
#define MSTATUS_MXR  0x80000ULL
#define MSTATUS_TVM  0x100000ULL
#define MSTATUS_TW   0x200000ULL
#define MSTATUS_TSR  0x400000ULL
#define MSTATUS_MASK                                                                               \
    (MSTATUS_SIE | MSTATUS_MIE | MSTATUS_SPIE | MSTATUS_MPIE | MSTATUS_SPP | MSTATUS_MPP |         \
     MSTATUS_MPRV | MSTATUS_SUM | MSTATUS_MXR | MSTATUS_TVM | MSTATUS_TW | MSTATUS_TSR)
#define MSTATUS_UXL (1ULL << 33)
#define MSTATUS_SXL (1ULL << 35)

#define MTVEC_MODE 0x3ULL
#define MEPC_MASK  (~0x1ULL)

#define MIE_SSIE 0x2ULL
#define MIE_MSIE 0x8ULL
#define MIE_STIE 0x20ULL
#define MIE_MTIE 0x80ULL
#define MIE_SEIE 0x200ULL
#define MIE_MEIE 0x800ULL
#define MIE_MASK (MIE_SSIE | MIE_MSIE | MIE_STIE | MIE_MTIE | MIE_SEIE | MIE_MEIE)

#define MIP_SSIP     0x2ULL
#define MIP_STIP     0x20ULL
#define MIP_SEIP     0x200ULL
#define MIP_MASK     (MIP_SSIP | MIP_STIP | MIP_SEIP)
#define MIDELEG_MASK MIP_MASK

#define PMPCFG0_MASK   0xffULL
#define PMPADDR0_MASK  ((1ULL << 54) - 1)
#define MSCOUNTEREN_CY 0x1ULL
#define MSCOUNTEREN_IR 0x4ULL
#define MEDELEG_MASK   0xb3ffULL // restricting to existing exceptions
#define SATP_MODE      (0xfULL << 60)
#define SATP_ASID      (0xffffULL << 44)
#define SATP_PPN       ((1ULL << 44) - 1)

// privilege levels
#define PRIV_MACHINE 3
#define PRIV_SUPER   1
#define PRIV_USER    0

// SATP modes
#define MODE_BARE 0x0
#define MODE_SV39 0x8

typedef struct Csr_t {
    uint8_t currentPrivilege;
    uint32_t mcounteren, scounteren;
    uint64_t mstatus, mtvec, mepc, mcause, mtval, mie, mip, mscratch, minstret, pmpcfg0, pmpaddr0,
        mcycle, medeleg, mideleg, stvec, sepc, scause, stval, sscratch, satp;
} Csr_t;

void csrInit(Csr_t *csrs);
Status_t csrRead(uint64_t *dest, Csr_t *csr, uint64_t addr);
Status_t csrWrite(Csr_t *csr, uint64_t addr, uint64_t value);

#endif