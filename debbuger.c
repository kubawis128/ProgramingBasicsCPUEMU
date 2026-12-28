#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cpu.h>
#include <debbuger.h>

void dump_registers(CPU *cpu)
{
    printf("pc - 0x%08X\n", cpu->cpu);
    for (int i = 0; i < 16; i++)
    {
        printf("r%d - 0x%08X\n", i, cpu->registers[i]);
    }
}

void print_ALU_flags(CPU *cpu)
{
    printf("Zero: %d\n", cpu->ALU_flags & 1);
    printf("Negative: %d\n", (cpu->ALU_flags >> 1) & 1);
    printf("Carry: %d\n", (cpu->ALU_flags >> 2) & 1);
    printf("Overflow: %d\n", (cpu->ALU_flags >> 3) & 1);
}

void debugger_step(DBG *dbg, CPU *cpu)
{
    int res = step(cpu) if (res == 1)
    {
        printf("CPU halted\n");
    }
    else if (res == 2)
    {
        printf("Interrupt (INT)\n");
    }
    dump_registers(cpu);
    print_ALU_flags(cpu);
}
// do zrobienia sprawdzanie breakpointow
void debugger_run(DBG *dbg, CPU *cpu)
{
    int res = 0;
    while (res == 0)
    {
        res = step(cpu);
        if (res == 2)
        {
            printf("Stopped at INT (pc = 0x%X)\n", cpu->pc);
            break;
        }
        if (res == 1)
        {
            printf("CPU halted (pc = 0x%X)\n", cpu->pc);
            break;
        }
    }
}

void debugger_reset(DBG *dbg, CPU *cpu)
{
    cpu->pc = 0;
    cpu->ALU_flags = 0;
    // do zrobienia wyzerowac rejestry, ram i vram
}

void dump_mem(CPU *cpu, uint32_t addr)
{
    uint8_t *mem = NULL;
    uint32_t offset = 0;

    if (addr < 0x10000)
    {
        mem = cpu->program;
        offset = 0;
    }
    else if (addr < 0x20000)
    {
        mem = cpu->vram;
        offset = 0x20000;
    }
    else
    {
        printf("Adress out of range: 0x%X\n", addr);
        return;
    }
    // do zrobienia zrobic pelny hexdump jak w main.c
    uint32_t start = addr - offset;
    for (int i = 0; i < 16 && (start + i) < 0xFFFF; i++)
    {
        printf("%02X ", mem[start + i]);
    }
    printf("\n");
}
// do zrobienia sprawdzanie duplikatow i czy realloc sie udal
void add_breakpoint(DBG *dbg, CPU *cpu, uint32_t addr)
{
    dbg->breakpoints = realloc(dbg->breakpoints, (dbg->num_bp + 1) * sizeof(uint32_t));
    dbg->breakpoints[dbg->num_bp] = addr;
    dbg->num_bp++;
    printf("Added breakpoint at 0x%X\n", addr);
}