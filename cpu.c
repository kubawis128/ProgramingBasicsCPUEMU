#include "cpu.h"

void step(CPU cpu) {
    switch (cpu.ram[cpu.pc]) {
        case 0xFC: // MOV 255 255 -> 0xFX 0xFF 0xFF 
            cpu.ram[cpu.ram[cpu.pc+1]] = cpu.ram[cpu.pc+2];
            cpu.pc+=3;
            break;
        case 0xFE: // JMP
            cpu.pc = cpu.ram[cpu.pc+1];
            break;
        case 0xFF:
            cpu.pc = -1;
            exit();
    }
}
