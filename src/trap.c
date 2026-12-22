#include "trap.h"
#include "cpu.h"
#include <assert.h>

void trapEnter(Cpu_t *cpu, Exception_t exc) {
    assert(exc.cause != EXC_NONE);
    Csr_t *csr = &cpu->csr;
    if ((csr->currentPrivilege != PRIV_MACHINE) &&
        (csr->medeleg & (1ULL << exc.cause))) { // this exception is delegated
        csr->sepc = cpu->pc;
        csr->scause = exc.cause;
        csr->stval = exc.tval;

        if (csr->mstatus & MSTATUS_SIE)
            csr->mstatus |= MSTATUS_SPIE;
        else
            csr->mstatus &= ~MSTATUS_SPIE;
        csr->mstatus &= ~MSTATUS_SIE;

        if (csr->currentPrivilege == PRIV_SUPER)
            csr->mstatus |= MSTATUS_SPP;
        else
            csr->mstatus &= ~MSTATUS_SPP;

        csr->currentPrivilege = PRIV_SUPER;
        cpu->pc = csr->stvec & ~MTVEC_MODE;
    } else {
        csr->mepc = cpu->pc;
        csr->mcause = exc.cause;
        csr->mtval = exc.tval;

        if (csr->mstatus & MSTATUS_MIE)
            csr->mstatus |= MSTATUS_MPIE;
        else
            csr->mstatus &= ~MSTATUS_MPIE;
        csr->mstatus &= ~MSTATUS_MIE;

        csr->mstatus &= ~MSTATUS_MPP;
        csr->mstatus |= csr->currentPrivilege << 11;

        csr->currentPrivilege = PRIV_MACHINE;
        cpu->pc = csr->mtvec & ~MTVEC_MODE;
    }
}