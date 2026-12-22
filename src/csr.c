#include "csr.h"
#include <string.h>

void csrInit(Csr_t *csr) {
    memset(csr, 0, sizeof(Csr_t));
    csr->mstatus = MSTATUS_MPP;
}

Status_t csrRead(uint64_t *dest, Csr_t *csr, uint64_t addr) {
    switch (addr) {
    case CSR_MHARTID: // constant
    case CSR_MVENDORID:
    case CSR_MARCHID:
    case CSR_MIMPID:
    case CSR_TSELECT:
    case CSR_TDATA1:
    case CSR_TDATA2:
        *dest = 0x0;
        break;
    case CSR_INSTRET:
    case CSR_MINSTRET:
        *dest = csr->minstret;
        break;
    case CSR_CYCLE:
    case CSR_MCYCLE:
        *dest = csr->mcycle;
        break;
    case CSR_MSTATUS:
        *dest = csr->mstatus;
        break;
    case CSR_MISA:
        *dest = (1ULL << 63) | (1ULL << 12) | (1ULL << 8) | (1ULL << 0); // 64 bits, M, I, A
        break;
    case CSR_MTVEC:
        *dest = csr->mtvec;
        break;
    case CSR_MEPC:
        *dest = csr->mepc;
        break;
    case CSR_MCAUSE:
        *dest = csr->mcause;
        break;
    case CSR_MTVAL:
        *dest = csr->mtval;
        break;
    case CSR_MIE:
        *dest = csr->mie;
        break;
    case CSR_MSCRATCH:
        *dest = csr->mscratch;
        break;
    case CSR_PMPCFG0:
        *dest = csr->pmpcfg0;
        break;
    case CSR_PMPADDR0:
        *dest = csr->pmpaddr0;
        break;
    default:
        return INVALID_CSR_ERR;
    }
    return SUCCESS;
}

Status_t csrWrite(Csr_t *csr, uint64_t addr, uint64_t value) {
    if ((addr & 0xc00) == 0xc00)
        return INVALID_CSR_WRITE_ERR;
    uint64_t mask;
    switch (addr) {
    case CSR_MISA: // ignored
    case CSR_TSELECT:
    case CSR_TDATA1:
    case CSR_TDATA2:
        break;
    case CSR_MSTATUS:
        mask = MSTATUS_MIE | MSTATUS_MPIE;
        csr->mstatus = (csr->mstatus & ~mask) | (mask & value);
        break;
    case CSR_MTVEC:
        csr->mtvec = value & ~0x2ULL; // ignores the bit 1 of the MTVEC_MODE
        break;
    case CSR_MEPC:
        csr->mepc = value & MEPC_MASK;
        break;
    case CSR_MCAUSE:
        csr->mcause = value;
        break;
    case CSR_MTVAL:
        csr->mtval = value;
        break;
    case CSR_MIE:
        mask = MIE_MSIE | MIE_MTIE | MIE_MEIE;
        csr->mie = (csr->mie & ~mask) | (mask & value);
        break;
    case CSR_MSCRATCH:
        csr->mscratch = value;
        break;
    case CSR_MINSTRET:
        csr->minstret = value - 1; // because we are going to increment it on cpuStep
        break;
    case CSR_MCYCLE:
        csr->mcycle = value - 1; // same trick as minstret
        break;
    case CSR_PMPCFG0:
        csr->pmpcfg0 = value & PMPCFG0_MASK;
        break;
    case CSR_PMPADDR0:
        csr->pmpaddr0 = value & PMPADDR0_MASK;
        break;
    default:
        return INVALID_CSR_ERR;
    }
    return SUCCESS;
}
