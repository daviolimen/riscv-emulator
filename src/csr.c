#include "csr.h"
#include <string.h>

void csrInit(Csr_t *csr) {
    memset(csr, 0, sizeof(Csr_t));
    csr->currentPrivilege = PRIV_MACHINE;
    csr->mstatus = MSTATUS_MPP | MSTATUS_UXL | MSTATUS_SXL; // machine mode, UXL and SXL
}

Status_t csrRead(uint64_t *dest, Csr_t *csr, uint64_t addr) {
    if (((addr >> 8) & 0x3) > csr->currentPrivilege)
        return INVALID_CSR_ERR;
    uint64_t mask;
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
        switch (csr->currentPrivilege) {
        case PRIV_USER:
            if (!(csr->scounteren & MSCOUNTEREN_IR))
                return INVALID_CSR_ERR;
            __attribute__((fallthrough));
        case PRIV_SUPER:
            if (!(csr->mcounteren & MSCOUNTEREN_IR))
                return INVALID_CSR_ERR;
            __attribute__((fallthrough));
        case PRIV_MACHINE:
            *dest = csr->minstret;
            break;
        default:
            return INVALID_CSR_ERR;
        }
        break;
    case CSR_CYCLE:
    case CSR_MCYCLE:
        switch (csr->currentPrivilege) {
        case PRIV_USER:
            if (!(csr->scounteren & MSCOUNTEREN_CY))
                return INVALID_CSR_ERR;
            __attribute__((fallthrough));
        case PRIV_SUPER:
            if (!(csr->mcounteren & MSCOUNTEREN_CY))
                return INVALID_CSR_ERR;
            __attribute__((fallthrough));
        case PRIV_MACHINE:
            *dest = csr->mcycle;
            break;
        default:
            return INVALID_CSR_ERR;
        }
        break;
    case CSR_MSTATUS:
        *dest = csr->mstatus;
        break;
    case CSR_SSTATUS:
        mask = MSTATUS_SIE | MSTATUS_SPIE | MSTATUS_SPP | MSTATUS_SUM | MSTATUS_MXR | MSTATUS_UXL;
        *dest = csr->mstatus & mask;
        break;
    case CSR_MISA:
        *dest = (1ULL << 63) | (1ULL << 20) | (1ULL << 18) | (1ULL << 12) | (1ULL << 8) |
                (1ULL << 2) | (1ULL << 0); // 64 bits, U, S, M, I, C, A
        break;
    case CSR_MTVEC:
        *dest = csr->mtvec;
        break;
    case CSR_STVEC:
        *dest = csr->stvec;
        break;
    case CSR_MEPC:
        *dest = csr->mepc;
        break;
    case CSR_SEPC:
        *dest = csr->sepc;
        break;
    case CSR_MCAUSE:
        *dest = csr->mcause;
        break;
    case CSR_SCAUSE:
        *dest = csr->scause;
        break;
    case CSR_MTVAL:
        *dest = csr->mtval;
        break;
    case CSR_STVAL:
        *dest = csr->stval;
        break;
    case CSR_MIE:
        *dest = csr->mie;
        break;
    case CSR_SIE:
        *dest = csr->mie & csr->mideleg;
        break;
    case CSR_MIP:
        *dest = csr->mip;
        break;
    case CSR_SIP:
        *dest = csr->mip & csr->mideleg;
        break;
    case CSR_MSCRATCH:
        *dest = csr->mscratch;
        break;
    case CSR_SSCRATCH:
        *dest = csr->sscratch;
        break;
    case CSR_PMPCFG0:
        *dest = csr->pmpcfg0;
        break;
    case CSR_PMPADDR0:
        *dest = csr->pmpaddr0;
        break;
    case CSR_MCOUNTEREN:
        *dest = csr->mcounteren;
        break;
    case CSR_SCOUNTEREN:
        *dest = csr->scounteren;
        break;
    case CSR_SATP:
        if ((csr->currentPrivilege == PRIV_SUPER) && (csr->mstatus & MSTATUS_TVM))
            return INVALID_CSR_ERR;
        *dest = csr->satp;
        break;
    case CSR_MEDELEG:
        *dest = csr->medeleg;
        break;
    case CSR_MIDELEG:
        *dest = csr->mideleg;
        break;
    default:
        return INVALID_CSR_ERR;
    }
    return SUCCESS;
}

Status_t csrWrite(Csr_t *csr, uint64_t addr, uint64_t value) {
    if (((addr >> 8) & 0x3) > csr->currentPrivilege)
        return INVALID_CSR_ERR;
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
        csr->mstatus = (csr->mstatus & ~MSTATUS_MASK) | (MSTATUS_MASK & value);
        if ((csr->mstatus & MSTATUS_MPP) == 0x1000ULL)
            csr->mstatus |= MSTATUS_MPP; // if MPP == 10, drive it to 11 (M-mode)
        break;
    case CSR_SSTATUS:
        mask = MSTATUS_SIE | MSTATUS_SPIE | MSTATUS_SPP | MSTATUS_SUM | MSTATUS_MXR;
        csr->mstatus = (csr->mstatus & ~mask) | (mask & value);
        break;
    case CSR_MTVEC:
        csr->mtvec = value & ~0x3ULL; // ignoring vectored mode for now
        break;
    case CSR_STVEC:
        csr->stvec = value & ~0x3ULL; // ignoring vectored mode for now
        break;
    case CSR_MEPC:
        csr->mepc = value & MEPC_MASK;
        break;
    case CSR_SEPC:
        csr->sepc = value & MEPC_MASK;
        break;
    case CSR_MCAUSE:
        csr->mcause = value;
        break;
    case CSR_SCAUSE:
        csr->scause = value;
        break;
    case CSR_MTVAL:
        csr->mtval = value;
        break;
    case CSR_STVAL:
        csr->stval = value;
        break;
    case CSR_MIE:
        csr->mie = (csr->mie & ~MIE_MASK) | (MIE_MASK & value);
        break;
    case CSR_SIE:
        csr->mie = (csr->mie & ~csr->mideleg) | (csr->mideleg & value);
        break;
    case CSR_MIP:
        csr->mip = (csr->mip & ~MIP_MASK) | (MIP_MASK & value);
        break;
    case CSR_SIP:
        mask = csr->mideleg & MIP_SSIP;
        csr->mip = (csr->mip & ~mask) | (mask & value);
        break;
    case CSR_MSCRATCH:
        csr->mscratch = value;
        break;
    case CSR_SSCRATCH:
        csr->sscratch = value;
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
    case CSR_MCOUNTEREN:
        csr->mcounteren = value;
        break;
    case CSR_SCOUNTEREN:
        csr->scounteren = value;
        break;
    case CSR_SATP:
        if ((csr->currentPrivilege == PRIV_SUPER) && (csr->mstatus & MSTATUS_TVM))
            return INVALID_CSR_ERR;
        uint8_t mode = (value & SATP_MODE) >> 60;
        if (mode != MODE_BARE && mode != MODE_SV39)
            break;
        csr->satp = value & ~SATP_ASID; // ignoring ASID for now
        break;
    case CSR_MEDELEG:
        csr->medeleg = value & MEDELEG_MASK;
        break;
    case CSR_MIDELEG:
        csr->mideleg = value & MIDELEG_MASK;
        break;
    default:
        return INVALID_CSR_ERR;
    }
    return SUCCESS;
}
