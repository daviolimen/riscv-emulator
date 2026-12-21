#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu.h"
#include "elf.h"

int main(int argc, char **argv) {
    if (argc != 2) {
        puts("Usage: rvemu <filename>");
        return -1;
    }

    FILE *file = fopen(argv[1], "rb");
    if (file == NULL) {
        perror("Error opening file");
        return -1;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        perror("Error on fseek");
        return -1;
    }

    long size = ftell(file);

    if (size == -1) {
        perror("Error on ftell");
        return -1;
    }

    if (fseek(file, 0, SEEK_SET) != 0) {
        perror("Error on fseek");
        return -1;
    }

    uint8_t *buf = (uint8_t *)malloc(size);
    if (buf == NULL) {
        perror("Error on malloc");
        return -1;
    }

    if (fread(buf, 1, size, file) != (size_t)size) {
        perror("Error on fread");
        return -1;
    }
    fclose(file);

    bus_t bus;
    Status_t st = busInit(&bus);

    cpu_t cpu;
    st = cpuInit(&cpu, &bus);
    if (st != SUCCESS) {
        return st;
    }

    st = elfLoad(cpu.bus, buf, size, &cpu.pc);
    if (st != SUCCESS)
        return st;
    free(buf);

    for (;;) {
        uint32_t inst;
        st = cpuFetch(&inst, &cpu);
        if (st != SUCCESS)
            break;

        cpu.pc += 4;

        st = cpuExecute(&cpu, inst);
        if (st != SUCCESS)
            break;

        // temporary solution for halting
        if (cpu.pc == 0)
            break;
    }

    cpuDumpRegisters(&cpu);
    cpuFree(&cpu);
    return st;
}
