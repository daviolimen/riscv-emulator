#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu.h"
#include "elf.h"

int main(int argc, char **argv) {
    if (argc != 2 && argc != 3) {
        puts("Usage: rvemu <filename> [tohost address for test harness]");
        return -1;
    }

    uint64_t tohostAddr = 0x80001000;
    if (argc == 3) {
        tohostAddr = strtoull(argv[2], NULL, 16);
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
        free(buf);
        perror("Error on fread");
        return -1;
    }
    fclose(file);

    Bus_t bus;
    Cpu_t cpu;
    Status_t st = cpuInit(&cpu, &bus);
    if (st != SUCCESS) {
        free(buf);
        return st;
    }

    st = elfLoad(cpu.bus, buf, size, &cpu.pc);
    free(buf);
    if (st != SUCCESS)
        return st;

    int res = -1;

    for (;;) {
        cpuStep(&cpu);
        if (argc == 2)
            continue;
        uint64_t tohost;
        busLoad(&tohost, &bus, tohostAddr, 8);
        if (tohost == 0)
            continue;
        if (tohost == 1) {
            res = 0;
            break;
        }
        break;
    }

    cpuDumpRegisters(&cpu);
    cpuFree(&cpu);
    return res;
}
