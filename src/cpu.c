#include "cpu.h"
#include "mmu.h"
#include <stdio.h>
#include <string.h>

Status_t cpuInit(Cpu_t *cpu, Bus_t *bus) {
    memset(cpu->regs, 0, sizeof(cpu->regs));
    cpu->regs[2] = DRAM_BASE + DRAM_SIZE;
    cpu->bus = bus;
    cpu->reservation.valid = false;
    csrInit(&cpu->csr);
    return busInit(cpu->bus);
}

void cpuDumpRegisters(Cpu_t *cpu) {
    static const char *abi[] = {
        "zero", " ra ", " sp ", " gp ", " tp ", " t0 ", " t1 ", " t2 ", " s0 ", " s1 ", " a0 ",
        " a1 ", " a2 ", " a3 ", " a4 ", " a5 ", " a6 ", " a7 ", " s2 ", " s3 ", " s4 ", " s5 ",
        " s6 ", " s7 ", " s8 ", " s9 ", " s10", " s11", " t3 ", " t4 ", " t5 ", " t6 ",
    };

    for (int i = 0; i < 32; i += 4) {
        printf("x%02d(%s)=%#18lx x%02d(%s)=%#18lx x%02d(%s)=%#18lx x%02d(%s)=%#18lx\n", i, abi[i],
               cpu->regs[i], i + 1, abi[i + 1], cpu->regs[i + 1], i + 2, abi[i + 2],
               cpu->regs[i + 2], i + 3, abi[i + 3], cpu->regs[i + 3]);
    }
}

// shortcut: a misaligned access crossing a page boundary only translates its first byte,
// fix before OpenSBI (raise a misaligned exception so it can emulate the access)
static Exception_t cpuLoad(uint64_t *dest, Cpu_t *cpu, uint64_t addr, uint8_t size) {
    uint64_t realAddr;
    Exception_t exc = virtAddrTranslate(&realAddr, cpu, addr, PTE_READ);
    if (exc.cause != EXC_NONE)
        return exc;
    if (busLoad(dest, cpu->bus, realAddr, size) != SUCCESS)
        return (Exception_t){EXC_LOAD_ACCESS_FAULT, addr};
    return (Exception_t){EXC_NONE, 0};
}

// same shortcut as cpuLoad
static Exception_t cpuStore(Cpu_t *cpu, uint64_t addr, uint8_t size, uint64_t value) {
    uint64_t realAddr;
    Exception_t exc = virtAddrTranslate(&realAddr, cpu, addr, PTE_WRITE);
    if (exc.cause != EXC_NONE)
        return exc;
    if (busStore(cpu->bus, realAddr, size, value) != SUCCESS)
        return (Exception_t){EXC_STORE_AMO_ACCESS_FAULT, addr};
    return (Exception_t){EXC_NONE, 0};
}

static Exception_t cpuFetch(uint32_t *inst, Cpu_t *cpu) {
    uint64_t realAddr;
    uint64_t tmp;

    Exception_t exc = virtAddrTranslate(&realAddr, cpu, cpu->pc, PTE_EXEC);
    if (exc.cause != EXC_NONE)
        return exc;
    if (busLoad(&tmp, cpu->bus, realAddr, 2) != SUCCESS)
        return (Exception_t){EXC_INST_ACCESS_FAULT, cpu->pc};

    *inst = (uint16_t)tmp;
    if ((*inst & 3) != 3) // 16-bit instruction
        return (Exception_t){EXC_NONE, 0};

    exc = virtAddrTranslate(&realAddr, cpu, cpu->pc + 2, PTE_EXEC);
    if (exc.cause != EXC_NONE)
        return exc;
    if (busLoad(&tmp, cpu->bus, realAddr, 2) != SUCCESS)
        return (Exception_t){EXC_INST_ACCESS_FAULT, cpu->pc + 2};

    tmp = (uint16_t)tmp;
    *inst |= (tmp << 16);
    return (Exception_t){EXC_NONE, 0};
}

static Exception_t cpuExecute(Cpu_t *cpu, uint32_t inst) {
    uint8_t opcode = inst & 0x7f;
    uint8_t rd = (inst >> 7) & 0x1f;
    uint8_t rs1 = (inst >> 15) & 0x1f;
    uint8_t rs2 = (inst >> 20) & 0x1f;
    uint8_t funct3 = (inst >> 12) & 0x07;
    uint8_t funct7 = (inst >> 25) & 0x7f;
    uint64_t tmp;
    Exception_t exc;

    cpu->regs[0] = 0;

    switch (opcode) {
    case 0x03:; // load
        if (funct3 == 0x7)
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
        uint64_t imm = (int64_t)(((int32_t)inst) >> 20);
        uint64_t addr = cpu->regs[rs1] + imm;
        exc = cpuLoad(&tmp, cpu, addr, 1 << (funct3 & 0x3));
        if (exc.cause != EXC_NONE)
            return exc;
        if (funct3 & 0x4)
            cpu->regs[rd] = tmp;
        else {
            uint64_t mask = 1ULL << (((1 << (funct3 & 0x3)) << 3) - 1);
            cpu->regs[rd] = (tmp ^ mask) - mask;
        }
        break;
    case 0x0f: // fence is no-op for now
        break;
    case 0x13:
        imm = ((int64_t)(int32_t)(inst & 0xfff00000)) >> 20;
        uint8_t shamt = imm & 0x3f;
        switch (funct3) {
        case 0x0: // addi
            cpu->regs[rd] = cpu->regs[rs1] + imm;
            break;
        case 0x1: // slli
            if ((funct7 >> 1) != 0)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            cpu->regs[rd] = cpu->regs[rs1] << shamt;
            break;
        case 0x2: // slti
            cpu->regs[rd] = ((int64_t)cpu->regs[rs1] < (int64_t)imm) ? 1 : 0;
            break;
        case 0x3: // sltiu
            cpu->regs[rd] = (cpu->regs[rs1] < imm) ? 1 : 0;
            break;
        case 0x4: // xori
            cpu->regs[rd] = cpu->regs[rs1] ^ imm;
            break;
        case 0x5:
            switch (funct7 >> 1) {
            case 0x00: // srli
                cpu->regs[rd] = cpu->regs[rs1] >> shamt;
                break;
            case 0x10: // srai
                cpu->regs[rd] = ((int64_t)cpu->regs[rs1]) >> shamt;
                break;
            default:
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            break;
        case 0x6: // ori
            cpu->regs[rd] = cpu->regs[rs1] | imm;
            break;
        case 0x7: // andi
            cpu->regs[rd] = cpu->regs[rs1] & imm;
            break;
        default:;
        }
        break;
    case 0x17: // auipc
        imm = (int64_t)(int32_t)(inst & 0xfffff000);
        cpu->regs[rd] = cpu->pc + imm;
        break;
    case 0x1b:
        imm = ((int64_t)(int32_t)inst) >> 20;
        // imm[5] != 0 is reserved
        shamt = imm & 0x1f;
        switch (funct3) {
        case 0x0: // addiw
            cpu->regs[rd] = (int64_t)(int32_t)(cpu->regs[rs1] + imm);
            break;
        case 0x1: // slliw
            cpu->regs[rd] = (int64_t)(int32_t)(cpu->regs[rs1] << shamt);
            break;
        case 0x5:
            switch (funct7) {
            case 0x0: // srliw
                cpu->regs[rd] = (int64_t)(int32_t)(((uint32_t)cpu->regs[rs1]) >> shamt);
                break;
            case 0x20: // sraiw
                cpu->regs[rd] = (int64_t)(((int32_t)cpu->regs[rs1]) >> shamt);
                break;
            default:
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            break;
        default:
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
        }
        break;
    case 0x23: // store
        imm = (((int64_t)(int32_t)(inst & 0xfe000000)) >> 20) | ((inst >> 7) & 0x1f);
        addr = cpu->regs[rs1] + imm;
        if (funct3 > 3)
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
        exc = cpuStore(cpu, addr, 1 << funct3, cpu->regs[rs2]);
        if (exc.cause != EXC_NONE)
            return exc;
        break;
    case 0x2f:; // atomic
        uint8_t funct5 = funct7 >> 2;
        switch (funct5) {
        case 0x0:
        case 0x1:
        case 0x2:
        case 0x3:
        case 0x4:
        case 0x8:
        case 0xc:
        case 0x10:
        case 0x14:
        case 0x18:
        case 0x1c:
            break;
        default:
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
        }

        uint8_t size;
        if (funct3 == 2)
            size = 4;
        else if (funct3 == 3)
            size = 8;
        else
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};

        addr = cpu->regs[rs1];

        if (((addr & (size - 1)) != 0) && (funct5 != 0x2)) {
            return (Exception_t){EXC_STORE_AMO_ADDR_MISALIGNED, addr};
        }

        if (funct5 == 0x2) {
            if (rs2 != 0)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            if ((addr & (size - 1)) != 0)
                return (Exception_t){EXC_LOAD_ADDR_MISALIGNED, addr};
            exc = cpuLoad(&tmp, cpu, addr, size);
            if (exc.cause != EXC_NONE)
                return exc;
            if (size == 4)
                tmp = (int64_t)(int32_t)tmp;
            cpu->reservation.valid = true;
            cpu->reservation.addr = addr;
            cpu->regs[rd] = tmp;
        } else if (funct5 == 0x3) {
            if (cpu->reservation.valid && cpu->reservation.addr == addr) {
                exc = cpuStore(cpu, addr, size, cpu->regs[rs2]);
                if (exc.cause != EXC_NONE)
                    return exc;
                cpu->regs[rd] = 0;
            } else
                cpu->regs[rd] = 1;
            cpu->reservation.valid = false;
        } else {
            uint64_t realAddr;
            exc = virtAddrTranslate(&realAddr, cpu, addr, PTE_WRITE);
            if (exc.cause != EXC_NONE)
                return exc;
            if (busLoad(&tmp, cpu->bus, realAddr, size) != SUCCESS)
                return (Exception_t){EXC_STORE_AMO_ACCESS_FAULT, addr};
            uint64_t src = cpu->regs[rs2];
            if (size == 4) {
                tmp = (int64_t)(int32_t)tmp;
                src = (int64_t)(int32_t)src;
            }
            uint64_t res = 0;
            switch (funct5) {
            case 0x0: // AMOADD
                res = tmp + src;
                break;
            case 0x1: // AMOSWAP
                res = src;
                break;
            case 0x4: // AMOXOR
                res = tmp ^ src;
                break;
            case 0x8: // AMOOR
                res = tmp | src;
                break;
            case 0xc: // AMOAND
                res = tmp & src;
                break;
            case 0x10: // AMOMIN
                res = ((int64_t)tmp < (int64_t)src) ? tmp : src;
                break;
            case 0x14: // AMOMAX
                res = ((int64_t)tmp > (int64_t)src) ? tmp : src;
                break;
            case 0x18: // AMOMINU
                res = (tmp < src) ? tmp : src;
                break;
            case 0x1c: // AMOMAXU
                res = (tmp > src) ? tmp : src;
                break;
            default:; // already checked for illegal instructions
            }

            if (busStore(cpu->bus, realAddr, size, res) != SUCCESS)
                return (Exception_t){EXC_STORE_AMO_ACCESS_FAULT, addr};
            cpu->regs[rd] = tmp;
        }
        break;
    case 0x33:
        shamt = (cpu->regs[rs2] & 0x3f);
        switch (funct7) {
        case 0x0:
            switch (funct3) {
            case 0x0: // add
                cpu->regs[rd] = cpu->regs[rs1] + cpu->regs[rs2];
                break;
            case 0x1: // sll
                cpu->regs[rd] = cpu->regs[rs1] << shamt;
                break;
            case 0x2: // slt
                cpu->regs[rd] = ((int64_t)cpu->regs[rs1] < (int64_t)cpu->regs[rs2]) ? 1 : 0;
                break;
            case 0x3: // sltu
                cpu->regs[rd] = (cpu->regs[rs1] < cpu->regs[rs2]) ? 1 : 0;
                break;
            case 0x4: // xor
                cpu->regs[rd] = cpu->regs[rs1] ^ cpu->regs[rs2];
                break;
            case 0x5: // srl
                cpu->regs[rd] = cpu->regs[rs1] >> shamt;
                break;
            case 0x6: // or
                cpu->regs[rd] = cpu->regs[rs1] | cpu->regs[rs2];
                break;
            case 0x7: // and
                cpu->regs[rd] = cpu->regs[rs1] & cpu->regs[rs2];
                break;
            default:;
            }
            break;
        case 0x1:
            switch (funct3) {
            case 0x0: // mul
                cpu->regs[rd] = cpu->regs[rs1] * cpu->regs[rs2];
                break;
            case 0x1: // mulh
                cpu->regs[rd] = (((__int128_t)(int64_t)cpu->regs[rs1]) *
                                 ((__int128_t)(int64_t)cpu->regs[rs2])) >>
                                64;
                break;
            case 0x2: // mulhsu
                cpu->regs[rd] =
                    (((__int128_t)(int64_t)cpu->regs[rs1]) * ((__uint128_t)cpu->regs[rs2])) >> 64;
                break;
            case 0x3: // mulhu
                cpu->regs[rd] =
                    (((__uint128_t)cpu->regs[rs1]) * ((__uint128_t)cpu->regs[rs2])) >> 64;
                break;
            case 0x4: // div
                if (cpu->regs[rs2] == 0)
                    cpu->regs[rd] = -1;
                else if ((int64_t)cpu->regs[rs1] == INT64_MIN && (int64_t)cpu->regs[rs2] == -1)
                    cpu->regs[rd] = INT64_MIN;
                else
                    cpu->regs[rd] = ((int64_t)cpu->regs[rs1]) / ((int64_t)cpu->regs[rs2]);
                break;
            case 0x5: // divu
                if (cpu->regs[rs2] == 0)
                    cpu->regs[rd] = -1;
                else
                    cpu->regs[rd] = cpu->regs[rs1] / cpu->regs[rs2];
                break;
            case 0x6: // rem
                if (cpu->regs[rs2] == 0)
                    cpu->regs[rd] = cpu->regs[rs1];
                else if ((int64_t)cpu->regs[rs1] == INT64_MIN && (int64_t)cpu->regs[rs2] == -1)
                    cpu->regs[rd] = 0;
                else
                    cpu->regs[rd] = ((int64_t)cpu->regs[rs1]) % ((int64_t)cpu->regs[rs2]);
                break;
            case 0x7: // remu
                if (cpu->regs[rs2] == 0)
                    cpu->regs[rd] = cpu->regs[rs1];
                else
                    cpu->regs[rd] = cpu->regs[rs1] % cpu->regs[rs2];
                break;
            default:
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            break;
        case 0x20:
            switch (funct3) {
            case 0x0: // sub
                cpu->regs[rd] = cpu->regs[rs1] - cpu->regs[rs2];
                break;
            case 0x5: // sra
                cpu->regs[rd] = ((int64_t)cpu->regs[rs1]) >> shamt;
                break;
            default:
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            break;
        default:
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
        }
        break;
    case 0x37: // lui
        cpu->regs[rd] = (int64_t)(int32_t)(inst & 0xfffff000);
        break;
    case 0x3b:
        shamt = cpu->regs[rs2] & 0x1f;
        switch (funct7) {
        case 0x0:
            switch (funct3) {
            case 0x0: // addw
                cpu->regs[rd] = (int64_t)(int32_t)(cpu->regs[rs1] + cpu->regs[rs2]);
                break;
            case 0x1: // sllw
                cpu->regs[rd] = (int32_t)(((uint32_t)cpu->regs[rs1]) << shamt);
                break;
            case 0x5: // srlw
                cpu->regs[rd] = (int32_t)(((uint32_t)cpu->regs[rs1]) >> shamt);
                break;
            default:
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            break;
        case 0x1:
            switch (funct3) {
            case 0x0: // mulw
                cpu->regs[rd] = (int64_t)(int32_t)(uint32_t)(cpu->regs[rs1] * cpu->regs[rs2]);
                break;
            case 0x4: // divw
                if ((uint32_t)cpu->regs[rs2] == 0)
                    cpu->regs[rd] = -1;
                else if ((int32_t)cpu->regs[rs1] == INT32_MIN && (int32_t)cpu->regs[rs2] == -1)
                    cpu->regs[rd] = (int64_t)INT32_MIN;
                else
                    cpu->regs[rd] =
                        (int64_t)(((int32_t)cpu->regs[rs1]) / ((int32_t)cpu->regs[rs2]));
                break;
            case 0x5: // divuw
                if ((uint32_t)cpu->regs[rs2] == 0)
                    cpu->regs[rd] = -1;
                else
                    cpu->regs[rd] =
                        (int64_t)(int32_t)(((uint32_t)cpu->regs[rs1]) / ((uint32_t)cpu->regs[rs2]));
                break;
            case 0x6: // remw
                if ((uint32_t)cpu->regs[rs2] == 0)
                    cpu->regs[rd] = (int64_t)(int32_t)cpu->regs[rs1];
                else if ((int32_t)cpu->regs[rs1] == INT32_MIN && (int32_t)cpu->regs[rs2] == -1)
                    cpu->regs[rd] = 0;
                else
                    cpu->regs[rd] =
                        (int64_t)(((int32_t)cpu->regs[rs1]) % ((int32_t)cpu->regs[rs2]));
                break;
            case 0x7: // remuw
                if ((uint32_t)cpu->regs[rs2] == 0)
                    cpu->regs[rd] = (int64_t)(int32_t)cpu->regs[rs1];
                else
                    cpu->regs[rd] =
                        (int64_t)(int32_t)(((uint32_t)cpu->regs[rs1]) % ((uint32_t)cpu->regs[rs2]));
                break;
            default:
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            break;
        case 0x20:
            switch (funct3) {
            case 0x0: // subw
                cpu->regs[rd] = (int32_t)(cpu->regs[rs1] - cpu->regs[rs2]);
                break;
            case 0x5: // sraw
                cpu->regs[rd] = ((int32_t)cpu->regs[rs1]) >> ((int8_t)shamt);
                break;
            default:
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            break;
        default:
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
        }
        break;
    case 0x63:
        if (funct3 == 0x2 || funct3 == 0x3)
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};

        imm = (((int64_t)(int32_t)(inst & 0x80000000)) >> 19) | ((inst & 0x80) << 4) |
              ((inst >> 20) & 0x7e0) | ((inst >> 7) & 0x1e);

        bool takeBranch = false;

        switch (funct3) {
        case 0x0: // beq
            takeBranch = cpu->regs[rs1] == cpu->regs[rs2];
            break;
        case 0x1: // bne
            takeBranch = cpu->regs[rs1] != cpu->regs[rs2];
            break;
        case 0x4: // blt
            takeBranch = (int64_t)cpu->regs[rs1] < (int64_t)cpu->regs[rs2];
            break;
        case 0x5: // bge
            takeBranch = (int64_t)cpu->regs[rs1] >= (int64_t)cpu->regs[rs2];
            break;
        case 0x6: // bltu
            takeBranch = cpu->regs[rs1] < cpu->regs[rs2];
            break;
        case 0x7: // bgeu
            takeBranch = cpu->regs[rs1] >= cpu->regs[rs2];
            break;
        default:;
        }

        if (takeBranch) {
            if ((imm & 0x3) != 0)
                return (Exception_t){EXC_INST_ADDR_MISALIGNED, cpu->pc + imm};
            cpu->nextPc = cpu->pc + imm;
        }
        break;
    case 0x67: // jalr
        imm = ((int64_t)(int32_t)(inst & 0xfff00000)) >> 20;
        uint64_t dest = (~1) & (cpu->regs[rs1] + imm);
        cpu->regs[rd] = cpu->nextPc;
        cpu->nextPc = dest;
        break;
    case 0x6f: // jal
        imm = (((int64_t)(int32_t)(inst & 0x80000000)) >> 11) | (inst & 0xff000) |
              ((inst >> 9) & 0x800) | ((inst >> 20) & 0x7fe);
        cpu->regs[rd] = cpu->nextPc;
        cpu->nextPc = cpu->pc + imm;
        break;
    case 0x73:
        imm = (inst & 0xfff00000) >> 20;
        switch (funct3) {
        case 0x0:
            if (funct7 == 0x09 && rd == 0) { // sfence.vma
                if (cpu->csr.currentPrivilege == PRIV_USER)
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
                if ((cpu->csr.currentPrivilege == PRIV_SUPER) && (cpu->csr.mstatus & MSTATUS_TVM))
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
                break; // no-op for now
            }
            if (rd != 0 || rs1 != 0)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            switch (imm) {
            case 0x0: // ecall
                return (Exception_t){(Cause_t)(8 + cpu->csr.currentPrivilege), 0};
            case 0x1: // ebreak
                return (Exception_t){EXC_BREAKPOINT, 0};
            case 0x102: // sret
                if (cpu->csr.currentPrivilege == PRIV_USER)
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
                if ((cpu->csr.currentPrivilege == PRIV_SUPER) && (cpu->csr.mstatus & MSTATUS_TSR))
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};

                cpu->csr.currentPrivilege = (cpu->csr.mstatus & MSTATUS_SPP) >> 8;

                if (cpu->csr.mstatus & MSTATUS_SPIE)
                    cpu->csr.mstatus |= MSTATUS_SIE;
                else
                    cpu->csr.mstatus &= ~MSTATUS_SIE;
                cpu->csr.mstatus |= MSTATUS_SPIE;

                cpu->csr.mstatus &= ~MSTATUS_SPP;
                cpu->csr.mstatus &= ~MSTATUS_MPRV;
                cpu->nextPc = cpu->csr.sepc;
                break;
            case 0x105: // wfi
                if ((cpu->csr.currentPrivilege != PRIV_MACHINE) && (cpu->csr.mstatus & MSTATUS_TW))
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
                break;  // no-op for now
            case 0x302: // mret
                if (cpu->csr.currentPrivilege != PRIV_MACHINE)
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
                cpu->csr.currentPrivilege = (cpu->csr.mstatus & MSTATUS_MPP) >> 11;

                if (cpu->csr.mstatus & MSTATUS_MPIE)
                    cpu->csr.mstatus |= MSTATUS_MIE;
                else
                    cpu->csr.mstatus &= ~MSTATUS_MIE;
                cpu->csr.mstatus |= MSTATUS_MPIE;

                cpu->csr.mstatus &= ~MSTATUS_MPP;
                if (cpu->csr.currentPrivilege != PRIV_MACHINE)
                    cpu->csr.mstatus &= ~MSTATUS_MPRV;
                cpu->nextPc = cpu->csr.mepc;
                break;
            default:
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            break;
        case 0x1: // csrrw
            if (rd != 0) {
                if (csrRead(&tmp, &cpu->csr, imm) != SUCCESS)
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            if (csrWrite(&cpu->csr, imm, cpu->regs[rs1]) != SUCCESS)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            if (rd != 0)
                cpu->regs[rd] = tmp;
            break;
        case 0x2: // csrrs
            if (csrRead(&tmp, &cpu->csr, imm) != SUCCESS)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            if (rs1 != 0) {
                if (csrWrite(&cpu->csr, imm, tmp | cpu->regs[rs1]) != SUCCESS)
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            cpu->regs[rd] = tmp;
            break;
        case 0x3: // csrrc
            if (csrRead(&tmp, &cpu->csr, imm) != SUCCESS)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            if (rs1 != 0) {
                if (csrWrite(&cpu->csr, imm, tmp & ~cpu->regs[rs1]) != SUCCESS)
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            cpu->regs[rd] = tmp;
            break;
        case 0x5: // csrrwi
            if (rd != 0) {
                if (csrRead(&tmp, &cpu->csr, imm) != SUCCESS)
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            if (csrWrite(&cpu->csr, imm, rs1) != SUCCESS)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            if (rd != 0)
                cpu->regs[rd] = tmp;
            break;
        case 0x6: // csrrsi
            if (csrRead(&tmp, &cpu->csr, imm) != SUCCESS)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            if (rs1 != 0) {
                if (csrWrite(&cpu->csr, imm, tmp | rs1) != SUCCESS)
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            cpu->regs[rd] = tmp;
            break;
        case 0x7: // csrrci
            if (csrRead(&tmp, &cpu->csr, imm) != SUCCESS)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            if (rs1 != 0) {
                if (csrWrite(&cpu->csr, imm, tmp & ~rs1) != SUCCESS)
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            cpu->regs[rd] = tmp;
            break;
        default:
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
        }
        break;
    default:
        return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
    }
    return (Exception_t){EXC_NONE, 0};
}

static uint32_t cpuConvertToI(uint32_t imm, uint32_t rs1, uint32_t funct3, uint32_t rd,
                              uint32_t opcode) {
    return (imm << 20) | (rs1 << 15) | (funct3 << 12) | (rd << 7) | opcode;
}

static uint32_t cpuConvertToR(uint32_t funct7, uint32_t rs2, uint32_t rs1, uint32_t funct3,
                              uint32_t rd, uint32_t opcode) {
    return (funct7 << 25) | (rs2 << 20) | (rs1 << 15) | (funct3 << 12) | (rd << 7) | opcode;
}

static uint32_t cpuConvertToS(uint32_t imm, uint32_t rs2, uint32_t rs1, uint32_t funct3,
                              uint32_t opcode) {
    return ((imm >> 5) << 25) | (rs2 << 20) | (rs1 << 15) | (funct3 << 12) | ((imm & 0x1f) << 7) |
           opcode;
}

static uint32_t cpuConvertToB(uint32_t imm, uint32_t rs2, uint32_t rs1, uint32_t funct3,
                              uint32_t opcode) {
    return ((imm >> 12) << 31) | (((imm >> 5) & 0x3f) << 25) | (rs2 << 20) | (rs1 << 15) |
           (funct3 << 12) | (((imm >> 1) & 0xf) << 8) | (((imm >> 11) & 0x1) << 7) | opcode;
}

static uint32_t cpuConvertToU(uint32_t imm, uint32_t rd, uint32_t opcode) {
    return (imm & 0xfffff000) | (rd << 7) | opcode;
}

static uint32_t cpuConvertToJ(uint32_t imm, uint32_t rd, uint32_t opcode) {
    return ((imm >> 20) << 31) | (((imm >> 1) & 0x3ff) << 21) | (((imm >> 11) & 0x1) << 20) |
           (((imm >> 12) & 0xff) << 12) | (rd << 7) | opcode;
}

static Exception_t cpuExpandInstruction(uint32_t *dest, uint32_t inst) {
    uint32_t res;
    uint8_t op = inst & 3;
    uint8_t funct3 = (inst >> 13) & 0x7;
    uint8_t rd, rs1, rs2, shamt;
    uint64_t imm;
    switch (op) {
    case 0x0:
        switch (funct3) {
        case 0: // C.ADDI4SPN
            imm = (((inst >> 11) & 0x3) << 4) | (((inst >> 7) & 0xf) << 6) |
                  (((inst >> 6) & 0x1) << 2) | (((inst >> 5) & 0x1) << 3);
            if (imm == 0)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            rd = 8 + ((inst >> 2) & 0x7);
            rs1 = 2;
            res = cpuConvertToI(imm, rs1, 0, rd, 0x13);
            break;
        case 2: // C.LW
            imm = (((inst >> 10) & 0x7) << 3) | (((inst >> 6) & 0x1) << 2) |
                  (((inst >> 5) & 0x1) << 6);
            rd = 8 + ((inst >> 2) & 0x7);
            rs1 = 8 + ((inst >> 7) & 0x7);
            res = cpuConvertToI(imm, rs1, 2, rd, 0x03);
            break;
        case 3: // C.LD
            imm = (((inst >> 10) & 0x7) << 3) | (((inst >> 5) & 0x3) << 6);
            rd = 8 + ((inst >> 2) & 0x7);
            rs1 = 8 + ((inst >> 7) & 0x7);
            res = cpuConvertToI(imm, rs1, 3, rd, 0x03);
            break;
        case 6: // C.SW
            imm = (((inst >> 10) & 0x7) << 3) | (((inst >> 6) & 0x1) << 2) |
                  (((inst >> 5) & 0x1) << 6);
            rs2 = 8 + ((inst >> 2) & 0x7);
            rs1 = 8 + ((inst >> 7) & 0x7);
            res = cpuConvertToS(imm, rs2, rs1, 2, 0x23);
            break;
        case 7: // C.SD
            imm = (((inst >> 10) & 0x7) << 3) | (((inst >> 5) & 0x3) << 6);
            rs2 = 8 + ((inst >> 2) & 0x7);
            rs1 = 8 + ((inst >> 7) & 0x7);
            res = cpuConvertToS(imm, rs2, rs1, 3, 0x23);
            break;
        default:
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
        }
        break;
    case 0x1:
        switch (funct3) {
        case 0: // C.ADDI or C.NOP
            imm = ((inst >> 2) & 0x1f) | (((inst >> 12) & 0x1) << 5);
            if (imm & (1 << 5))
                imm -= (1 << 6);
            rd = rs1 = ((inst >> 7) & 0x1f);
            res = cpuConvertToI(imm, rs1, 0, rd, 0x13);
            break;
        case 1: // C.ADDIW
            imm = ((inst >> 2) & 0x1f) | (((inst >> 12) & 0x1) << 5);
            if (imm & (1 << 5))
                imm -= (1 << 6);
            rd = rs1 = ((inst >> 7) & 0x1f);
            if (rd == 0)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            res = cpuConvertToI(imm, rs1, 0, rd, 0x1b);
            break;
        case 2: // C.LI
            imm = ((inst >> 2) & 0x1f) | (((inst >> 12) & 0x1) << 5);
            if (imm & (1 << 5))
                imm -= (1 << 6);
            rd = ((inst >> 7) & 0x1f);
            rs1 = 0;
            res = cpuConvertToI(imm, rs1, 0, rd, 0x13);
            break;
        case 3: // C.ADDI16SP or C.LUI
            rd = ((inst >> 7) & 0x1f);
            if (rd == 2) { // C.ADDI16SP
                rs1 = 2;
                imm = (((inst >> 12) & 0x1) << 9) | (((inst >> 6) & 0x1) << 4) |
                      (((inst >> 5) & 0x1) << 6) | (((inst >> 3) & 0x3) << 7) |
                      (((inst >> 2) & 0x1) << 5);
                if (imm == 0)
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
                if (imm & (1 << 9))
                    imm -= (1 << 10);
                res = cpuConvertToI(imm, rs1, 0, rd, 0x13);
            } else { // C.LUI
                imm = (((inst >> 12) & 0x1) << 17) | (((inst >> 2) & 0x1f) << 12);
                if (imm == 0)
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
                if (imm & (1 << 17))
                    imm -= (1 << 18);
                res = cpuConvertToU(imm, rd, 0x37);
            }
            break;
        case 4: // arithmetic
            rd = rs1 = 8 + ((inst >> 7) & 0x7);
            switch ((inst >> 10) & 0x3) {
            case 0: // C.SRLI
                shamt = (((inst >> 12) & 0x1) << 5) | ((inst >> 2) & 0x1f);
                res = cpuConvertToI(shamt, rs1, 5, rd, 0x13);
                break;
            case 1: // C.SRAI
                shamt = (((inst >> 12) & 0x1) << 5) | ((inst >> 2) & 0x1f);
                res = cpuConvertToI((1 << 10) | shamt, rs1, 5, rd, 0x13);
                break;
            case 2: // C.ANDI
                imm = ((inst >> 2) & 0x1f) | (((inst >> 12) & 0x1) << 5);
                if (imm & (1 << 5))
                    imm -= (1 << 6);
                res = cpuConvertToI(imm, rs1, 7, rd, 0x13);
                break;
            case 3:
                rs2 = 8 + ((inst >> 2) & 0x7);
                switch ((inst >> 5) & 0x3) {
                case 0:
                    if (inst & (1 << 12)) // C.SUBW
                        res = cpuConvertToR(0x20, rs2, rs1, 0, rd, 0x3b);
                    else // C.SUB
                        res = cpuConvertToR(0x20, rs2, rs1, 0, rd, 0x33);
                    break;
                case 1:
                    if (inst & (1 << 12)) // C.ADDW
                        res = cpuConvertToR(0, rs2, rs1, 0, rd, 0x3b);
                    else // C.XOR
                        res = cpuConvertToR(0, rs2, rs1, 4, rd, 0x33);
                    break;
                case 2: // C.OR
                    if (inst & (1 << 12))
                        return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
                    res = cpuConvertToR(0, rs2, rs1, 6, rd, 0x33);
                    break;
                case 3: // C.AND
                    if (inst & (1 << 12))
                        return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
                    res = cpuConvertToR(0, rs2, rs1, 7, rd, 0x33);
                    break;
                default:
                    return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
                }
                break;
            default:
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            }
            break;
        case 5: // C.J
            rd = 0;
            imm = (((inst >> 12) & 0x1) << 11) | (((inst >> 11) & 0x1) << 4) |
                  (((inst >> 9) & 0x3) << 8) | (((inst >> 8) & 0x1) << 10) |
                  (((inst >> 7) & 0x1) << 6) | (((inst >> 6) & 0x1) << 7) |
                  (((inst >> 3) & 0x7) << 1) | (((inst >> 2) & 0x1) << 5);
            if (imm & (1 << 11))
                imm -= (1 << 12);
            res = cpuConvertToJ(imm, rd, 0x6f);
            break;
        case 6: // C.BEQZ
            rs1 = 8 + ((inst >> 7) & 0x7);
            rs2 = 0;
            imm = (((inst >> 12) & 0x1) << 8) | (((inst >> 10) & 0x3) << 3) |
                  (((inst >> 5) & 0x3) << 6) | (((inst >> 3) & 0x3) << 1) |
                  (((inst >> 2) & 0x1) << 5);
            if (imm & (1 << 8))
                imm -= (1 << 9);
            res = cpuConvertToB(imm, rs2, rs1, 0, 0x63);
            break;
        case 7: // C.BNEZ
            rs1 = 8 + ((inst >> 7) & 0x7);
            rs2 = 0;
            imm = (((inst >> 12) & 0x1) << 8) | (((inst >> 10) & 0x3) << 3) |
                  (((inst >> 5) & 0x3) << 6) | (((inst >> 3) & 0x3) << 1) |
                  (((inst >> 2) & 0x1) << 5);
            if (imm & (1 << 8))
                imm -= (1 << 9);
            res = cpuConvertToB(imm, rs2, rs1, 1, 0x63);
            break;
        default:
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
        }
        break;
    case 0x2:
        switch (funct3) {
        case 0: // C.SLLI
            rd = rs1 = ((inst >> 7) & 0x1f);
            shamt = (((inst >> 12) & 0x1) << 5) | ((inst >> 2) & 0x1f);
            res = cpuConvertToI(shamt, rs1, 1, rd, 0x13);
            break;
        case 2: // C.LWSP
            rd = ((inst >> 7) & 0x1f);
            if (rd == 0)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            rs1 = 2;
            imm = (((inst >> 12) & 0x1) << 5) | (((inst >> 4) & 0x7) << 2) |
                  (((inst >> 2) & 0x3) << 6);
            res = cpuConvertToI(imm, rs1, 2, rd, 0x3);
            break;
        case 3: // C.LDSP
            rd = ((inst >> 7) & 0x1f);
            if (rd == 0)
                return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
            rs1 = 2;
            imm = (((inst >> 12) & 0x1) << 5) | (((inst >> 5) & 0x3) << 3) |
                  (((inst >> 2) & 0x7) << 6);
            res = cpuConvertToI(imm, rs1, 3, rd, 0x3);
            break;
        case 4:
            rd = rs1 = ((inst >> 7) & 0x1f);
            rs2 = ((inst >> 2) & 0x1f);
            if (inst & (1 << 12)) {
                if (rs2 != 0) { // C.ADD
                    res = cpuConvertToR(0, rs2, rs1, 0, rd, 0x33);
                } else {
                    if (rs1 == 0) { // C.EBREAK
                        res = 0x00100073;
                    } else { // C.JALR
                        res = cpuConvertToI(0, rs1, 0, 1, 0x67);
                    }
                }
            } else {
                if (rs2 != 0) { // C.MV
                    res = cpuConvertToR(0, rs2, 0, 0, rd, 0x33);
                } else { // C.JR
                    if (rs1 == 0)
                        return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
                    res = cpuConvertToI(0, rs1, 0, 0, 0x67);
                }
            }
            break;
        case 6: // C.SWSP
            rs2 = ((inst >> 2) & 0x1f);
            rs1 = 2;
            imm = (((inst >> 9) & 0xf) << 2) | (((inst >> 7) & 0x3) << 6);
            res = cpuConvertToS(imm, rs2, rs1, 2, 0x23);
            break;
        case 7: // C.SDSP
            rs2 = ((inst >> 2) & 0x1f);
            rs1 = 2;
            imm = (((inst >> 10) & 0x7) << 3) | (((inst >> 7) & 0x7) << 6);
            res = cpuConvertToS(imm, rs2, rs1, 3, 0x23);
            break;
        default:
            return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
        }
        break;
    default:
        return (Exception_t){EXC_ILLEGAL_INSTRUCTION, inst};
    }
    *dest = res;
    return (Exception_t){EXC_NONE, 0};
}

void cpuStep(Cpu_t *cpu) {
    uint32_t inst;
    Exception_t exc = cpuFetch(&inst, cpu);
    if (exc.cause != EXC_NONE) {
        trapEnter(cpu, exc);
        return;
    }
    cpu->nextPc = cpu->pc + (((inst & 3) == 3) ? 4 : 2);
    if ((inst & 3) != 3) {
        exc = cpuExpandInstruction(&inst, inst);
        if (exc.cause != EXC_NONE) {
            trapEnter(cpu, exc);
            return;
        }
    }
    exc = cpuExecute(cpu, inst);
    if (exc.cause != EXC_NONE) {
        trapEnter(cpu, exc);
        return;
    }
    cpu->pc = cpu->nextPc;
    cpu->csr.minstret++;
    cpu->csr.mcycle++;
}

void cpuFree(Cpu_t *cpu) { busFree(cpu->bus); }
