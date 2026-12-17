#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint64_t DRAM_SIZE = (uint64_t)(1024 * 1024 * 128);

typedef struct cpu_t {
    uint64_t regs[32];
    uint64_t pc;
    uint8_t *dram;
} cpu_t;

static void cpuInit(cpu_t *cpu, uint8_t *code) {
    memset(cpu->regs, 0, sizeof(cpu->regs));
    cpu->regs[2] = DRAM_SIZE;
    cpu->pc = 0;
    cpu->dram = code;
}

static uint32_t cpuFetch(cpu_t *cpu) {
    return cpu->dram[cpu->pc] | (cpu->dram[cpu->pc + 1] << 8) | (cpu->dram[cpu->pc + 2] << 16) |
           (cpu->dram[cpu->pc + 3] << 24);
}

static void cpuExecute(cpu_t *cpu, uint32_t inst) {
    uint8_t opcode = inst & 0x7f;
    uint8_t rd = (inst >> 7) & 0x1f;
    uint8_t rs1 = (inst >> 15) & 0x1f;
    uint8_t rs2 = (inst >> 20) & 0x1f;

    cpu->regs[0] = 0;

    switch (opcode) {
    case 0x13:;
        uint32_t imm = (inst & 0xfff00000) >> 20;
        cpu->regs[rd] = cpu->regs[rs1] + imm;
        break;
    case 0x33:
        cpu->regs[rd] = cpu->regs[rs1] + cpu->regs[rs2];
        break;
    default:
        printf("Not implemented yet: opcode %x", opcode);
        break;
    }
}

static void cpuDumpRegisters(cpu_t *cpu) {
    char *abi[] = {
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

int main(int argc, char **argv) {
    if (argc != 2) {
        puts("Usage: rvemu <filename>");
        return -1;
    }

    FILE *file = fopen(argv[1], "rb");
    if (file == NULL) {
        perror("Error opening file");
        return 1;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        perror("Error on fseek");
        return 1;
    }

    long size = ftell(file);

    if (fseek(file, 0, SEEK_SET) != 0) {
        perror("Error on fseek");
        return 1;
    }

    uint8_t *code = (uint8_t *)malloc(size);
    if (fread(code, 1, size, file) != (size_t)size) {
        perror("Error on fread");
        return 1;
    }

    cpu_t cpu;
    cpuInit(&cpu, code);

    while (cpu.pc < (uint64_t)size) {
        uint32_t inst = cpuFetch(&cpu);
        cpu.pc += 4;
        cpuExecute(&cpu, inst);
    }

    cpuDumpRegisters(&cpu);
    return 0;
}
