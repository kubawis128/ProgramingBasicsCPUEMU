# Stworzenie prostego CPU
Opiera się na tablicy instrukcji

|Opcode|Nazwa|Argumenty|Działanie|pc+|
|---|---|---|---|---|
|0x00| NOP | 0 | inkrementuje pc o 1|1|
|0x01| MOV | 2(32 bit) | Ram -> Ram |1+4+4|
|0x02| MOV | 2(32 bit) | Rejestr -> Ram |1+4+4|
|0x03| MOV | 2(32 bit) | Ram -> Rejestr |1+4+4|
|0x04| JMP | 1(32bit) | Skok bezwarunkowy|pc|
|0x04| JZ | 1(32bit) | Skok jesli ALU ma flage Z ustawioną|1+4 lub pc|

każda instrukcja incrementuje pc tak aby wskazywał na następną instrukcję


## Założenia

65kb na program: PC startuje na adresie 0x0000

Program main ładuje program użytkownika pod adress 0x0000 
0x0000->0x0FFFF (pamiec programu)

65kb vramu: Frame buffer znajduje sie pod 0xF0000-0xFFFFF (256*256 8bit pixeli indexowane) (Paleta VGA)

65kb ramu: 0x100000 - 0x1FFFFF (RAM)
