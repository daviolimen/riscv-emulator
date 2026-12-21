#include "cpu.h"
#include <stdio.h>
#include <string.h>

Status_t cpuInit(cpu_t *cpu, bus_t *bus) {
    cpu->bus = bus;
    memset(cpu->regs, 0, sizeof(cpu->regs));
    cpu->regs[2] = DRAM_BASE + DRAM_SIZE;
    cpu->pc = DRAM_BASE;
    return busInit(cpu->bus);
}

void cpuDumpRegisters(cpu_t *cpu) {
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

Status_t cpuLoad(uint64_t *dest, cpu_t *cpu, uint64_t addr, uint8_t size) {
    return busLoad(dest, cpu->bus, addr, size);
}

Status_t cpuStore(cpu_t *cpu, uint64_t addr, uint8_t size, uint64_t value) {
    return busStore(cpu->bus, addr, size, value);
}

Status_t cpuFetch(uint32_t *inst, cpu_t *cpu) {
    uint64_t tmp;
    Status_t st = busLoad(&tmp, cpu->bus, cpu->pc, 4);
    if (st != SUCCESS)
        return st;
    *inst = tmp;
    return SUCCESS;
}

Status_t cpuExecute(cpu_t *cpu, uint32_t inst) {
    uint8_t opcode = inst & 0x7f;
    uint8_t rd = (inst >> 7) & 0x1f;
    uint8_t rs1 = (inst >> 15) & 0x1f;
    uint8_t rs2 = (inst >> 20) & 0x1f;
    uint8_t funct3 = (inst >> 12) & 0x07;
    uint8_t funct7 = (inst >> 25) & 0x7f;

    cpu->regs[0] = 0;

    switch (opcode) {
    case 0x03:; // load
        if (funct3 == 0x7)
            return INVALID_INSTRUCTION_ERR;
        uint64_t imm = (int64_t)(((int32_t)inst) >> 20);
        uint64_t addr = cpu->regs[rs1] + imm;
        uint64_t tmp;
        Status_t st;
        st = cpuLoad(&tmp, cpu, addr, 1 << (funct3 & 0x3));
        if (st != SUCCESS)
            return st;
        if (funct3 & 0x4)
            cpu->regs[rd] = tmp;
        else {
            uint64_t mask = 1ULL << (((1 << (funct3 & 0x3)) << 3) - 1);
            cpu->regs[rd] = (tmp ^ mask) - mask;
        }
        return st;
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
                printf("Invalid instruction: opcode %#x funct3 %#x\n", opcode, funct3);
                return INVALID_INSTRUCTION_ERR;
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
        cpu->regs[rd] = cpu->pc + imm - 4;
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
                return INVALID_INSTRUCTION_ERR;
            }
            break;
        default:
            return INVALID_INSTRUCTION_ERR;
        }
        break;
    case 0x23: // store
        imm = (((int64_t)(int32_t)(inst & 0xfe000000)) >> 20) | ((inst >> 7) & 0x1f);
        addr = cpu->regs[rs1] + imm;
        if (funct3 > 3)
            return INVALID_INSTRUCTION_ERR;
        return cpuStore(cpu, addr, 1 << funct3, cpu->regs[rs2]);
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
            default:
                printf("Not implemented yet: opcode %#x funct7 %#x funct3 %#x\n", opcode, funct7,
                       funct3);
                return NOT_IMPLEMENTED_ERR;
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
                printf("Invalid instruction: opcode %#x funct7 %#x funct3 %#x\n", opcode, funct7,
                       funct3);
                return INVALID_INSTRUCTION_ERR;
            }
            break;
        default:
            printf("Invalid instruction: opcode %#x funct7 %#x\n", opcode, funct7);
            return INVALID_INSTRUCTION_ERR;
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
                printf("Invalid instruction: opcode %#x funct7 %#x funct3 %#x\n", opcode, funct7,
                       funct3);
                return INVALID_INSTRUCTION_ERR;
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
                printf("Invalid instruction: opcode %#x funct7 %#x funct3 %#x\n", opcode, funct7,
                       funct3);
                return INVALID_INSTRUCTION_ERR;
            }
            break;
        default:
            printf("Invalid instruction: opcode %#x funct7 %#x\n", opcode, funct7);
            return INVALID_INSTRUCTION_ERR;
        }
        break;
    case 0x63:
        imm = (((int64_t)(int32_t)(inst & 0x80000000)) >> 19) | ((inst & 0x80) << 4) |
              ((inst >> 20) & 0x7e0) | ((inst >> 7) & 0x1e);
        switch (funct3) {
        case 0x0: // beq
            if (cpu->regs[rs1] == cpu->regs[rs2])
                cpu->pc = cpu->pc + imm - 4;
            break;
        case 0x1: // bne
            if (cpu->regs[rs1] != cpu->regs[rs2])
                cpu->pc = cpu->pc + imm - 4;
            break;
        case 0x4: // blt
            if ((int64_t)cpu->regs[rs1] < (int64_t)cpu->regs[rs2])
                cpu->pc = cpu->pc + imm - 4;
            break;
        case 0x5: // bge
            if ((int64_t)cpu->regs[rs1] >= (int64_t)cpu->regs[rs2])
                cpu->pc = cpu->pc + imm - 4;
            break;
        case 0x6: // bltu
            if (cpu->regs[rs1] < cpu->regs[rs2])
                cpu->pc = cpu->pc + imm - 4;
            break;
        case 0x7: // bgeu
            if (cpu->regs[rs1] >= cpu->regs[rs2])
                cpu->pc = cpu->pc + imm - 4;
            break;
        default:
            printf("Invalid instruction: opcode %#x funct3 %#x\n", opcode, funct3);
            return INVALID_INSTRUCTION_ERR;
        }
        break;
    case 0x67: // jalr
        tmp = cpu->pc;
        imm = ((int64_t)(int32_t)(inst & 0xfff00000)) >> 20;
        cpu->pc = (~1) & (cpu->regs[rs1] + imm);
        cpu->regs[rd] = tmp;
        break;
    case 0x6f: // jal
        cpu->regs[rd] = cpu->pc;
        imm = (((int64_t)(int32_t)(inst & 0x80000000)) >> 11) | (inst & 0xff000) |
              ((inst >> 9) & 0x800) | ((inst >> 20) & 0x7fe);
        cpu->pc = cpu->pc + imm - 4;
        break;
    case 0x73: // ecall and ebreak (no-op for now)
        break;
    default:
        printf("Invalid instruction: opcode %#x\n", opcode);
        return INVALID_INSTRUCTION_ERR;
    }
    return SUCCESS;
}

void cpuFree(cpu_t *cpu) { busFree(cpu->bus); }
