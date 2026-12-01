#include <stdint.h>

typedef struct {
    uint32_t pc;
    uint32_t ALU_flags;
    uint32_t r0;
    uint32_t r1;
    uint32_t r2;
    uint32_t r3;
    uint32_t r4;
    uint32_t r5;
    uint32_t r6;
    uint32_t r7;
    uint32_t r8;
    uint32_t r9;
    uint32_t r10;
    uint8_t ram[2097151];
} CPU;


void step(CPU cpu);
void run();