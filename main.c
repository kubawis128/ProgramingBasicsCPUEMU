#include <stdio.h>
#include "cpu.h"
#include "debbuger.h"
#include "assembler.h"

#include <string.h>
#include <ctype.h>

void hexdump(void* ptr, size_t size);

int main(int argc, char *argv) {
    printf("Hello World!\n");
    CPU cpu;
    init(&cpu);
    uint8_t smol[256] = {
        // NOP
        0x00,
        // MOV $0xFFFFFFFF, 0x10000
        0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x01, 0x00, 0x00,
        // MOV 0x10000, 0x10010
        0x02, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x10,
        // MOV r4, 0x10020
        0x03, 0x04, 0x00, 0x01, 0x00, 0x20,
        // MOV 0x10020, r5
        0x04, 0x00, 0x01, 0x00, 0x20, 0x05,
        // MOV r5, r6
        0x05, 0x05, 0x06,
        // MOV $0x48656C6C, 0x10030
        0x01, 0x48, 0x65, 0x6C, 0x6C, 0x00, 0x01, 0x00, 0x30,
        // MOV $0x48656C6C, 0x10030
        0x01, 0x6F, 0x20, 0x57, 0x6F, 0x00, 0x01, 0x00, 0x34,
        // MOV $0x726C6421, 0x10030
        0x01, 0x72, 0x6C, 0x64, 0x21, 0x00, 0x01, 0x00, 0x38,
        // HALT
        0xF0
    };
    memcpy(cpu.program, smol, sizeof(smol));
    cpu.registers[4] = 0xCAFEBABE;
    printf("Creted a new CPU\n");
    printf("Ram before\n");
    hexdump(cpu.ram, 64);
    run(&cpu);
    printf("Ram after\n");
    hexdump(cpu.ram, 64);
    printf("Cpu register 5 after 0x%X\n", cpu.registers[5]);
    printf("Cpu register 6 after 0x%X\n", cpu.registers[6]);
    return 0;
}

void hexdump(void* ptr, size_t size) {
    if (ptr == NULL || size == 0) {
        return;
    }
    const unsigned char* data = (const unsigned char*)ptr;
    for (size_t i = 0; i < size; i += 16) {
        printf("%08zx  ", i);
        for (size_t j = 0; j < 16; j++) {
            if (i + j < size) {
                printf("%02x ", data[i + j]);
            } else {
                printf("   ");
            }
            if (j == 7) {
                printf(" ");
            }
        }
        printf(" |");
        for (size_t j = 0; j < 16 && (i + j) < size; j++) {
            unsigned char c = data[i + j];
            printf("%c", isprint(c) ? c : '.');
        }
        printf("|\n");
    }
}