#include "cpu.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define DBG if (0)

/* Memory map (see docs/zalozenia.md):
 *   0x00000 - 0x0FFFF  program   (writable - enables self-modifying code)
 *   0x10000 - 0x1FFFF  RAM
 *   0x20000 - 0x2FFFF  VRAM (framebuffer, 8-bit VGA palette indexed pixels)
 *
 * All multi byte operands are big endian (MSB first).
 */
static uint8_t *mmu(CPU *cpu, uint32_t addr) {
    if (addr < 0x10000)
        return &cpu->program[addr];
    if (addr < 0x20000)
        return &cpu->ram[addr - 0x10000];
    if (addr < 0x30000)
        return &cpu->vram[addr - 0x20000];
    fprintf(stderr, "Illegal memory access at 0x%X\n", addr);
    exit(1);
}

uint32_t fetch_32(CPU *cpu, uint32_t addr) {
    uint8_t *src = mmu(cpu, addr);
    return src[0] << 24 | src[1] << 16 | src[2] << 8 | src[3];
}

uint16_t fetch_16(CPU *cpu, uint32_t addr) {
    uint8_t *src = mmu(cpu, addr);
    return src[0] << 8 | src[1];
}

uint8_t fetch(CPU *cpu, uint32_t addr) {
    return mmu(cpu, addr)[0];
}

void write_32(CPU *cpu, uint32_t addr, uint32_t val) {
    uint8_t *dst = mmu(cpu, addr);
    dst[0] = (val >> 24) & 0xFF;
    dst[1] = (val >> 16) & 0xFF;
    dst[2] = (val >> 8) & 0xFF;
    dst[3] = val & 0xFF;
}

void write_16(CPU *cpu, uint32_t addr, uint16_t val) {
    uint8_t *dst = mmu(cpu, addr);
    dst[0] = (val >> 8) & 0xFF;
    dst[1] = val & 0xFF;
}

void write(CPU *cpu, uint32_t addr, uint8_t val) {
    mmu(cpu, addr)[0] = val;
}

void tick(CPU *cpu, int ticks) {
    cpu->pc += ticks;
}

/* ALU_flags bits: 0 = Z, 1 = N, 2 = C, 3 = V.
 * Computes flags for `dst op src` (op = ADD when is_sub is 0, SUB otherwise).
 * `eight` selects 8 bit width (N = bit 7, carry/borrow out of bit 7, etc),
 * otherwise the 32 bit width is used. Flags are fully overwritten. */
static void alu_flags(CPU *cpu, uint32_t dst, uint32_t src, int is_sub, int eight) {
    const uint32_t mask = eight ? 0xFFu : 0xFFFFFFFFu;
    const uint32_t sign = eight ? 0x80u : 0x80000000u;
    dst &= mask;
    src &= mask;
    uint64_t wide = is_sub ? (uint64_t)dst - (uint64_t)src : (uint64_t)dst + (uint64_t)src;
    uint32_t res = (uint32_t)wide & mask;
    uint8_t flags = 0;
    if (res == 0)
        flags |= 0x1; /* Z */
    if (res & sign)
        flags |= 0x2; /* N */
    if ((wide >> (eight ? 8 : 32)) & 1)
        flags |= 0x4; /* C: carry out of ADD / borrow out of SUB */
    uint32_t ovf = is_sub ? ((dst ^ src) & (dst ^ res)) : ((dst ^ res) & (src ^ res));
    if (ovf & sign)
        flags |= 0x8; /* V: signed overflow */
    cpu->ALU_flags = flags;
}

int step(CPU *cpu) {
    DBG printf("[DBG] 0x%X: ", cpu->pc);
    switch (fetch(cpu, cpu->pc)) {
        case 0x00: {
            DBG printf("NOP\n");
            tick(cpu, 1);
            break;
        }
        case 0x01: { /* MOV $imm32, [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("MOV $0x%X, 0x%X\n", src, dst);
            write_32(cpu, dst, src);
            break;
        }
        case 0x02: { /* MOV [addr32], [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("MOV 0x%X, 0x%X\n", src, dst);
            write_32(cpu, dst, fetch_32(cpu, src));
            break;
        }
        case 0x03: { /* MOV rA, [addr32] */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("MOV r%d, 0x%X\n", reg1, dst);
            write_32(cpu, dst, cpu->registers[reg1]);
            break;
        }
        case 0x04: { /* MOV [addr32], rA */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("MOV 0x%X, r%d\n", src, reg1);
            cpu->registers[reg1] = fetch_32(cpu, src);
            break;
        }
        case 0x05: { /* MOV rA, rB (rB = rA) */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint8_t dst = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("MOV r%d, r%d\n", src, dst);
            cpu->registers[dst] = cpu->registers[src];
            break;
        }
        case 0x06: { /* MOV8 $imm8, [addr32] */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc);
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("MOV8 $0x%X, 0x%X\n", src, dst);
            write(cpu, dst, src);
            break;
        }
        case 0x07: { /* MOV8 [addr32], [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("MOV8 0x%X, 0x%X\n", src, dst);
            write(cpu, dst, fetch(cpu, src));
            break;
        }
        case 0x08: { /* MOV8 rA, [addr32] - writes low byte of the register */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("MOV8 r%d, 0x%X\n", reg1, dst);
            write(cpu, dst, cpu->registers[reg1] & 0xFF);
            break;
        }
        case 0x09: { /* MOV8 [addr32], rA - zero extends into the register */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("MOV8 0x%X, r%d\n", src, reg1);
            cpu->registers[reg1] = fetch(cpu, src);
            break;
        }
        case 0x0A: { /* MOV8 rA, rB (rB = rA & 0xFF) */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint8_t dst = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("MOV8 r%d, r%d\n", src, dst);
            cpu->registers[dst] = cpu->registers[src] & 0xFF;
            break;
        }
        case 0x10: { /* JMP addr32 */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            DBG printf("JMP 0x%X\n", src);
            cpu->pc = src;
            break;
        }
        case 0x11: { /* JNZ addr32 - jump when the zero flag is NOT set */
            tick(cpu, 1);
            uint32_t target = fetch_32(cpu, cpu->pc);
            DBG printf("JNZ 0x%X\n", target);
            if (!(cpu->ALU_flags & 1)) {
                cpu->pc = target;
                break;
            }
            tick(cpu, 4);
            break;
        }
        case 0x30: { /* ADD $imm32, [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("ADD $0x%X, 0x%X\n", src, dst);
            uint32_t value = fetch_32(cpu, dst);
            alu_flags(cpu, value, src, 0, 0);
            write_32(cpu, dst, value + src);
            break;
        }
        case 0x31: { /* ADD [addr32], [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("ADD 0x%X, 0x%X\n", src, dst);
            uint32_t value = fetch_32(cpu, dst);
            uint32_t add = fetch_32(cpu, src);
            alu_flags(cpu, value, add, 0, 0);
            write_32(cpu, dst, value + add);
            break;
        }
        case 0x32: { /* ADD rA, [addr32] */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("ADD r%d, 0x%X\n", reg1, dst);
            uint32_t value = fetch_32(cpu, dst);
            alu_flags(cpu, value, cpu->registers[reg1], 0, 0);
            write_32(cpu, dst, value + cpu->registers[reg1]);
            break;
        }
        case 0x33: { /* ADD [addr32], rA */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("ADD 0x%X, r%d\n", src, reg1);
            uint32_t value = cpu->registers[reg1];
            uint32_t add = fetch_32(cpu, src);
            alu_flags(cpu, value, add, 0, 0);
            cpu->registers[reg1] = value + add;
            break;
        }
        case 0x34: { /* ADD rA, rB (rB += rA) */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint8_t dst = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("ADD r%d, r%d\n", src, dst);
            uint32_t value = cpu->registers[dst];
            alu_flags(cpu, value, cpu->registers[src], 0, 0);
            cpu->registers[dst] = value + cpu->registers[src];
            break;
        }
        case 0x35: { /* ADD8 $imm8, [addr32] */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc);
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("ADD8 $0x%X, 0x%X\n", src, dst);
            uint8_t value = fetch(cpu, dst);
            alu_flags(cpu, value, src, 0, 1);
            write(cpu, dst, (uint8_t)(value + src));
            break;
        }
        case 0x36: { /* ADD8 [addr32], [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("ADD8 0x%X, 0x%X\n", src, dst);
            uint8_t value = fetch(cpu, dst);
            uint8_t add = fetch(cpu, src);
            alu_flags(cpu, value, add, 0, 1);
            write(cpu, dst, (uint8_t)(value + add));
            break;
        }
        case 0x37: { /* ADD8 rA, [addr32] */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("ADD8 r%d, 0x%X\n", reg1, dst);
            uint8_t value = fetch(cpu, dst);
            alu_flags(cpu, value, cpu->registers[reg1], 0, 1);
            write(cpu, dst, (uint8_t)(value + cpu->registers[reg1]));
            break;
        }
        case 0x38: { /* ADD8 [addr32], rA - rA = (rA & 0xFF) + byte */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("ADD8 0x%X, r%d\n", src, reg1);
            uint8_t value = cpu->registers[reg1] & 0xFF;
            uint8_t add = fetch(cpu, src);
            alu_flags(cpu, value, add, 0, 1);
            cpu->registers[reg1] = (uint8_t)(value + add);
            break;
        }
        case 0x39: { /* ADD8 rA, rB (rB = (rB + rA) & 0xFF) */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint8_t dst = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("ADD8 r%d, r%d\n", src, dst);
            uint8_t value = cpu->registers[dst] & 0xFF;
            alu_flags(cpu, value, cpu->registers[src], 0, 1);
            cpu->registers[dst] = (uint8_t)(value + cpu->registers[src]);
            break;
        }
        case 0x40: { /* SUB $imm32, [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("SUB $0x%X, 0x%X\n", src, dst);
            uint32_t value = fetch_32(cpu, dst);
            alu_flags(cpu, value, src, 1, 0);
            write_32(cpu, dst, value - src);
            break;
        }
        case 0x41: { /* SUB [addr32], [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("SUB 0x%X, 0x%X\n", src, dst);
            uint32_t value = fetch_32(cpu, dst);
            uint32_t sub = fetch_32(cpu, src);
            alu_flags(cpu, value, sub, 1, 0);
            write_32(cpu, dst, value - sub);
            break;
        }
        case 0x42: { /* SUB rA, [addr32] */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("SUB r%d, 0x%X\n", reg1, dst);
            uint32_t value = fetch_32(cpu, dst);
            alu_flags(cpu, value, cpu->registers[reg1], 1, 0);
            write_32(cpu, dst, value - cpu->registers[reg1]);
            break;
        }
        case 0x43: { /* SUB [addr32], rA */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("SUB 0x%X, r%d\n", src, reg1);
            uint32_t value = cpu->registers[reg1];
            uint32_t sub = fetch_32(cpu, src);
            alu_flags(cpu, value, sub, 1, 0);
            cpu->registers[reg1] = value - sub;
            break;
        }
        case 0x44: { /* SUB rA, rB (rB -= rA) */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint8_t dst = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("SUB r%d, r%d\n", src, dst);
            uint32_t value = cpu->registers[dst];
            alu_flags(cpu, value, cpu->registers[src], 1, 0);
            cpu->registers[dst] = value - cpu->registers[src];
            break;
        }
        case 0x45: { /* SUB8 $imm8, [addr32] */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc);
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("SUB8 $0x%X, 0x%X\n", src, dst);
            uint8_t value = fetch(cpu, dst);
            alu_flags(cpu, value, src, 1, 1);
            write(cpu, dst, (uint8_t)(value - src));
            break;
        }
        case 0x46: { /* SUB8 [addr32], [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("SUB8 0x%X, 0x%X\n", src, dst);
            uint8_t value = fetch(cpu, dst);
            uint8_t sub = fetch(cpu, src);
            alu_flags(cpu, value, sub, 1, 1);
            write(cpu, dst, (uint8_t)(value - sub));
            break;
        }
        case 0x47: { /* SUB8 rA, [addr32] */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("SUB8 r%d, 0x%X\n", reg1, dst);
            uint8_t value = fetch(cpu, dst);
            alu_flags(cpu, value, cpu->registers[reg1], 1, 1);
            write(cpu, dst, (uint8_t)(value - cpu->registers[reg1]));
            break;
        }
        case 0x48: { /* SUB8 [addr32], rA - rA = (rA & 0xFF) - byte */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("SUB8 0x%X, r%d\n", src, reg1);
            uint8_t value = cpu->registers[reg1] & 0xFF;
            uint8_t sub = fetch(cpu, src);
            alu_flags(cpu, value, sub, 1, 1);
            cpu->registers[reg1] = (uint8_t)(value - sub);
            break;
        }
        case 0x49: { /* SUB8 rA, rB (rB = (rB - rA) & 0xFF) */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint8_t dst = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("SUB8 r%d, r%d\n", src, dst);
            uint8_t value = cpu->registers[dst] & 0xFF;
            alu_flags(cpu, value, cpu->registers[src], 1, 1);
            cpu->registers[dst] = (uint8_t)(value - cpu->registers[src]);
            break;
        }
        case 0xE0: { /* INT - blit the framebuffer to the screen */
            DBG printf("INT\n");
            tick(cpu, 1);
            return 2;
        }
        case 0xF0: { /* HALT */
            DBG printf("HALT\n");
            return 1;
        }
        default: {
            printf("Opcode: 0x%X not yet implemented, aborting\n", fetch(cpu, cpu->pc));
            exit(1);
        }
    }
    return 0;
}

void init(CPU *cpu) {
    cpu->pc = 0;
    cpu->ALU_flags = 0;
    memset(cpu->program, 0x00, sizeof(cpu->program));
    memset(cpu->ram, 0x00, sizeof(cpu->ram));
    memset(cpu->vram, 0x00, sizeof(cpu->vram));
    memset(cpu->registers, 0x00, sizeof(cpu->registers));
}

// Run until HALT is executed (INT pauses this loop via its caller, run keeps going)
void run(CPU *cpu) {
    while (step(cpu) != 1);
}
