# Stworzenie prostego CPU
Opiera się na tablicy instrukcji

Wszystkie wielobajtowe operandy są big-endian (najstarszy bajt pierwszy).
Kolejność operandów w kodzie: **najpierw źródło, potem cel** (np. `MOV $5, 0x10000`).

|Opcode|Nazwa|Argumenty|Działanie|pc+|
|---|---|---|---|---|
|0x00| NOP | 0 | inkrementuje pc o 1|1|
|0x01| MOV | 2(32 bit) | CONST -> Ram |1+4+4|
|0x02| MOV | 2(32 bit) | Ram -> Ram |1+4+4|
|0x03| MOV | 2(8+32 bit) | Rejestr -> Ram |1+1+4|
|0x04| MOV | 2(32+8 bit) | Ram -> Rejestr |1+4+1|
|0x05| MOV | 2(8+8 bit) | Rejestr -> Rejestr |1+1+1|
|0x06| MOV8 | 2(8+32 bit) | CONST -> Ram |1+1+4|
|0x07| MOV8 | 2(32+32 bit) | Ram -> Ram |1+4+4|
|0x08| MOV8 | 2(8+32 bit) | Rejestr -> Ram |1+1+4|
|0x09| MOV8 | 2(32+8 bit) | Ram -> Rejestr |1+4+1|
|0x0A| MOV8 | 2(8+8 bit) | Rejestr -> Rejestr |1+1+1|
|0x10| JMP | 1(32bit) | Skok bezwarunkowy|pc|
|0x11| JNZ | 1(32bit) | Skok jesli flaga Z **NIE** jest ustawiona (wynik != 0)|1+4 lub pc|
|0x30| ADD | 2(32bit) | Dodawanie CONST -> Ram|1+4+4|
|0x31| ADD | 2(32bit) | Dodawanie Ram -> Ram|1+4+4|
|0x32| ADD | 2(8+32 bit) | Dodawanie Rejestr -> Ram|1+1+4|
|0x33| ADD | 2(32+8 bit) | Dodawanie Ram -> Rejestr|1+4+1|
|0x34| ADD | 2(8+8 bit) | Dodawanie Rejestr -> Rejestr|1+1+1|
|0x35| ADD8 | 2(8+32 bit) | Dodawanie CONST -> Ram|1+1+4|
|0x36| ADD8 | 2(32+32 bit) | Dodawanie Ram -> Ram|1+4+4|
|0x37| ADD8 | 2(8+32 bit) | Dodawanie Rejestr -> Ram|1+1+4|
|0x38| ADD8 | 2(32+8 bit) | Dodawanie Ram -> Rejestr|1+4+1|
|0x39| ADD8 | 2(8+8 bit) | Dodawanie Rejestr -> Rejestr|1+1+1|
|0x40| SUB | 2(32bit) | Odejmowanie CONST -> Ram|1+4+4|
|0x41| SUB | 2(32bit) | Odejmowanie Ram -> Ram|1+4+4|
|0x42| SUB | 2(8+32 bit) | Odejmowanie Rejestr -> Ram|1+1+4|
|0x43| SUB | 2(32+8 bit) | Odejmowanie Ram -> Rejestr|1+4+1|
|0x44| SUB | 2(8+8 bit) | Odejmowanie Rejestr -> Rejestr|1+1+1|
|0x45| SUB8 | 2(8+32 bit) | Odejmowanie CONST -> Ram|1+1+4|
|0x46| SUB8 | 2(32+32 bit) | Odejmowanie Ram -> Ram|1+4+4|
|0x47| SUB8 | 2(8+32 bit) | Odejmowanie Rejestr -> Ram|1+1+4|
|0x48| SUB8 | 2(32+8 bit) | Odejmowanie Ram -> Rejestr|1+4+1|
|0x49| SUB8 | 2(8+8 bit) | Odejmowanie Rejestr -> Rejestr|1+1+1|
|0xE0| INT | 0 | `step()` zwraca 2, host (main.c) zrzuca VRAM na ekran (blit)|1|
|0xF0| HALT | 0 | Kończy egzekucje; przykłady animowane (`loop=1`) main.c automatycznie uruchamia od nowa (animacja w nieskończoność), statyczne pokazują ostatnią klatkę do ESC|-|

każda instrukcja incrementuje pc tak aby wskazywał na następną instrukcję

## Flagi ALU

Każda instrukcja ADD/SUB (32 i 8 bit) nadpisuje **wszystkie** flagi:

|Bit|Flaga|Znaczenie|
|---|---|---|
|0|Z|wynik == 0 (szerokość operacji)|
|1|N|najstarszy bit wyniku (bit 7 dla 8 bit / bit 31 dla 32 bit)|
|2|C|carry out przy ADD / borrow (ujemny wynik bez znaku) przy SUB|
|3|V|przepełnienie ze znakiem|

Operacje 8-bit liczą flagi na 8 bitach (np. `ADD8 $1, 0x10000` dla 0xFF -> wynik 0, Z=1, C=1).

## Semantyka wersji 8-bit (MOV8/ADD8/SUB8)

- `reg -> Ram` zapisuje **najniższy bajt** rejestru
- `Ram -> reg` odczytuje bajt i **zeruje** resztę rejestru (zero extend)
- `reg -> reg` przepisuje najniższy bajt (górne bity celu są zerowane)

Uwaga: `MOV8 [0x10000], r0` czyta **bajt pod adresem 0x10000**, czyli
najstarszy bajt komórki 32-bitowej (big-endian!). Na najmłodszy bajt komórki
`0x10000` wskazuje adres `0x10003`.

Pułapka (spotkana w praktyce): licznik używany przez `MOV8`/`ADD8` musi mieć
**własną komórkę bajtową** — jeśli ten sam adres aktualizuje się przez `ADD $1`
(32 bit, zapisuje wszystkie 4 bajty) i odczytuje przez `MOV8` (bajt pod adresem),
przepisuje się najstarszy bajt a nie ten, który rośnie. W wygenerowanych
przykładach liczniki 8-bit (`plasma`: y i x) siedzą w osobnych komórkach
(0x1001C, 0x10020), a kolor kul w komórkach 0x10120+4k.

## Założenia

Program (64kb): PC startuje na adresie 0x0000

Program main ładuje program użytkownika pod adress 0x0000
0x00000->0x0FFFF (pamiec programu, **zapisywalna**)

64kb ramu: 0x10000 - 0x1FFFF (RAM)

64kb vramu: Frame buffer znajduje sie pod 0x20000-0x2FFFF (255x255 8bit pixeli indexowane, paleta VGA, 0x2FE01-0x2FFFF unused)

## Pętle i samomodyfikowalny kod

ISA nie ma adresowania pośredniego rejestrami — jedynym zmiennym adresem jest
**operand natychmiastowy wewnątrz instrukcji**. Pamięć programu jest zapisywalna,
więc pętla "pisze" następną iterację:

```
MOV8 r0, [0x20000]      ; STORE - zapisz r0 pod adres natychmiastowy
ADD  $1,   0x0002       ; powiększ operand STORE (4 kolejne bajty = pełne przeniesienie 32bit)
SUB  $1,   [0x10004]    ; licznik pętli -= 1
JNZ  STORE              ; skok gdy licznik != 0
```

Liczniki (w RAM) na dole (`SUB $1`) + `JNZ` wystarczają do wszystkich pętli;
`MOV mem->mem` (0x02) pozwala przepisywać całe 32-bitowe komórki
(np. podstawiać adresy do natychmiastów instrukcji).

## Przykładowe programy

`main.c` ładuje przykłady z `samples.h` (plik generowany — źródło prawdy to
`tools/gen_samples.py`, regenerator: `python3 tools/gen_samples.py > samples.h`).

```
make build
./out/main list          # lista przykładów
./out/main plasma        # animowany plasma (interferencja sinusów), 36 klatek po 25 ms
./out/main balls         # 5 kolorowych kwadratów 15px odbijających się, 150 klatek po 16 ms
./out/main wave          # "HELLO WORLD!" — przewijający się w prawo falujący banner (crack intro), 112 klatek po 33 ms
./out/main hello         # "Hello World!" litera po literze (font Adafruit 5x7), animacja przez INT
./out/main bouncy        # 24x24 box odbijający się po ekranie, 60 klatek (INT = klatka)
./out/main fill          # jednolite tło
./out/main gradient      # pionowy gradient palety
./out/main stripes       # pionowe pasy 15px
```

Przykład `hello` pokazuje też dane w pamięci programu: font **Adafruit GFX 5x7**
(pofatowany z `glcdfont.c`, 5 bajtów na glif — bajt = kolumna, bit = wiersz;
rozszerzony do komórek 8x8, jeden bajt = jeden piksel, włączony = 0x0F) ładowany
pod 0x2000 i renderowany do VRAM instrukcją `MOV8 [src], [dst]`.
Glify nie są przepisane ręcznie — `tools/gen_samples.py` czyta oryginalny plik
`tools/vendor/glcdfont.c` (Adafruit-GFX-Library, licencja MIT/FreeBSD), więc dane
fontu nigdy nie rozjadą się z oryginałem.

`plasma` liczy kolor jako `waveA[x+f] + waveB[2y+f] + x + y (mod 256)` — fale
to dwie okresowe tablice w pamięci programu (0x3000); brak adresowania
pośredniego, więc adresy tabel to patchowalne natychmiasty inkrementowane przez
`ADD $1`. `balls` nie używa mnożenia: każda kula trzyma komórkę `255*y` kroczoną
wartością `255*dy` (negowaną przy odbiciu przez `SUB 0 - dy`), więc adres VRAM
to dwa `ADD`y. Odbicia wykrywają dokładne wartości graniczne (prędkości dobrano
tak, że ściana jest zawsze trafiana dokładnie — `SUB $span` / `SUB $0` + `JNZ`).

`wave` to klasyka crack intro: banner "HELLO WORLD!" (31 kolumn po 8 px, każda
to glif 5x7 z fontu Adafruit w komórce 8x8 z wypieczonym tęczowym kolorem)
przewija się w prawo przez ekran, a litery dodatkowo falują sinusoidalnie —
glif z paska przesuwa się o jedną kolumnę na klatkę, jego faza fali zależy od
pozycji. Bez mnożenia, dzielenia i modulo: pierścień 143 kolorowych komórek
glifów; natychmiast adresu źródłowego każdej kolumny jest zmniejszane o 128
na klatkę (+64 to korekta za to, że pętla kopiowania przesunęła wskaznik o
rozmiar glifu, -64 to sam scroll). Tęczowy odcień glifu `g` to
`32 + (3g mod 24)`, a 112 klatek to wspolna wielokrotnosc okresow tekstu (14)
i odcieni (8), więc automatyczny restart po HALT wypada idealnie w nastepną
pozycję przewijanego tekstu. Falę też liczymy bez mnożenia — tabela
pod 0x5000 (256 komórek BE) zawiera `255 * offset`, więc adres wiersza to
`base + 255*offset` w jednym `ADD` (ujemne offsety zawijają się jako
uzupełnienie do dwójki i 32-bitowe `ADD`/`SUB` robią to samo co matematyka).
Tło paska jest zamalowywane na czarno na początku każdej klatki (ten sam
loop, który normalizuje adres), potem 31×`MOV8`-owy copy-loop rysuje glify.
Wszystkie animowane przykłady (`bouncy`, `hello`, `plasma`, `balls`, `wave`)
mają w tablicy `Sample` flagę `loop=1`: po `HALT` main.c wywołuje `init()`
(przywraca to też samomodyfikowalne natychmiasty do oryginałów) i ładuje
przykład od nowa, więc animacja leci w nieskończoność.
