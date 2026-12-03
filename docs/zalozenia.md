# Stworzenie prostego CPU
Opiera się na tablicy instrukcji

|Opcode|Nazwa|Argumenty|Działanie|pc+|
|---|---|---|---|---|
|0x00| NOP | 0 | inkrementuje pc o 1|1|
|0x01| MOV | 2(32 bit) | CONST -> Ram |1+4+4|
|0x02| MOV | 2(32 bit) | Ram -> Ram |1+4+4|
|0x03| MOV | 2(8+32 bit) | Rejestr -> Ram |1+1+4|
|0x04| MOV | 2(32+8 bit) | Ram -> Rejestr |1+4+1|
|0x05| MOV | 2(8+8 bit) | Rejestr -> Rejestr |1+1+1|
|0x06| MOV8 | 2(8+32 bit) | CONST -> Ram |1+4+4|
|0x07| MOV8 | 2(32 bit) | Ram -> Ram |1+4+4|
|0x08| MOV8 | 2(8+32 bit) | Rejestr -> Ram |1+1+4|
|0x09| MOV8 | 2(32+8 bit) | Ram -> Rejestr |1+4+1|
|0x0A| MOV8 | 2(8+8 bit) | Rejestr -> Rejestr |1+1+1|
|0x10| JMP | 1(32bit) | Skok bezwarunkowy|pc|
|0x11| JNZ | 1(32bit) | Skok jesli ALU ma flage Z ustawioną |1+4 lub pc|
|0x30| ADD | 2(32bit) | Dodawanie CONST -> Ram|1+4+4|
|0x40| SUB | 2(32bit) | Odejmowanie CONST -> Ram|1+4+4|
|0xE0| INT | 0 | Wysyła FB |-|
|0xF0| HALT | 0 | Kończy egzekucje|-|

każda instrukcja incrementuje pc tak aby wskazywał na następną instrukcję


## Założenia

65kb na program: PC startuje na adresie 0x0000

Program main ładuje program użytkownika pod adress 0x0000 
0x0000->0x0FFFF (pamiec programu)

65kb ramu: 0x10000 - 0x1FFFF (RAM)

65kb vramu: Frame buffer znajduje sie pod 0x20000-0x2FFFF (255*255 8bit pixeli indexowane) (Paleta VGA)

