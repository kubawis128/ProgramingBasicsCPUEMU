#pragma once


typedef struct {
    // Dynamic array of breakpoints
    ssize_t num_bp;
    uint32_t* breakpoints;

} DBG;


// Cycles the CPU until a INT is executed or breakpoint is hit
void debbugger_run(DBG *dbg, CPU *cpu);


// Resets the CPU to its first state and waits for the user
void debbugger_reset(DBG *dbg, CPU *cpu);

// Executes a cpu step and then prints 
void debbuger_step(DBG *dbg, CPU *cpu);

// Prints out:
// r0   - 0xCAFEBABE
// r... - 0xCAFEBABE
// r15  - 0xCAFEBABE
void dump_registers(CPU *cpu);

// hexdumps that region of memory following `cpu fetch` scheme
void dump_mem(CPU *cpu, uint32_t addr);


// adds a address to the pc breakpoint list
void add_breakpoint(DBG *dbg, CPU *cpu, uint32_t addr);

// prints like
// Zero: 0
// Negative: 1
// Carry: 0
// Overflow:1
void print_ALU_flags(CPU *cpu);
