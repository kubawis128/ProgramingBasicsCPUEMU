#pragma once
#include <stdint.h>

typedef struct {
    uint32_t pc;
    // Bits respectively
    // Zero, Negative, Carry, Overflow
    uint8_t ALU_flags;
    // For simplicity r0-15 are mapped 0-15 
    // 0 - Accumulator
    // 1 - Base
    // 2 - Counter
    // 3 - Data
    // 4-14 - General purpose
    // 15 - Stack pointer
    uint32_t registers[16];
    uint8_t program[0x10000]; // 64kb ROM (technicznie można tu zapisywać - self modifying code)
    uint8_t ram[0x10000]; // 64kb of RAM
    uint8_t vram[0x10000]; // 64kb of VRAM - FB (255x255 used)
} CPU;


void init(CPU *cpu);
int step(CPU *cpu);
void run(CPU *cpu);
