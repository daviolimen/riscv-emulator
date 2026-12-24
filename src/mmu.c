#include "mmu.h"

static inline Exception_t getAccessTypePageFault(uint8_t accessType, uint64_t virtAddr) {
    switch (accessType) {
    case PTE_EXEC:
        return (Exception_t){EXC_INST_PAGE_FAULT, virtAddr};
    case PTE_READ:
        return (Exception_t){EXC_LOAD_PAGE_FAULT, virtAddr};
    case PTE_WRITE:
        return (Exception_t){EXC_STORE_AMO_PAGE_FAULT, virtAddr};
    default: // shouldn't be reachable
        return (Exception_t){EXC_INST_PAGE_FAULT, virtAddr};
    }
}

static inline Exception_t getAccessTypeAccessFault(uint8_t accessType, uint64_t virtAddr) {
    switch (accessType) {
    case PTE_EXEC:
        return (Exception_t){EXC_INST_ACCESS_FAULT, virtAddr};
    case PTE_READ:
        return (Exception_t){EXC_LOAD_ACCESS_FAULT, virtAddr};
    case PTE_WRITE:
        return (Exception_t){EXC_STORE_AMO_ACCESS_FAULT, virtAddr};
    default: // shouldn't be reachable
        return (Exception_t){EXC_INST_ACCESS_FAULT, virtAddr};
    }
}

Exception_t virtAddrTranslate(uint64_t *physAddr, Cpu_t *cpu, uint64_t virtAddr,
                              uint8_t accessType) {
    Csr_t *csr = &cpu->csr;
    *physAddr = virtAddr;

    if (((csr->satp & SATP_MODE) >> 60) == MODE_BARE)
        return (Exception_t){EXC_NONE, 0};

    uint8_t effPriv = ((csr->mstatus & MSTATUS_MPRV) && accessType != PTE_EXEC)
                          ? ((csr->mstatus & MSTATUS_MPP) >> 11)
                          : csr->currentPrivilege;
    if (effPriv == PRIV_MACHINE)
        return (Exception_t){EXC_NONE, 0};

    Exception_t pageFault = getAccessTypePageFault(accessType, virtAddr);
    Exception_t accessFault = getAccessTypeAccessFault(accessType, virtAddr);
    uint64_t tmp = virtAddr >> 38;
    if (tmp != 0 && tmp != ((1ULL << 26) - 1))
        return pageFault;
    uint64_t rootTableAddr, vpn, pte, currLevel;
    rootTableAddr = (csr->satp & SATP_PPN) * 4096;
    currLevel = 2;
    while (true) {
        vpn = (virtAddr >> (12 + 9 * currLevel)) & ((1ULL << 9) - 1);
        if (busLoad(&pte, cpu->bus, rootTableAddr + vpn * 8, 8) != SUCCESS)
            return accessFault;
        if (!(pte & PTE_VALID)) // invalid PTE
            return pageFault;
        if ((pte & PTE_WRITE) && !(pte & PTE_READ)) // W = 1 with R = 0
            return pageFault;
        if (pte & PTE_RESERVED)
            return pageFault;
        if (!(pte & PTE_READ) && !(pte & PTE_EXEC)) {
            if (currLevel == 0)
                return pageFault;
            currLevel--;
            rootTableAddr = ((pte & PTE_PPN) >> 10) * 4096;
            continue;
        }
        break;
    }
    if ((effPriv == PRIV_USER) && !(pte & PTE_USER))
        return pageFault;
    if ((effPriv == PRIV_SUPER) && (pte & PTE_USER) &&
        (!(csr->mstatus & MSTATUS_SUM) || (accessType == PTE_EXEC)))
        return pageFault;

    if (!(pte & accessType) &&
        !(accessType == PTE_READ && (pte & PTE_EXEC) && (csr->mstatus & MSTATUS_MXR)))
        return pageFault;

    if (pte & (((1ULL << currLevel * 9) - 1) << 10))
        return pageFault;
    if (!(pte & PTE_ACCESSED))
        return pageFault;
    if ((accessType == PTE_WRITE) && !(pte & PTE_DIRTY))
        return pageFault;
    *physAddr = virtAddr & ((1ULL << (12 + 9 * currLevel)) - 1);
    *physAddr |= (pte & PTE_PPN) << 2;
    return (Exception_t){EXC_NONE, 0};
}