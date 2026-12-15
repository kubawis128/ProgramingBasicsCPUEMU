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
|0x12| JZ | 1(32bit) | Skok jesli flaga Z jest ustawiona (wynik == 0)|1+4 lub pc|
|0x13| JC | 1(32bit) | Skok jesli flaga C jest ustawiona (po SUB/CMP: borrow, czyli bez znaku `<`)|1+4 lub pc|
|0x14| JNC | 1(32bit) | Skok jesli flaga C **NIE** jest ustawiona (po SUB/CMP: bez znaku `>=`)|1+4 lub pc|
|0x15| JN | 1(32bit) | Skok jesli flaga N jest ustawiona (najstarszy bit wyniku = 1)|1+4 lub pc|
|0x16| JL | 1(32bit) | Skok jesli N != V (po CMP: porównanie **ze znakiem** `<`)|1+4 lub pc|
|0x17| JGE | 1(32bit) | Skok jesli N == V (po CMP: porównanie **ze znakiem** `>=`)|1+4 lub pc|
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
|0x50| CMP | 2(32bit) | CONST -> Ram, **tylko flagi** (ustawia flagi dla Ram - CONST, nic nie zapisuje)|1+4+4|
|0x51| CMP | 2(32bit) | Ram -> Ram, tylko flagi (dst - src)|1+4+4|
|0x52| CMP | 2(8+32 bit) | Rejestr -> Ram, tylko flagi (Ram - rejestr)|1+1+4|
|0x53| CMP | 2(32+8 bit) | Ram -> Rejestr, tylko flagi (rejestr - Ram)|1+4+1|
|0x54| CMP | 2(8+8 bit) | Rejestr -> Rejestr, tylko flagi (dst - src)|1+1+1|
|0x60| AND | 2(32bit) | CONST -> Ram (Ram &= CONST, flagi Z/N)|1+4+4|
|0x61| AND | 2(32bit) | Ram -> Ram (flagi Z/N)|1+4+4|
|0x62| AND | 2(8+32 bit) | Rejestr -> Ram (Ram &= rejestr)|1+1+4|
|0x63| AND | 2(32+8 bit) | Ram -> Rejestr (rejestr &= Ram)|1+4+1|
|0x64| AND | 2(8+8 bit) | Rejestr -> Rejestr|1+1+1|
|0x70| OR  | 2(32bit) | CONST -> Ram (Ram |= CONST, flagi Z/N)|1+4+4|
|0x71| OR  | 2(32bit) | Ram -> Ram|1+4+4|
|0x72| OR  | 2(8+32 bit) | Rejestr -> Ram|1+1+4|
|0x73| OR  | 2(32+8 bit) | Ram -> Rejestr|1+4+1|
|0x74| OR  | 2(8+8 bit) | Rejestr -> Rejestr|1+1+1|
|0x80| XOR | 2(32bit) | CONST -> Ram (Ram ^= CONST, flagi Z/N)|1+4+4|
|0x81| XOR | 2(32bit) | Ram -> Ram|1+4+4|
|0x82| XOR | 2(8+32 bit) | Rejestr -> Ram|1+1+4|
|0x83| XOR | 2(32+8 bit) | Ram -> Rejestr|1+4+1|
|0x84| XOR | 2(8+8 bit) | Rejestr -> Rejestr|1+1+1|
|0x90| NOT | 2(32bit) | CONST -> Ram: Ram &= ~CONST (kasowanie maski bitów)|1+4+4|
|0x91| NOT | 2(32bit) | Ram -> Ram: dst &= ~src|1+4+4|
|0x92| NOT | 2(8+32 bit) | Rejestr -> Ram: Ram &= ~rejestr|1+1+4|
|0x93| NOT | 2(32+8 bit) | Ram -> Rejestr: rejestr &= ~Ram|1+4+1|
|0x94| NOT | 2(8+8 bit) | Rejestr -> Rejestr: dst &= ~src|1+1+1|
|0xA0| SHL | 1(8bit)+1(32bit) | SHL $imm, Ram: logiczny shift w lewo, C = ostatni wysunięty bit|1+1+4|
|0xA1| SHL | 1(8bit)+1(8bit) | SHL $imm, rA (imm 0..31)|1+1+1|
|0xA2| SHR | 1(8bit)+1(32bit) | SHR $imm, Ram: logiczny shift w prawo, C = ostatni wysunięty bit|1+1+4|
|0xA3| SHR | 1(8bit)+1(8bit) | SHR $imm, rA (imm 0..31)|1+1+1|
|0xB0| MUL | 2(32bit) | CONST -> Ram: Ram *= CONST (niski 32-bajtowy wynik, flagi z iloczynu 64-bitowego)|1+4+4|
|0xB1| MUL | 2(32bit) | Ram -> Ram|1+4+4|
|0xB2| MUL | 2(8+32 bit) | Rejestr -> Ram|1+1+4|
|0xB3| MUL | 2(32+8 bit) | Ram -> Rejestr|1+4+1|
|0xC0| CALL | 1(32bit) | `r15 -= 4; [r15] = pc po CALL; pc = cel` (stos rośnie w dół, r15 musi być zainicjowany przez program)|5|
|0xC1| RET  | 0 | `pc = [r15]; r15 += 4`|1|
|0xE0| INT | 0 | `step()` zwraca 2, host (main.c) zrzuca VRAM na ekran (blit)|1|
|0xE1| INT | 1(8bit) | `INT $imm8` - operand na razie ignorowany (rezerwacja na przyszłe przerwania: paleta, timer itp.)|1+1|
|0xF0| HALT | 0 | Kończy egzekucje; przykłady animowane (`loop=1`) main.c automatycznie uruchamia od nowa (animacja w nieskończoność), statyczne pokazują ostatnią klatkę do ESC|-|

każda instrukcja incrementuje pc tak aby wskazywał na następną instrukcję

## Flagi ALU

Każda instrukcja ADD/SUB/CMP (32 i 8 bit) nadpisuje **wszystkie** flagi:

|Bit|Flaga|Znaczenie|
|---|---|---|
|0|Z|wynik == 0 (szerokość operacji)|
|1|N|najstarszy bit wyniku (bit 7 dla 8 bit / bit 31 dla 32 bit)|
|2|C|carry out przy ADD / borrow (ujemny wynik bez znaku) przy SUB/CMP|
|3|V|przepełnienie ze znakiem|

Operacje 8-bit liczą flagi na 8 bitach (np. `ADD8 $1, 0x10000` dla 0xFF -> wynik 0, Z=1, C=1).

`CMP` robi dokładnie `SUB` bez zapisu wyniku — służy wyłącznie do porównań:

|Warunek (bez znaku)|Porównanie|Skok|
|---|---|---|
|`a == b`|`CMP b, a`|`JZ`|
|`a != b`|`CMP b, a`|`JNZ`|
|`a < b`|`CMP b, a`|`JC` (borrow)|
|`a >= b`|`CMP b, a`|`JNC`|
|`a < b` (ze znakiem)|`CMP b, a`|`JL` (N != V)|
|`a >= b` (ze znakiem)|`CMP b, a`|`JGE` (N == V)|

Logika bitowa (`AND`/`OR`/`XOR`/`NOT`) ustawia tylko **Z i N** (z wyniku),
flagi C i V są zerowane. Typowe zastosowania: `AND $0x3F, [kolor]` (obcięcie do
6-bitowej palety VGA), `AND $0x80, [bajt]` + `JNZ` (test bitu 7),
`NOT $mask, [adres]` (kasowanie wybranych bitów).

Przesunięcia `SHL`/`SHR` ustawiają **Z, N** (z wyniku) i **C** jako ostatni
wysunięty bit (SHL: bit 31 przed przesunięcie o n — uwaga, przy `n=0` nic nie
wysuwa się i C=0); licznik to natychmiast 0..31 (`imm & 0x1F`). `SHL $6` to
mnożenie przez 64 (np. rozmiar komórki glifu 8x8), `SHR $8` to dzielenie przez
256 (np. `x * y >> 8` w plaźmie).

`MUL` mnoży bez znaku, zapisuje **dolną połowę** 32-bitowego wyniku, a flagi
liczy z pełnego iloczynu 64-bitowego: Z/N z zapisanej dolnej połowy, C i V
ustawione gdy górna połowa != 0 (wynik nie mieści się w 32 bitach).

## Stos wywołań (CALL/RET)

`CALL` odkłada adres powrotu **pod adresem wskazywanym przez r15** (stos rośnie
w dół, komórki 4-bajtowe), `RET` go stamtąd zdejmuje. Ponieważ instrukcje nie
mogą zapisywać wartości natychmiastowych do rejestru (brak `MOV $imm, rA`),
rejestr wskaźnika stosu inicjuje się przez komórkę RAM:
`MOV $imm, [cell]` + `MOV [cell], 15`. Głębokość stosu jest ograniczona
rozmiarem RAM-u; zanurkowanie pod `0x10000` (sp<0x10004 przy RET i itp.) to
zapis poza pamięć — emulator zatrzyma program komunikatem `Illegal memory
access`. Wszystkie przykłady z procedurami trzymają r15 startujący np. pod
`0x12000` i nigdy nie schodzą niżej niż kilkanaście klatek głębiej.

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
./out/main plasma        # animowany plasma (interferencja sinusów), klatka co 25 ms, w nieskończoność
./out/main balls         # 5 kolorowych kwadratów 15px odbijających się, 150 klatek po 16 ms
./out/main wave          # "HELLO WORLD!" — przewijający się w prawo falujący banner (crack intro), 112 klatek po 33 ms
./out/main swirl         # plasma liczona W CZASIE RZECZYWISTYM mnożeniem/shiftami, w nieskończoność
./out/main stars         # 64 gwiazdy z wrap-around, rysowane procedurą CALL/RET, w nieskończoność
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
`ADD $1`. Obejście pętli jest bez `HALT`: licznik klatek rocznie swobodnie
(`ADD $1` + `AND $0xFF`), a tablice są powtórzone 2×/4× z okresem 256, więc
`f = 256` to dokładnie `f = 0` i animacja zapętla się idealnie (`waveB` czytana
co 2 komórki: max offset `255 + 2*254 = 763 < 1024`, bez przekroczenia tabel).

`balls` nie używa mnożenia: każda kula trzyma komórkę `255*y` kroczoną
wartością `255*dy` (negowaną przy odbiciu przez `SUB 0 - dy`), więc adres VRAM
to dwa `ADD`y. Odbicia wykrywają dokładne wartości graniczne (prędkości dobrano
tak, że ściana jest zawsze trafiana dokładnie — `SUB $span` / `SUB $0` + `JNZ`).
`bouncy` (24x24 box) był pierwszym przykładem z tym problemem — od wersji ISA z
`CMP` odbicia robią się normalnie: `CMP $230, [x]` + `JNC` (bez znaku `>=`) i
`CMP $0, [x]` + `JZ`, czyli prawdziwe testy zakresu zamiast zgadywania, że ściana
zostanie trafiona dokładnie; dodatkowo pozycja jest przypisywana do granicy
(clamp), więc box nigdy nie wchodzi w ścianę nawet przy złych prędkościach.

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

`swirl` to odpowiedź na pytanie "po co `MUL` i `SHL`, skoro dało się bez nich".
Kolor każdego bloku 2x2 liczy się w trakcie rysowania: dla `u = 2x − 128`,
`v = 2y − 128` jest to `(u² + u·v + v² + t − (t>>2)) >> 4 & 0x1F | 0x20` —
`SHL $1` mnoży przez 2, `MUL` liczy kwadraty i wyraz mieszany (dolna połowa
iloczynu 64-bitowego; `u,v` bywają ujemne, ale niskie 32 bity kwadratu
zawiniętej wartości to niskie bity prawdziwego kwadratu, więc `MUL` bez znaku
działa), `SHR $4`/`AND $0x1F` składają indeks palety, `OR $0x20` trzyma kolor
w nasyconym pasmie VGA. `u² + u·v + v²` to koncentryczne pochylone elipsy, a
`+t` i `−(t>>2)` to dwa systemy pierścieni płynące w przeciwne strony —
interferencja. Faza jest DODAWANA, nigdy mnożona we wzór: klatka przesuwa
każdy blok o mniej niż 1/16 slota palety, więc animacja płynie, a nie przeskakuje
(gwóźdź do pierwszego podejścia: `(x+t)*(y−t)` mnożył `t` w sam wzór i cała
ekran co klatkę losował nowe odcienie — widoczne migotanie; test harnessa liczy
teraz największy skok odcienia między kolejnymi klatkami i wymaga ≤ 1 slota).
Sama zagadka koloru to
podprogram wywoływany `CALL`/`RET` (128 wierszy × (127 bloków + 1 ogon) = 16384
wywołań na klatkę), wspólny dla bloków
normalnych i ogona (kolumna 254, bloki szerokości 1 px). Pętla klatek nie ma
`HALT` — licznik `t` jest swobodny i animacja leci w nieskończoność sama.

`stars` pokazuje `CALL`/`RET` w roli, do której zwykle się ich używa: jeden
podprogram rysuje gwiazdę (erase → advance → draw) dla 64 gwiazd na klatkę.
Miejsce w pamięci gwiazdy (x, y, prędkość ze znakiem, odcień) siedzi w tabeli
w pamięci programu; "iterator tabeli" to cztery natychmiasty operanda źródłowego
inkrementowane `ADD $16` (kropek rekordu), a x po ruchu jest zapisywany z
powrotem do rekordu przez samomodyfikowany `MOV [x], <dst>` — `ADD $16` na
natychmiast-celu tej instrukcji trzyma go w rytm iteratora. `MUL $255` liczy
tylko rząd VRAM (`255*y`), sam adres powstaje z `ADD`ów. Wrap pozycji to podręcznikowy `JN` (ujemny) / `CMP` + `JNC`
(powyżej 255) — ujemna prędkość to po prostu `0xFFFFFFFC`, `ADD` robi resztę.
Co 256 klatek `MUL $0xFFFFFFFF, [dir]` zawraca czas: prędkość każdej gwiazdy
mnoży się przez −1, a odcień wiruje `XOR (t>>4 & 0x1F)`. Też bez `HALT`.

Dwa sposoby nieskończonego lecenia animacji:
1) Przykłady `bouncy`, `hello`, `balls`, `wave` mają w tablicy `Sample` flagę
   `loop=1`: program normalnie robi `HALT` po swoim cyklu, a main.c wywołuje
   `init()` (przywraca to też samomodyfikowalne natychmiasty do oryginałów) i
   ładuje przykład od nowa. `wave` ma cykl dobrany do okresu animacji (112
   klatek), więc restart jest niewidoczny.
2) Przykłady `plasma`, `swirl`, `stars` (`loop=0`) w ogóle nie mają `HALT` w
   pętli klatek — to zwykłe `JMP` na jej początek, a licznik fazy/lub licznik
   klatek zawija (`AND $0xFF`) w okresie, w którym klatka jest identyczna z
   poprzednim razem. Emulator leci w nieskończoność sam, bez reloadu; stan
   pamięci (`t`, pozycje gwiazd) jest kontynuacją, nie odtwarzaniem od zera.
