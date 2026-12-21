#include "trap.h"
#include "cpu.h"
#include <assert.h>

void trapEnter(Cpu_t *cpu, Exception_t exc) {
    assert(exc.cause != EXC_NONE);
    Csr_t *csr = &cpu->csr;
    csr->mepc = cpu->pc;
    csr->mcause = exc.cause;
    csr->mtval = exc.tval;
    if (csr->mstatus & MSTATUS_MIE)
        csr->mstatus |= MSTATUS_MPIE;
    else
        csr->mstatus &= ~MSTATUS_MPIE;
    csr->mstatus &= ~MSTATUS_MIE;
    // MPP skipped because for now it is always 11
    cpu->pc = csr->mtvec & ~MTVEC_MODE;
}