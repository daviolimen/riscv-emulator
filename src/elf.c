#include "elf.h"
#include <string.h>

static Status_t validHeader(const Elf64_Ehdr *hdr) {
    if (memcmp(hdr->e_ident, ELFMAG, SELFMAG) != 0)
        return INVALID_ELF_ERR;

    if (hdr->e_ident[EI_CLASS] != ELFCLASS64)
        return INVALID_ELF_ERR;

    if (hdr->e_ident[EI_DATA] != ELFDATA2LSB)
        return INVALID_ELF_ERR;

    if (hdr->e_type != ET_EXEC)
        return INVALID_ELF_ERR;

    if (hdr->e_machine != EM_RISCV)
        return INVALID_ELF_ERR;

    if (hdr->e_phentsize < sizeof(Elf64_Phdr))
        return INVALID_ELF_ERR;

    return SUCCESS;
}

Status_t elfLoad(bus_t *bus, const uint8_t *buf, size_t size, uint64_t *entry) {
    if (size < sizeof(Elf64_Ehdr))
        return INVALID_ELF_ERR;
    Elf64_Ehdr hdr;
    memcpy(&hdr, buf, sizeof(Elf64_Ehdr));
    Status_t st = validHeader(&hdr);
    if (st != SUCCESS)
        return st;
    for (uint64_t i = 0; i < hdr.e_phnum; i++) {
        if (hdr.e_phoff > size || hdr.e_phentsize * i + sizeof(Elf64_Phdr) > size - hdr.e_phoff) {
            return INVALID_ELF_ERR;
        }
        Elf64_Phdr phdr;
        memcpy(&phdr, buf + hdr.e_phoff + hdr.e_phentsize * i, sizeof(Elf64_Phdr));
        if (phdr.p_type != PT_LOAD)
            continue;
        if (phdr.p_offset > size || phdr.p_filesz > size - phdr.p_offset)
            return INVALID_ELF_ERR;
        st = busWrite(bus, phdr.p_paddr, buf + phdr.p_offset, phdr.p_filesz);
        if (st != SUCCESS)
            return st;
    }
    *entry = hdr.e_entry;
    return SUCCESS;
}
