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

/* Flags for logical (AND/OR/XOR/NOT) results: Z and N only, C and V cleared. */
static void logic_flags(CPU *cpu, uint32_t res) {
    cpu->ALU_flags = (res == 0 ? 0x1 : 0) | (res & 0x80000000u ? 0x2 : 0);
}

/* Flags for a 64 bit multiply: Z/N from the low half that is stored,
 * C and V set when the product does not fit in 32 bits (overflow). */
static void mul_flags(CPU *cpu, uint64_t res) {
    uint32_t lo = (uint32_t)res;
    uint8_t flags = (lo == 0 ? 0x1 : 0) | (lo & 0x80000000u ? 0x2 : 0);
    if (res >> 32)
        flags |= 0xC; /* C and V: high half of the product is not zero */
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
        case 0x12: { /* JZ addr32 - jump when the zero flag is set */
            tick(cpu, 1);
            uint32_t target = fetch_32(cpu, cpu->pc);
            DBG printf("JZ 0x%X\n", target);
            if (cpu->ALU_flags & 1) {
                cpu->pc = target;
                break;
            }
            tick(cpu, 4);
            break;
        }
        case 0x13: { /* JC addr32 - jump when the carry/borrow flag is set */
            tick(cpu, 1);
            uint32_t target = fetch_32(cpu, cpu->pc);
            DBG printf("JC 0x%X\n", target);
            if (cpu->ALU_flags & 4) {
                cpu->pc = target;
                break;
            }
            tick(cpu, 4);
            break;
        }
        case 0x14: { /* JNC addr32 - jump when the carry/borrow flag is clear */
            tick(cpu, 1);
            uint32_t target = fetch_32(cpu, cpu->pc);
            DBG printf("JNC 0x%X\n", target);
            if (!(cpu->ALU_flags & 4)) {
                cpu->pc = target;
                break;
            }
            tick(cpu, 4);
            break;
        }
        case 0x15: { /* JN addr32 - jump when the negative flag is set */
            tick(cpu, 1);
            uint32_t target = fetch_32(cpu, cpu->pc);
            DBG printf("JN 0x%X\n", target);
            if (cpu->ALU_flags & 2) {
                cpu->pc = target;
                break;
            }
            tick(cpu, 4);
            break;
        }
        case 0x16: { /* JL addr32 - jump when CMP showed signed src < dst (N != V) */
            tick(cpu, 1);
            uint32_t target = fetch_32(cpu, cpu->pc);
            DBG printf("JL 0x%X\n", target);
            if ((cpu->ALU_flags & 0xA) == 0x8 || (cpu->ALU_flags & 0xA) == 0x2) {
                cpu->pc = target;
                break;
            }
            tick(cpu, 4);
            break;
        }
        case 0x17: { /* JGE addr32 - jump when CMP showed signed src >= dst (N == V) */
            tick(cpu, 1);
            uint32_t target = fetch_32(cpu, cpu->pc);
            DBG printf("JGE 0x%X\n", target);
            if ((cpu->ALU_flags & 0xA) == 0x0 || (cpu->ALU_flags & 0xA) == 0xA) {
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
        case 0x50: { /* CMP $imm32, [addr32] - flags for [dst] - imm, no writeback */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("CMP $0x%X, 0x%X\n", src, dst);
            alu_flags(cpu, fetch_32(cpu, dst), src, 1, 0);
            break;
        }
        case 0x51: { /* CMP [addr32], [addr32] - flags for [dst] - [src] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("CMP 0x%X, 0x%X\n", src, dst);
            alu_flags(cpu, fetch_32(cpu, dst), fetch_32(cpu, src), 1, 0);
            break;
        }
        case 0x52: { /* CMP rA, [addr32] - flags for [dst] - rA */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("CMP r%d, 0x%X\n", reg1, dst);
            alu_flags(cpu, fetch_32(cpu, dst), cpu->registers[reg1], 1, 0);
            break;
        }
        case 0x53: { /* CMP [addr32], rA - flags for rA - [src] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("CMP 0x%X, r%d\n", src, reg1);
            alu_flags(cpu, cpu->registers[reg1], fetch_32(cpu, src), 1, 0);
            break;
        }
        case 0x54: { /* CMP rA, rB - flags for rB - rA */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint8_t dst = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("CMP r%d, r%d\n", src, dst);
            alu_flags(cpu, cpu->registers[dst], cpu->registers[src], 1, 0);
            break;
        }
        case 0x60: { /* AND $imm32, [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("AND $0x%X, 0x%X\n", src, dst);
            uint32_t res = fetch_32(cpu, dst) & src;
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x61: { /* AND [addr32], [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("AND 0x%X, 0x%X\n", src, dst);
            uint32_t res = fetch_32(cpu, dst) & fetch_32(cpu, src);
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x62: { /* AND rA, [addr32] - [dst] &= rA */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("AND r%d, 0x%X\n", reg1, dst);
            uint32_t res = fetch_32(cpu, dst) & cpu->registers[reg1];
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x63: { /* AND [addr32], rA - rA &= [src] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("AND 0x%X, r%d\n", src, reg1);
            uint32_t res = cpu->registers[reg1] & fetch_32(cpu, src);
            logic_flags(cpu, res);
            cpu->registers[reg1] = res;
            break;
        }
        case 0x64: { /* AND rA, rB - rB &= rA */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint8_t dst = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("AND r%d, r%d\n", src, dst);
            uint32_t res = cpu->registers[dst] & cpu->registers[src];
            logic_flags(cpu, res);
            cpu->registers[dst] = res;
            break;
        }
        case 0x70: { /* OR $imm32, [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("OR $0x%X, 0x%X\n", src, dst);
            uint32_t res = fetch_32(cpu, dst) | src;
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x71: { /* OR [addr32], [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("OR 0x%X, 0x%X\n", src, dst);
            uint32_t res = fetch_32(cpu, dst) | fetch_32(cpu, src);
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x72: { /* OR rA, [addr32] - [dst] |= rA */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("OR r%d, 0x%X\n", reg1, dst);
            uint32_t res = fetch_32(cpu, dst) | cpu->registers[reg1];
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x73: { /* OR [addr32], rA - rA |= [src] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("OR 0x%X, r%d\n", src, reg1);
            uint32_t res = cpu->registers[reg1] | fetch_32(cpu, src);
            logic_flags(cpu, res);
            cpu->registers[reg1] = res;
            break;
        }
        case 0x74: { /* OR rA, rB - rB |= rA */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint8_t dst = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("OR r%d, r%d\n", src, dst);
            uint32_t res = cpu->registers[dst] | cpu->registers[src];
            logic_flags(cpu, res);
            cpu->registers[dst] = res;
            break;
        }
        case 0x80: { /* XOR $imm32, [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("XOR $0x%X, 0x%X\n", src, dst);
            uint32_t res = fetch_32(cpu, dst) ^ src;
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x81: { /* XOR [addr32], [addr32] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("XOR 0x%X, 0x%X\n", src, dst);
            uint32_t res = fetch_32(cpu, dst) ^ fetch_32(cpu, src);
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x82: { /* XOR rA, [addr32] - [dst] ^= rA */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("XOR r%d, 0x%X\n", reg1, dst);
            uint32_t res = fetch_32(cpu, dst) ^ cpu->registers[reg1];
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x83: { /* XOR [addr32], rA - rA ^= [src] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("XOR 0x%X, r%d\n", src, reg1);
            uint32_t res = cpu->registers[reg1] ^ fetch_32(cpu, src);
            logic_flags(cpu, res);
            cpu->registers[reg1] = res;
            break;
        }
        case 0x84: { /* XOR rA, rB - rB ^= rA */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint8_t dst = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("XOR r%d, r%d\n", src, dst);
            uint32_t res = cpu->registers[dst] ^ cpu->registers[src];
            logic_flags(cpu, res);
            cpu->registers[dst] = res;
            break;
        }
        case 0x90: { /* NOT $imm32, [addr32] - [dst] &= ~imm (AND with complement) */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("NOT $0x%X, 0x%X\n", src, dst);
            uint32_t res = fetch_32(cpu, dst) & ~src;
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x91: { /* NOT [addr32], [addr32] - [dst] &= ~[src] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("NOT 0x%X, 0x%X\n", src, dst);
            uint32_t res = fetch_32(cpu, dst) & ~fetch_32(cpu, src);
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x92: { /* NOT rA, [addr32] - [dst] &= ~rA */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("NOT r%d, 0x%X\n", reg1, dst);
            uint32_t res = fetch_32(cpu, dst) & ~cpu->registers[reg1];
            logic_flags(cpu, res);
            write_32(cpu, dst, res);
            break;
        }
        case 0x93: { /* NOT [addr32], rA - rA &= ~[src] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("NOT 0x%X, r%d\n", src, reg1);
            uint32_t res = cpu->registers[reg1] & ~fetch_32(cpu, src);
            logic_flags(cpu, res);
            cpu->registers[reg1] = res;
            break;
        }
        case 0x94: { /* NOT rA, rB - rB &= ~rA */
            tick(cpu, 1);
            uint8_t src = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint8_t dst = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("NOT r%d, r%d\n", src, dst);
            uint32_t res = cpu->registers[dst] & ~cpu->registers[src];
            logic_flags(cpu, res);
            cpu->registers[dst] = res;
            break;
        }
        case 0xA0: { /* SHL $imm8, [addr32] - logical shift left, C = last bit out */
            tick(cpu, 1);
            uint8_t n = fetch(cpu, cpu->pc) & 0x1F;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("SHL $%d, 0x%X\n", n, dst);
            uint32_t value = fetch_32(cpu, dst);
            uint32_t res = value << n;
            cpu->ALU_flags = (res == 0 ? 0x1 : 0) | (res & 0x80000000u ? 0x2 : 0) |
                             (n && ((value >> (32 - n)) & 1) ? 0x4 : 0);
            write_32(cpu, dst, res);
            break;
        }
        case 0xA1: { /* SHL $imm8, rA */
            tick(cpu, 1);
            uint8_t n = fetch(cpu, cpu->pc) & 0x1F;
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("SHL $%d, r%d\n", n, reg1);
            uint32_t value = cpu->registers[reg1];
            uint32_t res = value << n;
            cpu->ALU_flags = (res == 0 ? 0x1 : 0) | (res & 0x80000000u ? 0x2 : 0) |
                             (n && ((value >> (32 - n)) & 1) ? 0x4 : 0);
            cpu->registers[reg1] = res;
            break;
        }
        case 0xA2: { /* SHR $imm8, [addr32] - logical shift right, C = last bit out */
            tick(cpu, 1);
            uint8_t n = fetch(cpu, cpu->pc) & 0x1F;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("SHR $%d, 0x%X\n", n, dst);
            uint32_t value = fetch_32(cpu, dst);
            uint32_t res = value >> n;
            cpu->ALU_flags = (res == 0 ? 0x1 : 0) | (res & 0x80000000u ? 0x2 : 0) |
                             (n && ((value >> (n - 1)) & 1) ? 0x4 : 0);
            write_32(cpu, dst, res);
            break;
        }
        case 0xA3: { /* SHR $imm8, rA */
            tick(cpu, 1);
            uint8_t n = fetch(cpu, cpu->pc) & 0x1F;
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("SHR $%d, r%d\n", n, reg1);
            uint32_t value = cpu->registers[reg1];
            uint32_t res = value >> n;
            cpu->ALU_flags = (res == 0 ? 0x1 : 0) | (res & 0x80000000u ? 0x2 : 0) |
                             (n && ((value >> (n - 1)) & 1) ? 0x4 : 0);
            cpu->registers[reg1] = res;
            break;
        }
        case 0xB0: { /* MUL $imm32, [addr32] - [dst] *= imm, low 32 bits, flags from 64 bit product */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("MUL $0x%X, 0x%X\n", src, dst);
            uint64_t res = (uint64_t)fetch_32(cpu, dst) * src;
            mul_flags(cpu, res);
            write_32(cpu, dst, (uint32_t)res);
            break;
        }
        case 0xB1: { /* MUL [addr32], [addr32] - [dst] *= [src] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("MUL 0x%X, 0x%X\n", src, dst);
            uint64_t res = (uint64_t)fetch_32(cpu, dst) * fetch_32(cpu, src);
            mul_flags(cpu, res);
            write_32(cpu, dst, (uint32_t)res);
            break;
        }
        case 0xB2: { /* MUL rA, [addr32] - [dst] *= rA */
            tick(cpu, 1);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("MUL r%d, 0x%X\n", reg1, dst);
            uint64_t res = (uint64_t)fetch_32(cpu, dst) * cpu->registers[reg1];
            mul_flags(cpu, res);
            write_32(cpu, dst, (uint32_t)res);
            break;
        }
        case 0xB3: { /* MUL [addr32], rA - rA *= [src] */
            tick(cpu, 1);
            uint32_t src = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            uint8_t reg1 = fetch(cpu, cpu->pc) & 0xF;
            tick(cpu, 1);
            DBG printf("MUL 0x%X, r%d\n", src, reg1);
            uint64_t res = (uint64_t)cpu->registers[reg1] * fetch_32(cpu, src);
            mul_flags(cpu, res);
            cpu->registers[reg1] = (uint32_t)res;
            break;
        }
        case 0xC0: { /* CALL addr32 - push the return address to the stack at r15 and jump.
                      * r15 must be initialized by the program (e.g. MOV $0x20000, 15
                      * is illegal - use a RAM cell and MOV [cell], r15); it grows down. */
            tick(cpu, 1);
            uint32_t target = fetch_32(cpu, cpu->pc);
            tick(cpu, 4);
            DBG printf("CALL 0x%X\n", target);
            uint32_t sp = cpu->registers[15] - 4;
            cpu->registers[15] = sp;
            write_32(cpu, sp, cpu->pc); /* pc already points past the 5 byte CALL */
            cpu->pc = target;
            break;
        }
        case 0xC1: { /* RET - pop the return address the CALL left at [r15] */
            tick(cpu, 1);
            DBG printf("RET\n");
            uint32_t sp = cpu->registers[15];
            cpu->pc = fetch_32(cpu, sp);
            cpu->registers[15] = sp + 4;
            break;
        }
        case 0xE0: { /* INT - blit the framebuffer to the screen */
            DBG printf("INT\n");
            tick(cpu, 1);
            return 2;
        }
        case 0xE1: { /* INT $imm8 - reserved operand, consumed and ignored for now */
            tick(cpu, 1);
            uint8_t num = fetch(cpu, cpu->pc);
            tick(cpu, 1);
            DBG printf("INT 0x%X\n", num);
            (void)num;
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
