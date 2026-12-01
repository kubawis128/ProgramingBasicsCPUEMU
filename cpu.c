#include "cpu.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define DBG if (1)


uint32_t fetch_32(CPU *cpu, uint32_t addr) {
    uint32_t offset;
    uint8_t *dst;
    switch (addr)
    {
    case 0x0 ... 0xFFFF:
        offset = 0;
        dst = cpu->program;
        break;
    case 0x10000 ... 0x1FFFF:
        offset = 0x10000;
        dst = cpu->ram;
        break;
    case 0x20000 ... 0x2FFFF:
        offset = 0x20000;
        dst = cpu->vram;
        break;
    }
    return dst[addr - offset] << 24 | dst[addr - offset+1] << 16 | dst[addr - offset+2] << 8 | dst[addr - offset + 3];
}

uint16_t fetch_16(CPU *cpu, uint32_t addr) {
    uint32_t offset;
    uint8_t *dst;
    switch (addr)
    {
    case 0x0 ... 0xFFFF:
        offset = 0;
        dst = cpu->program;
        break;
    case 0x10000 ... 0x1FFFF:
        offset = 0x10000;
        dst = cpu->ram;
        break;
    case 0x20000 ... 0x2FFFF:
        offset = 0x20000;
        dst = cpu->vram;
        break;
    }
    return dst[addr - offset] << 8 | dst[addr - offset + 1];
}

uint8_t fetch(CPU *cpu, uint32_t addr) {
    switch (addr)
    {
    case 0x0 ... 0xFFFF:
        return cpu->program[addr];
    case 0x10000 ... 0x1FFFF:
        return cpu->ram[addr - 0x10000];  
    case 0x20000 ... 0x2FFFF:
        return cpu->vram[addr - 0x20000];  
    }
}

void write_32(CPU *cpu, uint32_t addr, uint32_t val) {
    uint32_t offset;
    uint8_t *dst;
    switch (addr)
    {
    case 0x0 ... 0xFFFF:
        offset = 0;
        dst = cpu->program;
        break;
    case 0x10000 ... 0x1FFFF:
        offset = 0x10000;
        dst = cpu->ram;
        break;
    case 0x20000 ... 0x2FFFF:
        offset = 0x20000;
        dst = cpu->vram;
        break;
    }
    dst[addr - offset] = (val >> 24) & 0xFF;
    dst[addr - offset+1] = (val >> 16) & 0xFF;
    dst[addr - offset+2] = (val >> 8) & 0xFF;
    dst[addr - offset+3] = (val) & 0xFF;
}

void write_16(CPU *cpu, uint32_t addr, uint16_t val) {
    uint32_t offset;
    uint8_t *dst;
    switch (addr)
    {
    case 0x0 ... 0xFFFF:
        offset = 0;
        dst = cpu->program;
        break;
    case 0x10000 ... 0x1FFFF:
        offset = 0x10000;
        dst = cpu->ram;
        break;
    case 0x20000 ... 0x2FFFF:
        offset = 0x20000;
        dst = cpu->vram;
        break;
    }
    dst[addr - offset] = (val >> 8) & 0xFF;
    dst[addr - offset + 1] = val & 0xFF;
}

void write(CPU *cpu, uint32_t addr, uint8_t val) {
    uint32_t offset;
    uint8_t *dst;
    switch (addr)
    {
    case 0x0 ... 0xFFFF:
        offset = 0;
        dst = cpu->program;
        break;
    case 0x10000 ... 0x1FFFF:
        offset = 0x10000;
        dst = cpu->ram;
        break;
    case 0x20000 ... 0x2FFFF:
        offset = 0x20000;
        dst = cpu->vram;
        break;
    }
    dst[addr - offset] = val;
}

void tick(CPU *cpu, int ticks) {
    cpu->pc += ticks;
}


int step(CPU *cpu) {
    DBG printf("[DBG] CPU PC: %d\n", cpu->pc);
    switch (fetch(cpu, cpu->pc)) {
        case 0x00:{
            DBG printf("[DBG] NOP\n");
            tick(cpu, 1);
            break;
        }
        case 0x01:{
            DBG printf("[DBG] MOV C->M\n");
            tick(cpu, 1); // Fetch instruction 
            uint32_t src = fetch_32(cpu, cpu->pc);
            DBG printf("[DBG] MOV SRC %X\n", src);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            DBG printf("[DBG] MOV DST %X\n", dst);
            tick(cpu, 4);
            write_32(cpu, dst, src);
            break;
        }
        case 0x02:{
            DBG printf("[DBG] MOV M->M\n");
            tick(cpu, 1); // Fetch instruction 
            uint32_t src = fetch_32(cpu, fetch_32(cpu, cpu->pc));
            DBG printf("[DBG] MOV SRC %X\n", src);
            tick(cpu, 4);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            DBG printf("[DBG] MOV DST %X\n", dst);
            tick(cpu, 4);
            write_32(cpu, dst, src);
            break;
        }
        case 0x03:{
            DBG printf("[DBG] MOV R->M\n");
            tick(cpu, 1); // Fetch instruction 
            uint32_t src = cpu->registers[fetch(cpu, cpu->pc)];
            DBG printf("[DBG] MOV SRC %X\n", src);
            tick(cpu, 1);
            uint32_t dst = fetch_32(cpu, cpu->pc);
            DBG printf("[DBG] MOV DST %X\n", dst);
            tick(cpu, 4);
            write_32(cpu, dst, src);
            break;
        }
        case 0x04:{
            DBG printf("[DBG] MOV M->R\n");
            tick(cpu, 1); // Fetch instruction 
            uint32_t src = fetch_32(cpu,fetch_32(cpu, cpu->pc));
            DBG printf("[DBG] MOV SRC %X\n", src);
            tick(cpu, 4);
            cpu->registers[fetch(cpu, cpu->pc)] = src;
            tick(cpu, 1);
            break;
        }
        case 0x05:{
            DBG printf("[DBG] MOV R->R\n");
            tick(cpu, 1); // Fetch instruction 
            uint32_t src = cpu->registers[fetch(cpu, cpu->pc)];
            DBG printf("[DBG] MOV SRC %X\n", src);
            tick(cpu, 1);
            cpu->registers[fetch(cpu, cpu->pc)] = src;
            tick(cpu, 1);
            break;
        }
        case 0x10:{
            DBG printf("[DBG] JMP absolute\n");
            tick(cpu, 1); // Fetch instruction 
            uint32_t src = fetch_32(cpu, cpu->pc);
            cpu->pc = src;
            break;
        }
        case 0xF0:{
            DBG printf("[DBG] HALT\n");
            return 1;
        }
        default:{
            printf("Opcode: 0x%X not yet implemented, aborting\n", fetch(cpu, cpu->pc));
            exit(1);
        }
    }
    return 0;
}

void init(CPU *cpu) {
    cpu->pc = 0;
    cpu->ALU_flags = 0;
    memset(cpu->program, 0x00, 0xFFFF);
    memset(cpu->ram, 0x00, 0xFFFF);
    memset(cpu->vram, 0x00, 0xFFFF);
    memset(cpu->registers, 0x00, sizeof(cpu->registers));
}

// Run until HALT is executed
void run(CPU *cpu) {
    while(!step(cpu));
}

