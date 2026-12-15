#!/usr/bin/env python3
"""Generate ../samples.h - sample programs for the CPU emulator.

The operand encodings below must match cpu.c exactly. Because the ISA has no
register-indirect addressing, the loops use self-modifying code: the 4 byte
immediate operand of a store instruction is itself incremented with
ADD $1, <address of that operand inside the program image>.
This tool resolves those in-image addresses so they can never get out of sync.
"""

import math
import os
import re
import sys

VRAM = 0x20000
FB = 255
NPIX = FB * FB  # 65025

U32 = 4
U8 = 1

# macro name -> operand widths, in the order the CPU reads them
OPS = {
    "NOP_": [],
    "MOV_IMM": [U32, U32], "MOV_M2M": [U32, U32], "MOV_R2M": [U8, U32],
    "MOV_M2R": [U32, U8], "MOV_R2R": [U8, U8],
    "MOV8_IMM": [U8, U32], "MOV8_M2M": [U32, U32], "MOV8_R2M": [U8, U32],
    "MOV8_M2R": [U32, U8], "MOV8_R2R": [U8, U8],
    "JMP": [U32], "JNZ": [U32], "JZ": [U32], "JC": [U32], "JNC": [U32],
    "JN": [U32], "JL": [U32], "JGE": [U32],
    "ADD_IMM": [U32, U32], "ADD_M2M": [U32, U32], "ADD_R2M": [U8, U32],
    "ADD_M2R": [U32, U8], "ADD_R2R": [U8, U8],
    "ADD8_IMM": [U8, U32], "ADD8_M2M": [U32, U32], "ADD8_R2M": [U8, U32],
    "ADD8_M2R": [U32, U8], "ADD8_R2R": [U8, U8],
    "SUB_IMM": [U32, U32], "SUB_M2M": [U32, U32], "SUB_R2M": [U8, U32],
    "SUB_M2R": [U32, U8], "SUB_R2R": [U8, U8],
    "SUB8_IMM": [U8, U32], "SUB8_M2M": [U32, U32], "SUB8_R2M": [U8, U32],
    "SUB8_M2R": [U32, U8], "SUB8_R2R": [U8, U8],
    "CMP_IMM": [U32, U32], "CMP_M2M": [U32, U32], "CMP_R2M": [U8, U32],
    "CMP_M2R": [U32, U8], "CMP_R2R": [U8, U8],
    "AND_IMM": [U32, U32], "AND_M2M": [U32, U32], "AND_R2M": [U8, U32],
    "AND_M2R": [U32, U8], "AND_R2R": [U8, U8],
    "OR_IMM": [U32, U32], "OR_M2M": [U32, U32], "OR_R2M": [U8, U32],
    "OR_M2R": [U32, U8], "OR_R2R": [U8, U8],
    "XOR_IMM": [U32, U32], "XOR_M2M": [U32, U32], "XOR_R2M": [U8, U32],
    "XOR_M2R": [U32, U8], "XOR_R2R": [U8, U8],
    "NOT_IMM": [U32, U32], "NOT_M2M": [U32, U32], "NOT_R2M": [U8, U32],
    "NOT_M2R": [U32, U8], "NOT_R2R": [U8, U8],
    "SHL_IMM": [U8, U32], "SHL_R": [U8, U8], "SHR_IMM": [U8, U32], "SHR_R": [U8, U8],
    "MUL_IMM": [U32, U32], "MUL_M2M": [U32, U32], "MUL_R2M": [U8, U32], "MUL_M2R": [U32, U8],
    "CALL": [U32], "RET_": [],
    "INT_": [], "INT8": [U8], "HALT_": [],
}


class Asm:
    def __init__(self):
        self.items = []  # (kind, macro-or-text, args)

    def emit(self, macro, *args, cmt=None):
        assert macro in OPS, f"unknown opcode macro {macro}"
        assert len(args) == len(OPS[macro]), macro
        self.items.append(("ins", macro, list(args), cmt))

    def label(self, name):
        self.items.append(("label", name, None, None))

    def comment(self, text):
        self.items.append(("comment", text, None, None))

    def layout(self):
        """Assign addresses, returns code size. Idempotent."""
        self.addr = {}
        pc = 0
        for kind, a, _b, _c in self.items:
            if kind == "label":
                self.addr[a] = pc
            elif kind == "ins":
                pc += 1 + sum(OPS[a])
        return pc

    def resolve(self, arg):
        if isinstance(arg, int):
            return arg
        m = re.match(r"^([A-Za-z_][\w]*)(?:\+(\d+))?$", arg)
        if not m:
            raise ValueError(arg)
        return self.addr[m.group(1)] + int(m.group(2) or 0)

    def render(self):
        self.layout()
        out = []
        for kind, a, b, cmt in self.items:
            if kind == "comment":
                out.append(f"\t/* {a} */")
            elif kind == "label":
                out.append(f"\t/* {a} @ 0x{self.addr[a]:03X} */")
            else:
                tail = f"  /* {cmt} */" if cmt else ""
                if not OPS[a]:  # object like macro, no parentheses
                    out.append(f"\t{a}{tail}")
                else:
                    args = ", ".join(f"0x{self.resolve(x):04X}" for x in b)
                    out.append(f"\t{a}({args}){tail}")
        return "\n".join(out)


def program_fill():
    a = Asm()
    a.comment("fill: paint the whole 255x255 framebuffer solid yellow (0x1E)")
    a.comment("RAM cells: 0x10000 = color, 0x10004 = loop counter")
    a.emit("MOV8_IMM", 0x1E, 0x10000)
    a.emit("MOV8_M2R", 0x10000, 0, cmt="r0 = color")
    a.emit("MOV_IMM", NPIX, 0x10004, cmt="counter = 65025")
    a.label("fill_loop")
    a.emit("MOV8_R2M", 0, VRAM, cmt="store r0 at [immediate]; immediate is patched each round")
    a.emit("ADD_IMM", 1, "fill_loop+2", cmt="patch the immediate of the MOV8 above (full 32bit carry)")
    a.emit("SUB_IMM", 1, 0x10004)
    a.emit("JNZ", "fill_loop")
    a.emit("INT_")
    a.emit("HALT_")
    return a


def program_gradient():
    a = Asm()
    a.comment("gradient: vertical rainbow, each row one palette color, color += 4 per row")
    a.comment("RAM cells: 0x10003 = color byte (MOV8 reads the byte AT an address,")
    a.comment("0x10004 = columns, 0x10008 = rows")
    a.emit("MOV_IMM", 255, 0x10008)
    a.label("grad_row")
    a.emit("MOV8_M2R", 0x10003, 0, cmt="r0 = color byte")
    a.emit("MOV_IMM", 255, 0x10004)
    a.label("grad_col")
    a.emit("MOV8_R2M", 0, VRAM)
    a.emit("ADD_IMM", 1, "grad_col+2", cmt="linear bump: rows just continue the sweep")
    a.emit("SUB_IMM", 1, 0x10004)
    a.emit("JNZ", "grad_col")
    a.emit("ADD8_IMM", 4, 0x10003, cmt="next row color, wraps at 0xFF")
    a.emit("SUB_IMM", 1, 0x10008)
    a.emit("JNZ", "grad_row")
    a.emit("INT_")
    a.emit("HALT_")
    return a


def program_stripes():
    a = Asm()
    a.comment("stripes: 17 vertical stripes of 15px, alternating palette 0x07 / 0x0F")
    a.comment("RAM cells: 0x10003 color byte, 0x10004 stripes left, 0x10008 run, 0x1000C rows, 0x10013 scratch")
    a.emit("MOV_IMM", 255, 0x1000C)
    a.label("strip_row")
    a.emit("MOV8_IMM", 7, 0x10003, cmt="every row starts the same color")
    a.emit("MOV8_M2R", 0x10003, 0, cmt="r0 = first stripe color of this row")
    a.emit("MOV_IMM", 17, 0x10004)
    a.label("strip_stripe")
    a.emit("MOV_IMM", 15, 0x10008)
    a.label("strip_run")
    a.emit("MOV8_R2M", 0, VRAM)
    a.emit("ADD_IMM", 1, "strip_run+2")
    a.emit("SUB_IMM", 1, 0x10008)
    a.emit("JNZ", "strip_run")
    a.comment("toggle color: scratch = 0x16(=7+15) - color")
    a.emit("MOV8_IMM", 0x16, 0x10013)
    a.emit("SUB8_M2M", 0x10003, 0x10013)
    a.emit("MOV8_M2R", 0x10013, 0)
    a.emit("MOV8_R2M", 0, 0x10003, cmt="save toggled color")
    a.emit("SUB_IMM", 1, 0x10004)
    a.emit("JNZ", "strip_stripe")
    a.emit("SUB_IMM", 1, 0x1000C)
    a.emit("JNZ", "strip_row")
    a.emit("INT_")
    a.emit("HALT_")
    return a


def program_bouncy():
    a = Asm()
    a.comment("bouncy: 24x24 box bouncing around a yellow screen, 60 frames")
    a.comment("RAM cells: 0x10000 x, 0x10004 y, 0x10008 dx, 0x1000C dy, 0x10010 frames,")
    a.comment("0x10014 bg color, 0x10018 box color, 0x1001C clear counter, 0x10020 mul counter,")
    a.comment("0x10024 scratch T, 0x10028 draw address, 0x1002C scratch, 0x10030 negate scratch,")
    a.comment("0x10034 = 0 (used to negate a delta), 0x1003C rows, 0x10040 cols")
    a.emit("MOV_IMM", 32, 0x10000, cmt="x (steps of 2 bounce between 0 and 230)")
    a.emit("MOV_IMM", 63, 0x10004, cmt="y (steps of 3 bounce between 0 and 228)")
    a.emit("MOV_IMM", 2, 0x10008, cmt="dx")
    a.emit("MOV_IMM", 3, 0x1000C, cmt="dy")
    a.emit("MOV_IMM", 60, 0x10010, cmt="frames")
    a.emit("MOV8_IMM", 0x1E, 0x10014, cmt="bg color byte")
    a.emit("MOV8_IMM", 0x0E, 0x10018, cmt="box color byte")
    a.emit("MOV8_M2R", 0x10014, 0, cmt="r0 = bg")
    a.emit("MOV8_M2R", 0x10018, 1, cmt="r1 = box")
    a.emit("MOV_IMM", 0, 0x10034, cmt="constant zero")
    a.label("b_frame")
    a.comment("--- clear screen ---")
    a.emit("MOV_IMM", VRAM, "b_clear+2", cmt="reset the clear loop immediate to 0x20000")
    a.emit("MOV_IMM", NPIX, 0x1001C)
    a.label("b_clear")
    a.emit("MOV8_R2M", 0, VRAM)
    a.emit("ADD_IMM", 1, "b_clear+2")
    a.emit("SUB_IMM", 1, 0x1001C)
    a.emit("JNZ", "b_clear")
    a.comment("--- address of box top left = 0x20000 + x + 255*y (mul by repeated add) ---")
    a.emit("MOV_IMM", 0, 0x10024, cmt="T = 0")
    a.emit("MOV_M2M", 0x10004, 0x10020, cmt="counter = y")
    a.label("b_mul")
    a.emit("ADD_IMM", 255, 0x10024, cmt="T += 255, repeated y times")
    a.emit("SUB_IMM", 1, 0x10020)
    a.emit("JNZ", "b_mul")
    a.emit("MOV_M2M", 0x10024, 0x10028)
    a.emit("ADD_M2M", 0x10000, 0x10028, cmt="ADRAW = T + x")
    a.emit("ADD_IMM", VRAM, 0x10028)
    a.emit("MOV_M2M", 0x10028, "b_draw+2", cmt="copy ADRAW into the store immediate")
    a.comment("--- draw 24x24 box ---")
    a.emit("MOV_IMM", 24, 0x1003C, cmt="rows")
    a.label("b_row")
    a.emit("MOV_IMM", 24, 0x10040, cmt="cols")
    a.label("b_col")
    a.label("b_draw")
    a.emit("MOV8_R2M", 1, 0, cmt="store r1 at [immediate]")
    a.emit("ADD_IMM", 1, "b_draw+2")
    a.emit("SUB_IMM", 1, 0x10040)
    a.emit("JNZ", "b_col")
    a.emit("ADD_IMM", 231, "b_draw+2", cmt="next row: +255 - 24")
    a.emit("SUB_IMM", 1, 0x1003C)
    a.emit("JNZ", "b_row")
    a.emit("INT_")
    a.comment("--- x += dx; CMP/JNC range checks flip dx at either wall (and clamp) ---")
    a.emit("ADD_M2M", 0x10008, 0x10000)
    a.emit("CMP_IMM", 230, 0x10000, cmt="flags for x - 230")
    a.emit("JNC", "b_flipx", cmt="x >= 230 (unsigned, no borrow) -> flip")
    a.emit("CMP_IMM", 0, 0x10000, cmt="flags for x - 0")
    a.emit("JZ", "b_flipx", cmt="x == 0 -> flip")
    a.emit("JMP", "b_afterx")
    a.label("b_flipx")
    a.emit("CMP_IMM", 230, 0x10000)
    a.emit("JNC", "b_clampx_hi")
    a.emit("MOV_IMM", 0, 0x10000, cmt="left wall: clamp x to 0")
    a.emit("JMP", "b_negx")
    a.label("b_clampx_hi")
    a.emit("MOV_IMM", 230, 0x10000, cmt="right wall: clamp x to 230")
    a.label("b_negx")
    a.emit("MOV_M2M", 0x10034, 0x10030)
    a.emit("SUB_M2M", 0x10008, 0x10030, cmt="neg = 0 - dx")
    a.emit("MOV_M2M", 0x10030, 0x10008)
    a.label("b_afterx")
    a.comment("--- y += dy; same CMP pattern at 0 / 228 ---")
    a.emit("ADD_M2M", 0x1000C, 0x10004)
    a.emit("CMP_IMM", 228, 0x10004, cmt="flags for y - 228")
    a.emit("JNC", "b_flipy", cmt="y >= 228 -> flip")
    a.emit("CMP_IMM", 0, 0x10004)
    a.emit("JZ", "b_flipy", cmt="y == 0 -> flip")
    a.emit("JMP", "b_aftery")
    a.label("b_flipy")
    a.emit("CMP_IMM", 228, 0x10004)
    a.emit("JNC", "b_clampy_hi")
    a.emit("MOV_IMM", 0, 0x10004, cmt="top wall: clamp y to 0")
    a.emit("JMP", "b_negy")
    a.label("b_clampy_hi")
    a.emit("MOV_IMM", 228, 0x10004, cmt="bottom wall: clamp y to 228")
    a.label("b_negy")
    a.emit("MOV_M2M", 0x10034, 0x10030)
    a.emit("SUB_M2M", 0x1000C, 0x10030, cmt="neg = 0 - dy")
    a.emit("MOV_M2M", 0x10030, 0x1000C)
    a.label("b_aftery")
    a.emit("SUB_IMM", 1, 0x10010)
    a.emit("JNZ", "b_frame")
    a.emit("HALT_")
    return a


# ---------------------------------------------------------------------------
# text helpers: Adafruit GFX 5x7 bitmap font
# ---------------------------------------------------------------------------

# The glyph data is NOT hand written here: it is parsed from
# tools/vendor/glcdfont.c, the classic 5x7 font shipped by Adafruit_GFX
# (MIT licensed). Source format: 5 bytes per glyph, byte c = column c,
# bit r = row r (so the glyph is stored column-major, 5 wide x 7 tall).
FONT_SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                           "vendor", "glcdfont.c")
GLYPH_FIRST = 32   # first printable ASCII glyph in the table
GLYPH_LAST = 126
GLYPH_W = 5
GLYPH_H = 7
GLYPH_BYTES = 64   # 8x8 cell, one byte per pixel
GLYPH_INK = 0x0F
FONT_ADDR = 0x2000
ST_ADDR = 0x11000  # RAM table with one glyph address per character


def font_columns():
    """Printable glyphs from the vendored font, as (code, 5 column bytes)."""
    src = open(FONT_SOURCE, encoding="ascii").read()
    body = src.split("PROGMEM = {", 1)[1].split("};", 1)[0]
    data = [int(t, 16) for t in re.findall(r"0x[0-9a-fA-F]{2}", body)]
    assert len(data) % GLYPH_W == 0, "unexpected font table size"
    assert len(data) // GLYPH_W > GLYPH_LAST, "font has no printable ASCII range"
    return [(code, data[code * GLYPH_W:code * GLYPH_W + GLYPH_W])
            for code in range(GLYPH_FIRST, GLYPH_LAST + 1)]


def font_blob():
    """Every printable glyph expanded to an 8x8 cell, 1 byte per pixel."""
    blob = []
    for _code, cols in font_columns():
        for row in range(8):
            for col in range(8):
                lit = (row < GLYPH_H and col < GLYPH_W
                       and (cols[col] >> row) & 1)
                blob.append(GLYPH_INK if lit else 0x00)
    return blob


def glyph_address(ch):
    """VRAM address of a glyph in the loaded font blob."""
    assert GLYPH_FIRST <= ord(ch) <= GLYPH_LAST, f"no glyph for {ch!r}"
    return FONT_ADDR + GLYPH_BYTES * (ord(ch) - GLYPH_FIRST)


def font_preview(ch):
    """ASCII art of one glyph, used by --font-preview when writing docs."""
    cols = dict(font_columns())[ord(ch)]
    return [" ".join("#" if (cols[c] >> r) & 1 else "." for c in range(GLYPH_W))
            for r in range(GLYPH_H)]


TEXT = "Hello World!"


def program_hello():
    a = Asm()
    a.comment(f"hello: print \"{TEXT}\" one character at a time using the Adafruit 5x7 font")
    a.comment("RAM cells: 0x10000 cursor (VRAM address), 0x10004 current glyph address,")
    a.comment("0x10008 characters left, 0x10010 rows, 0x10014 cols;")
    a.comment(f"0x{ST_ADDR:05X}+4*i = VRAM glyph address of string character i")
    for i, ch in enumerate(TEXT):
        a.emit("MOV_IMM", glyph_address(ch), ST_ADDR + 4 * i,
               cmt=f"table[{i}] = glyph '{ch}'")
    a.emit("MOV_IMM", VRAM + 16 + 16 * 255, 0x10000, cmt="cursor = (16, 16)")
    a.emit("MOV_IMM", len(TEXT), 0x10008)
    a.label("hello_frame")
    a.comment("load the next glyph address from the table (pointer is a patchable immediate)")
    a.label("hello_tbl")
    a.emit("MOV_M2M", ST_ADDR, 0x10004, cmt="hello_tbl")
    a.emit("ADD_IMM", 4, "hello_tbl+1", cmt="advance the table pointer")
    a.comment("point the blitter source/destination immediates at the glyph and cursor")
    a.emit("MOV_M2M", 0x10004, "hello_px+1")
    a.emit("MOV_M2M", 0x10000, "hello_px+5")
    a.emit("MOV_IMM", 8, 0x10010, cmt="rows")
    a.label("hello_row")
    a.emit("MOV_IMM", 8, 0x10014, cmt="cols")
    a.label("hello_px")
    a.emit("MOV8_M2M", 0, 0, cmt="hello_px: copy one glyph pixel to VRAM")
    a.emit("ADD_IMM", 1, "hello_px+1")
    a.emit("ADD_IMM", 1, "hello_px+5")
    a.emit("SUB_IMM", 1, 0x10014)
    a.emit("JNZ", "hello_px")
    a.emit("ADD_IMM", 247, "hello_px+5", cmt="next row: 255 - 8")
    a.emit("SUB_IMM", 1, 0x10010)
    a.emit("JNZ", "hello_row")
    a.emit("ADD_IMM", 8, 0x10000, cmt="cursor = next cell")
    a.emit("INT_")
    a.emit("SUB_IMM", 1, 0x10008)
    a.emit("JNZ", "hello_frame")
    a.emit("HALT_")
    return a


def render_font_blob():
    lines = []
    for code, cols in font_columns():
        lines.append(f"\t/* glyph '{chr(code)}' ({code}) */")
        for row in range(8):
            vals = [GLYPH_INK if (row < GLYPH_H and col < GLYPH_W and (cols[col] >> row) & 1)
                    else 0x00 for col in range(8)]
            data = ", ".join(f"0x{b:02X}" for b in vals)
            art = "".join("#" if b else "." for b in vals)
            lines.append(f"\t{data}, /* {art} */")
    return "\n".join(lines)


# ---------------------------------------------------------------------------
# plasma: animated sine interference (classic demo effect)
# ---------------------------------------------------------------------------

# ---------------------------------------------------------------------------
# wave: cracking-scene style waving "HELLO WORLD!" banner
# ---------------------------------------------------------------------------

WAVE_TEXT = "HELLO WORLD!  "      # banner body (14 chars incl. two spaces)
WAVE_STEP = 8                     # px between glyph slots (glyph is 5px wide)
WAVE_SLOTS = 31                   # 31 * 8 = 248 px; slot 32 would spill into
                                  # the next screen row (VRAM pitch is 255)
WAVE_Y0 = 128                     # vertical center of the waving band
WAVE_AMP = 12                     # wave amplitude in px
WAVE_FRAMES = 112                 # one loop: 8*14 = 6 text periods, and
                                  # 3*112 % 24 == 0 so hues line up on reload
WAVE_G0 = 112                     # glyph-ring offset; slot s shows ring cell
                                  # (WAVE_G0 - frame + s), i.e. text moves right
WAVE_BG = 0x00                    # classic black band background
WAVE_BAND_TOP = WAVE_Y0 - WAVE_AMP - 8
WAVE_BAND_ROWS = 2 * WAVE_AMP + 16
WAVE_TABLE = 0x05000              # 256 BE cells: signed 255 * wave offset
WAVE_GLYPH = 0x05800              # pre-colored 8x8 glyph cells, ring order


def wave_offset(j):
    """Vertical wave offset (px) of phase j, period WAVE_FRAMES."""
    return int(round(WAVE_AMP * math.sin(2 * math.pi * (j % WAVE_FRAMES) / WAVE_FRAMES)))


def wave_hue(g):
    """Rainbow palette index (32..55) baked into glyph ring cell g."""
    return 32 + (3 * g) % 24


def wave_blob():
    """One blob: signed wave table (255*offset), gap, colored glyph ring."""
    cols = dict(font_columns())
    blob = [0] * (WAVE_GLYPH - WAVE_TABLE)
    for j in range(256):
        v = 255 * wave_offset(j)          # negative cells wrap in 32 bit ADDs
        blob[4 * j:4 * j + 4] = [(v >> 24) & 0xFF, (v >> 16) & 0xFF,
                                 (v >> 8) & 0xFF, v & 0xFF]
    for g in range(WAVE_G0 + WAVE_SLOTS):
        col = cols[ord(WAVE_TEXT[g % len(WAVE_TEXT)])]
        ink = wave_hue(g)
        for r in range(8):
            for c in range(8):
                lit = (r < GLYPH_H and c < GLYPH_W and (col[c] >> r) & 1)
                blob.append(ink if lit else 0x00)
    return blob


def program_wave():
    a = Asm()
    a.comment("wave: HELLO WORLD! crack-intro banner scrolling right across the")
    a.comment("screen while every glyph bobs on a phase-shifted sine. The text")
    a.comment("ring (143 pre-colored 8x8 cells baked from the vendored Adafruit")
    a.comment("font) is walked by SUBtracting 64 from each slot's glyph source")
    a.comment("immediate once per frame - no multiply, no divide, no modulo")
    a.comment("(WAVE_FRAMES is a multiple of the text and hue periods, so the")
    a.comment("host's automatic reload lands exactly on the next ring cell).")
    a.comment("No multiply for the bob either: the wave table stores signed")
    a.comment("255*offset, which ADDs straight into the destination address.")
    a.comment("RAM cells: 0x10200 dst addr, 0x10204 wave offset, 0x10208 wave ptr,")
    a.comment("0x1020C rows, 0x10210 cols, 0x10214 clear counter, 0x10218 frames,")
    a.comment("0x1021C band color (byte cell), 0x10220+4*i = VRAM base of slot i")
    a.emit("MOV8_IMM", WAVE_BG, 0x1021C, cmt="band background")
    a.emit("MOV8_M2R", 0x1021C, 0, cmt="r0 = band color (never clobbered)")
    a.emit("MOV_IMM", WAVE_TABLE, 0x10208, cmt="wave pointer = table + 4*frame")
    a.emit("MOV_IMM", WAVE_FRAMES, 0x10218, cmt="frames")
    for s in range(WAVE_SLOTS):
        a.emit("MOV_IMM", VRAM + WAVE_STEP * s + WAVE_Y0 * FB, 0x10220 + 4 * s,
               cmt=f"slot {s} base: x={WAVE_STEP * s} y={WAVE_Y0}")
    for s in range(WAVE_SLOTS):
        a.emit("MOV_IMM", WAVE_GLYPH + 64 * (WAVE_G0 + s), f"w_px{s}+1",
               cmt=f"slot {s} starts at ring cell {WAVE_G0 + s}")
    a.label("w_frame")
    a.comment("--- repaint the waving band (this is also the erase step) ---")
    a.emit("MOV_IMM", VRAM + WAVE_BAND_TOP * FB, "w_clear+2")
    a.emit("MOV_IMM", WAVE_BAND_ROWS * FB, 0x10214)
    a.label("w_clear")
    a.emit("MOV8_R2M", 0, VRAM)
    a.emit("ADD_IMM", 1, "w_clear+2")
    a.emit("SUB_IMM", 1, 0x10214)
    a.emit("JNZ", "w_clear")
    for s in range(WAVE_SLOTS):
        add = 4 * ((WAVE_FRAMES * s) // WAVE_SLOTS)
        a.comment(f"--- slot {s} ---")
        a.emit("MOV_M2M", 0x10208, f"w_read{s}+1", cmt="reset phase for this frame")
        a.emit("ADD_IMM", add, f"w_read{s}+1", cmt="add this slot's phase offset")
        a.label(f"w_read{s}")
        a.emit("MOV_M2M", 0, 0x10204, cmt="offset cell = signed 255*wave")
        a.emit("MOV_M2M", 0x10220 + 4 * s, 0x10200, cmt="dst base of this slot")
        a.emit("ADD_M2M", 0x10204, 0x10200, cmt="dst = base + 255*offset")
        a.emit("MOV_M2M", 0x10200, f"w_px{s}+5", cmt="patch first pixel destination")
        a.emit("MOV_IMM", 8, 0x1020C, cmt="rows")
        a.label(f"w_pxrow{s}")
        a.emit("MOV_IMM", 8, 0x10210, cmt="cols (reset every row!)")
        a.label(f"w_px{s}")
        a.emit("MOV8_M2M", 0, 0, cmt="copy one pixel; immediates advance below")
        a.emit("ADD_IMM", 1, f"w_px{s}+1")
        a.emit("ADD_IMM", 1, f"w_px{s}+5")
        a.emit("SUB_IMM", 1, 0x10210)
        a.emit("JNZ", f"w_px{s}")
        a.emit("ADD_IMM", FB - 8, f"w_px{s}+5", cmt="next destination row (source rows")
        a.emit("SUB_IMM", 1, 0x1020C)    # are contiguous, so src needs no fixup")
        a.emit("JNZ", f"w_pxrow{s}")
        # the copy loop left the source on the ring cell AFTER this glyph's
        # (start + 64); roll back that 64 plus one more cell to scroll right.
        a.emit("SUB_IMM", 128, f"w_px{s}+1",
               cmt="undo the copy's +64, then step one ring cell")
    a.emit("INT_")
    a.emit("ADD_IMM", 4, 0x10208, cmt="advance the wave table by one frame")
    a.emit("SUB_IMM", 1, 0x10218)
    a.emit("JNZ", "w_frame")
    a.emit("HALT_")
    return a


    a.emit("ADD_IMM", 4, 0x10208, cmt="advance the wave table by one frame")
    a.emit("SUB_IMM", 1, 0x10218)
    a.emit("JNZ", "w_frame")
    a.emit("HALT_")
    return a


# ---------------------------------------------------------------------------
# swirl: plasma computed at RUNTIME with MUL/SHL/SHR/AND/OR
# ---------------------------------------------------------------------------

SW_BX = 0x10300    # block column counter 0..126 (last block handled separately)
SW_BY = 0x10304    # block row counter 0..127
SW_U = 0x10308     # u = 2*bx - 128, then u*u + u*v + v*v + t - (t>>2)
SW_V = 0x1030C     # scratch: v = 2*by - 128, then v*v
SW_PROD = 0x10320  # scratch: u*v
SW_Q = 0x10324     # scratch: t >> 2 (recomputed once per frame)
SW_M128 = 0x10328  # constant -128 (0xFFFFFF80; no SUB $imm, rA exists)
SW_T = 0x10310     # animation phase (wraps at 2^32)
SW_ROW = 0x10314   # VRAM address of the top row of the current block row
SW_ACC = 0x10318   # scratch: VRAM address of the current block
SW_SPC = 0x1031C   # RAM cell holding the initial stack pointer for r15
SW_STACK = 0x11800 # stack bottom (grows down; RAM ends at 0x1FFFF)


def program_swirl():
    a = Asm()
    a.comment("swirl: a plasma painted from ARITHMETIC, not from a lookup table.")
    a.comment("Each 2x2 pixel block gets")
    a.comment("    u = 2*bx - 128, v = 2*by - 128,")
    a.comment("    color = (u*u + u*v + v*v + t - (t>>2)) >> 4 & 0x1F | 0x20")
    a.comment("computed live with the new instructions: SHL for the 2x, MUL for the")
    a.comment("squares and the cross term (low half of the 64-bit result; u and v")
    a.comment("may be negative, but the low 32 bits of (u mod 2^32)^2 are the low")
    a.comment("32 bits of the true u^2, so the formula survives unsigned MUL),")
    a.comment("SHR/AND/OR for the palette fold. The color stage is a real subroutine")
    a.comment("called with CALL/RET and shared between the 127 normal blocks and the")
    a.comment("one-column tail block.")
    a.comment("The phase is ADDED, never multiplied into the pattern: u^2+uv+v^2")
    a.comment("is a family of concentric tilted ellipses, and t (outward) and")
    a.comment("t>>2 (slower, inward) make two ring systems interfere. Every frame")
    a.comment("adds less than one 16th of a palette slot, so blocks never jump -")
    a.comment("the animation drifts smoothly instead of reshuffling every frame.")
    a.comment("Runs forever: the frame loop has no HALT, t is a free-running counter.")
    a.comment("RAM cells: 0x10300 bx, 0x10304 by, 0x10308 u/accum, 0x1030C v,")
    a.comment("0x10310 t, 0x10314 block-row VRAM base, 0x10318 scratch address,")
    a.comment("0x1031C initial r15 (stack at 0x11800), 0x10320 u*v, 0x10324 t>>2,")
    a.comment("0x10328 constant -128")
    a.emit("MOV_IMM", 0, SW_T, cmt="t = 0")
    a.emit("MOV_IMM", 0xFFFFFF80, SW_M128, cmt="const -128 for centering u,v")
    a.emit("MOV_IMM", SW_STACK, SW_SPC, cmt="no MOV $imm, rA exists, so r15 (stack")
    a.emit("MOV_M2R", SW_SPC, 15, cmt="pointer) is initialized through a RAM cell")
    a.label("sw_frame")
    a.emit("MOV_M2M", SW_T, SW_Q)
    a.emit("SHR_IMM", 2, SW_Q, cmt="Q = t >> 2: the slower, counter-rotating phase")
    a.emit("MOV_IMM", VRAM, SW_ROW, cmt="first block row starts at VRAM row 0")
    a.label("sw_row")
    a.emit("MOV_IMM", 0, SW_BX, cmt="bx restarts on every block row")
    a.label("sw_block")
    a.emit("CALL", "sw_color", cmt="compute palette index of (bx, by) into r0")
    a.emit("MOV_M2R", SW_BX, 1, cmt="r1 = 2*bx: address of this block inside the row")
    a.emit("SHL_R", 1, 1)
    a.emit("MOV_M2M", SW_ROW, SW_ACC)
    a.emit("ADD_R2M", 1, SW_ACC, cmt="ACC = block pixel address (top left)")
    a.comment("--- four stores, each with its immediate seeded right before")
    a.comment("it runs: the seed MOV writes the store's own destination operand ---")
    a.emit("MOV_M2M", SW_ACC, "sw_s0+2", cmt="seed store 1 = ACC")
    a.label("sw_s0")
    a.emit("MOV8_R2M", 0, 0, cmt="store top-left")
    a.emit("MOV_M2M", SW_ACC, "sw_s1+2")
    a.emit("ADD_IMM", 1, "sw_s1+2", cmt="seed store 2 = ACC+1")
    a.label("sw_s1")
    a.emit("MOV8_R2M", 0, 0, cmt="store top-right")
    a.emit("MOV_M2M", SW_ACC, "sw_s2+2")
    a.emit("ADD_IMM", 255, "sw_s2+2", cmt="seed store 3 = ACC+255 (next row, pitch)")
    a.label("sw_s2")
    a.emit("MOV8_R2M", 0, 0, cmt="store bottom-left")
    a.emit("MOV_M2M", SW_ACC, "sw_s3+2")
    a.emit("ADD_IMM", 256, "sw_s3+2", cmt="seed store 4 = ACC+256")
    a.label("sw_s3")
    a.emit("MOV8_R2M", 0, 0, cmt="store bottom-right")
    a.emit("ADD_IMM", 1, SW_BX)
    a.emit("CMP_IMM", 127, SW_BX, cmt="columns 0..253 done; column 254 is the tail")
    a.emit("JNZ", "sw_block")
    a.comment("--- last column: blocks at x=254 are 1 pixel wide ---")
    a.emit("MOV_IMM", 127, SW_BX)
    a.emit("CALL", "sw_color")
    a.emit("MOV_M2M", SW_ROW, "sw_t0+2")
    a.emit("ADD_IMM", 254, "sw_t0+2", cmt="seed tail store 1 = (254, 2*by)")
    a.label("sw_t0")
    a.emit("MOV8_R2M", 0, 0)
    a.emit("MOV_M2M", SW_ROW, "sw_t1+2")
    a.emit("ADD_IMM", 509, "sw_t1+2", cmt="seed tail store 2 = (254, 2*by+1)")
    a.label("sw_t1")
    a.emit("MOV8_R2M", 0, 0)
    a.emit("ADD_IMM", 510, SW_ROW, cmt="two VRAM rows down")
    a.emit("ADD_IMM", 1, SW_BY)
    a.emit("CMP_IMM", 128, SW_BY)
    a.emit("JNZ", "sw_row")
    a.emit("MOV_IMM", 0, SW_BY)
    a.emit("ADD_IMM", 1, SW_T, cmt="advance phase")
    a.emit("INT_")
    a.emit("JMP", "sw_frame", cmt="endless frame loop (no HALT)")
    a.comment("--- subroutine: palette index of block (bx, by) -> r0 ---")
    a.label("sw_color")
    a.emit("MOV_M2R", SW_BX, 0, cmt="r0 = u = 2*bx - 128")
    a.emit("SHL_R", 1, 0)
    a.emit("ADD_M2R", SW_M128, 0)
    a.emit("MOV_R2M", 0, SW_U)
    a.emit("MOV_M2R", SW_BY, 0, cmt="r0 = v = 2*by - 128")
    a.emit("SHL_R", 1, 0)
    a.emit("ADD_M2R", SW_M128, 0)
    a.emit("MOV_R2M", 0, SW_V)
    a.emit("MOV_M2M", SW_U, SW_PROD)
    a.emit("MUL_M2M", SW_V, SW_PROD, cmt="prod = u*v (unsigned wrap is harmless)")
    a.emit("MUL_M2M", SW_U, SW_U, cmt="u*u")
    a.emit("MUL_M2M", SW_V, SW_V, cmt="v*v")
    a.emit("ADD_M2M", SW_V, SW_U)
    a.emit("ADD_M2M", SW_PROD, SW_U, cmt="u*u + u*v + v*v (concentric ellipses)")
    a.emit("ADD_M2M", SW_T, SW_U)
    a.emit("SUB_M2M", SW_Q, SW_U, cmt="+ t - (t>>2): two drifting ring systems")
    a.emit("SHR_IMM", 4, SW_U)
    a.emit("AND_IMM", 0x1F, SW_U, cmt="fold into 32 palette slots")
    a.emit("OR_IMM", 0x20, SW_U, cmt="shift into the full-saturation VGA hues")
    a.emit("MOV8_M2R", SW_U + 3, 0, cmt="r0 = palette byte")
    a.emit("RET_")
    return a


# ---------------------------------------------------------------------------
# stars: wrapping starfield driving a CALL/RET subroutine per star
# ---------------------------------------------------------------------------

ST_TABLE = 0x04800  # 64 star records (x, y, speed, hue) in the program image
ST_COUNT = 64
ST_X = 0x10340      # active star cells in RAM
ST_Y = 0x10344
ST_SP = 0x10348
ST_COL = 0x1034C
ST_ZERO = 0x10350   # constant 0 (erasing pixel)
ST_T = 0x10354      # frame counter
ST_DIR = 0x10358    # global direction flip: *= 0xFFFFFFFF every 256 frames
ST_SHIFT = 0x1035C  # per-frame hue rotation (t >> 4) & 0x1F
ST_SCR = 0x10360    # scratch
ST_CNT = 0x10364    # star loop counter
ST_ACC = 0x10368    # scratch VRAM address
ST_SPC = 0x1036C    # RAM cell holding the initial stack pointer for r15
ST_STACK = 0x11800  # stack bottom (grows down, RAM is 0x10000..0x1FFFFF)


def stars_blob():
    """64 deterministic star records: x, y, signed speed, base hue."""
    import random
    rnd = random.Random(20251215)
    blob = []
    for i in range(ST_COUNT):
        x = rnd.randrange(256)
        y = rnd.randrange(255)
        sp = rnd.choice([1, 2, 3, 4, -1, -2, -3, -4])
        hue = 32 + (i * 24) // ST_COUNT  # rainbow 32..55
        for v in (x, y, sp & 0xFFFFFFFF, hue):
            blob += [(v >> 24) & 0xFF, (v >> 16) & 0xFF,
                     (v >> 8) & 0xFF, v & 0xFF]
    return blob


def program_stars():
    a = Asm()
    a.comment("stars: 64 stars drift across the screen with wrap-around, drawn")
    a.comment("one pixel at a time by a real CALL/RET subroutine. The frame loop")
    a.comment("streams the active star into fixed RAM cells with four self-modified")
    a.comment("load immediates, then: erase the star at its old position (MUL $255")
    a.comment("for the VRAM pitch), advance x by the signed speed, wrap it into")
    a.comment("0..255 with JN/CMP/JNC, draw at the new position. Every 256 frames")
    a.comment("the speed of every star is multiplied by 0xFFFFFFFF (MUL wrap flip)")
    a.comment("and the hue cycles (XOR with t >> 4). No HALT - runs forever.")
    a.comment("RAM cells: 0x10340+ x/y/speed/hue of the active star, 0x10350 zero,")
    a.comment("0x10354 t, 0x10358 dir, 0x1035C hue shift, 0x10360 scratch,")
    a.comment("0x10364 counter, 0x10368 address scratch, 0x1036C initial r15")
    a.emit("MOV_IMM", 0, ST_ZERO, cmt="constant-zero cell")
    a.emit("MOV_IMM", 0, ST_T)
    a.emit("MOV_IMM", 1, ST_DIR)
    a.emit("MOV_IMM", ST_STACK, ST_SPC, cmt="r15 cannot take an immediate directly:")
    a.emit("MOV_M2R", ST_SPC, 15, cmt="load the stack pointer through a RAM cell")
    a.label("st_frame")
    for k in range(4):  # star record cursor: one immediate per record field
        a.emit("MOV_IMM", ST_TABLE + 4 * k, f"sl{k}+1",
               cmt=f"reset the star stream (field {k})")
    a.emit("MOV_IMM", ST_TABLE, "st_wb+5", cmt="reset the x write-back cursor")
    a.emit("ADD_IMM", 1, ST_T)
    a.emit("MOV_M2M", ST_T, ST_SCR)
    a.emit("AND_IMM", 0xFF, ST_SCR)
    a.emit("CMP_IMM", 0, ST_SCR, cmt="t % 256 == 0 ?")
    a.emit("JNZ", "st_nodir")
    a.emit("MUL_IMM", 0xFFFFFFFF, ST_DIR, cmt="dir *= -1 (MUL wraps): warp time")
    a.label("st_nodir")
    a.emit("MOV_M2M", ST_T, ST_SHIFT, cmt="hue rotation = (t >> 4) & 0x1F")
    a.emit("SHR_IMM", 4, ST_SHIFT)
    a.emit("AND_IMM", 0x1F, ST_SHIFT)
    a.emit("MOV_IMM", ST_COUNT, ST_CNT)
    a.label("st_star")
    a.label("sl0")
    a.emit("MOV_M2M", ST_TABLE, ST_X, cmt="load the active star from its record")
    a.label("sl1")
    a.emit("MOV_M2M", ST_TABLE + 4, ST_Y)
    a.label("sl2")
    a.emit("MOV_M2M", ST_TABLE + 8, ST_SP)
    a.label("sl3")
    a.emit("MOV_M2M", ST_TABLE + 12, ST_COL)
    a.emit("XOR_M2M", ST_SHIFT, ST_COL, cmt="shimmer (stays inside 32..55)")
    a.emit("MUL_M2M", ST_DIR, ST_SP, cmt="apply the global direction to the speed")
    a.emit("CALL", "st_star_draw")
    a.label("st_wb")
    a.emit("MOV_M2M", ST_X, ST_TABLE,
           cmt="write the advanced x back into this star's record;")
    a.emit("ADD_IMM", 16, "st_wb+5", cmt="its destination immediate tracks the cursor")
    for k in range(4):
        a.emit("ADD_IMM", 16, f"sl{k}+1", cmt="advance the stream to the next star")
    a.emit("SUB_IMM", 1, ST_CNT)
    a.emit("JNZ", "st_star")
    a.emit("INT_")
    a.emit("JMP", "st_frame", cmt="endless frame loop (no HALT)")
    a.comment("--- subroutine: erase at (x, y), wrap-advance x, draw at (x, y) ---")
    a.label("st_star_draw")
    a.emit("MOV_M2M", ST_Y, ST_ACC, cmt="address of the current pixel =")
    a.emit("MUL_IMM", 255, ST_ACC, cmt="VRAM + 255*y + x (MUL does the pitch)")
    a.emit("ADD_IMM", VRAM, ST_ACC)
    a.emit("ADD_M2M", ST_X, ST_ACC)
    a.emit("MOV_M2M", ST_ACC, "st_erase+5", cmt="seed the erase store destination")
    a.label("st_erase")
    a.emit("MOV8_M2M", ST_ZERO, 0, cmt="erase the old pixel")
    a.emit("ADD_M2M", ST_SP, ST_X, cmt="x += signed speed")
    a.emit("JN", "st_wpos", cmt="negative -> wrap up by 256")
    a.emit("CMP_IMM", 255, ST_X, cmt="x > 255 (unsigned) ?")
    a.emit("JNC", "st_wneg", cmt="wrap down by 256")
    a.emit("JMP", "st_wend")
    a.label("st_wpos")
    a.emit("ADD_IMM", 256, ST_X)
    a.emit("JMP", "st_wend")
    a.label("st_wneg")
    a.emit("SUB_IMM", 256, ST_X)
    a.label("st_wend")
    a.comment("--- build the new pixel address directly inside the store immediate ---")
    a.emit("MOV_M2M", ST_Y, "st_draw+5", cmt="immediate := y")
    a.emit("MUL_IMM", 255, "st_draw+5", cmt="* 255 (self-modified multiply!)")
    a.emit("ADD_IMM", VRAM, "st_draw+5")
    a.emit("ADD_M2M", ST_X, "st_draw+5", cmt="+ new x")
    a.label("st_draw")
    a.emit("MOV8_M2M", ST_COL + 3, 0, cmt="draw the pixel")
    a.emit("RET_")
    return a


PLASMA_A = 0x3000   # wave table walked per pixel   (512 bytes, period 256)
PLASMA_B = 0x3200   # wave table walked per row     (1024 bytes, period 256)


def plasma_tables():
    """Two periodic wave tables, over-sampled so the pointers never wrap."""
    a = [int(round(48 + 32 * math.sin(2 * math.pi * i / 64))) for i in range(256)]
    b = [int(round(56 + 32 * math.sin(2 * math.pi * i / 128 + 0.9)
                  + 22 * math.sin(2 * math.pi * i / 32))) for i in range(256)]
    return (a * 2) + (b * 4)


def program_plasma():
    a = Asm()
    a.comment("plasma: color(x,y,f) = waveA[x+f] + waveB[y*2+f] + x + y (mod 256)")
    a.comment("there is no pointer dereference in this ISA, so both wave loads take")
    a.comment("their address as a patchable immediate that auto-increments")
    a.comment("the +x+y fold spreads the two waves over the whole VGA hue range")
    a.comment("Endless: the frame counter runs 0..255 forever (AND $0xFF wraps it")
    a.comment("at the tables' period 256), the frame loop never uses HALT.")
    a.comment("RAM cells: 0x10000 rows, 0x10004 cols, 0x10008 frame (mod 256),")
    a.comment("0x1000C pointer A, 0x10010 pointer B, 0x10014 VRAM row address,")
    a.comment("0x1001C y and 0x10020 x are byte cells: MOV8/ADD8 only touch the")
    a.comment("addressed byte, so a byte counter must never share a cell with ADD/SUB")
    a.emit("MOV_IMM", 0, 0x10008, cmt="frame = 0, free-running mod 256")
    a.label("p_frame")
    a.emit("MOV_IMM", PLASMA_A, 0x1000C)
    a.emit("ADD_M2M", 0x10008, 0x1000C, cmt="ptrA = waveA + frame")
    a.emit("MOV_IMM", PLASMA_B, 0x10010)
    a.emit("ADD_M2M", 0x10008, 0x10010, cmt="ptrB = waveB + frame")
    a.emit("MOV_IMM", VRAM, 0x10014)
    a.emit("MOV_IMM", FB, 0x10000, cmt="rows")
    a.emit("MOV8_IMM", 0, 0x1001C, cmt="y = 0 once per frame (byte cell)")
    a.label("p_row")
    a.emit("MOV_M2M", 0x1000C, "p_load+1", cmt="restart the column scan of waveA")
    a.emit("MOV_M2M", 0x10010, "p_bload+1", cmt="point the row load at waveB")
    a.label("p_bload")
    a.emit("MOV8_M2R", 0, 1, cmt="r1 = waveB value of this row")
    a.emit("MOV_M2M", 0x10014, "p_store+2", cmt="start of this row in VRAM")
    a.emit("MOV8_IMM", 0, 0x10020, cmt="x = 0 (byte cell)")
    a.emit("MOV_IMM", FB, 0x10004, cmt="cols")
    a.label("p_col")
    a.label("p_load")
    a.emit("MOV8_M2R", 0, 0, cmt="r0 = waveA[x + frame]")
    a.emit("ADD_IMM", 1, "p_load+1")
    a.emit("ADD8_R2R", 1, 0, cmt="r0 += waveB value of this row")
    a.emit("ADD8_M2R", 0x1001C, 0, cmt="r0 += y (constant within a row)")
    a.emit("ADD8_M2R", 0x10020, 0, cmt="r0 += x")
    a.emit("ADD8_IMM", 1, 0x10020, cmt="next x for the ADD8 above")
    a.label("p_store")
    a.emit("MOV8_R2M", 0, 0, cmt="store the palette index")
    a.emit("ADD_IMM", 1, "p_store+2")
    a.emit("SUB_IMM", 1, 0x10004)
    a.emit("JNZ", "p_col")
    a.emit("ADD8_IMM", 1, 0x1001C, cmt="next row: y += 1 (byte cell)")
    a.emit("ADD_IMM", 2, 0x10010, cmt="next row of waveB")
    a.emit("ADD_IMM", FB, 0x10014, cmt="next VRAM row")
    a.emit("SUB_IMM", 1, 0x10000)
    a.emit("JNZ", "p_row")
    a.emit("INT_")
    a.emit("ADD_IMM", 1, 0x10008, cmt="frame += 1")
    a.emit("AND_IMM", 0xFF, 0x10008, cmt="wrap at 256 = both tables' period")
    a.emit("JMP", "p_frame", cmt="endless frame loop (no HALT)")
    return a


# ---------------------------------------------------------------------------
# balls: several squares bouncing on an exact-grid path
# ---------------------------------------------------------------------------

BALL_SIDE = 15
BALL_FRAMES = 150
# x, y, dx, dy, palette color - every speed divides the 240 pixel run so a
# wall is always hit exactly, which is what the SUB+JNZ bound check needs.
BALLS = [
    (24, 48, 3, 4, 40),
    (96, 12, 4, 3, 36),
    (170, 120, 5, 6, 48),
    (60, 200, 6, 5, 44),
    (128, 72, 8, 4, 32),
]
BALL_SPAN = FB - BALL_SIDE   # 240


def program_balls():
    a = Asm()
    a.comment("balls: five colored squares bouncing over a dark blue field")
    a.comment("no multiply: every ball keeps its row offset 255*y in a cell and")
    a.comment("steps it with a stored 255*dy (negated on bounce), so the VRAM")
    a.comment("address is only two adds. The screen is cleared every frame.")
    a.comment("RAM: per ball k (base = 0x10000+32k) +0 x, +4 y, +8 dx, +12 dy,")
    a.comment("+16 255*y, +20 draw address, +24 255*dy (all 32 bit cells).")
    a.comment("8 bit values live in their own byte cells - MOV8/ADD8 only touch the")
    a.comment("addressed byte, so they must never share a cell with ADD/SUB:")
    a.comment("0x10114 background, 0x10120+4k ball color; scratch 0x100E0 zero,")
    a.comment("0x100E4 neg, 0x100E8 scratch/counter, 0x100EC rows, 0x100F0 cols,")
    a.comment("0x100F4 frames")
    a.emit("MOV8_IMM", 0x14, 0x10114, cmt="background color (dark blue)")
    a.emit("MOV_IMM", BALL_FRAMES, 0x100F4, cmt="frames")
    for k, (x, y, dx, dy, col) in enumerate(BALLS):
        assert (BALL_SPAN - x) % dx == 0 and (BALL_SPAN - y) % dy == 0, k
        base = 0x10000 + 32 * k
        a.emit("MOV_IMM", x, base, cmt=f"ball {k} x")
        a.emit("MOV_IMM", y, base + 4, cmt=f"ball {k} y")
        a.emit("MOV_IMM", dx, base + 8, cmt=f"ball {k} dx")
        a.emit("MOV_IMM", dy, base + 12, cmt=f"ball {k} dy")
        a.emit("MOV8_IMM", col, 0x10120 + 4 * k, cmt=f"ball {k} color (byte cell)")
        a.emit("MOV_IMM", 255 * y, base + 16, cmt=f"ball {k} 255*y")
        a.emit("MOV_IMM", 255 * dy, base + 24, cmt=f"ball {k} 255*dy")
        a.emit("MOV_IMM", VRAM + x + 255 * y, base + 20, cmt=f"ball {k} draw address")
    a.emit("MOV_IMM", 0, 0x100E0, cmt="constant zero")
    a.label("g_frame")
    a.comment("--- clear the screen (this is also the erase step) ---")
    a.emit("MOV8_M2R", 0x10114, 2, cmt="r2 = background")
    a.emit("MOV_IMM", VRAM, "g_clear+2")
    a.emit("MOV_IMM", NPIX, 0x100E8)
    a.label("g_clear")
    a.emit("MOV8_R2M", 2, VRAM)
    a.emit("ADD_IMM", 1, "g_clear+2")
    a.emit("SUB_IMM", 1, 0x100E8)
    a.emit("JNZ", "g_clear")
    for k, (_x, _y, _dx, _dy, _col) in enumerate(BALLS):
        base = 0x10000 + 32 * k
        a.comment(f"--- ball {k}: move, bounce, then draw ---")
        a.emit("ADD_M2M", base + 8, base, cmt="x += dx")
        a.emit("ADD_M2M", base + 12, base + 4, cmt="y += dy")
        a.emit("ADD_M2M", base + 24, base + 16, cmt="255*y += 255*dy")
        a.comment("bounce on x: flip dx when x == BALL_SPAN or x == 0")
        a.emit("MOV_M2M", base, 0x100E8)
        a.emit("SUB_IMM", BALL_SPAN, 0x100E8)
        a.emit("JNZ", f"g_x0{k}")
        a.emit("JMP", f"g_flipx{k}")
        a.label(f"g_x0{k}")
        a.emit("MOV_M2M", base, 0x100E8)
        a.emit("SUB_IMM", 0, 0x100E8)
        a.emit("JNZ", f"g_afterx{k}")
        a.label(f"g_flipx{k}")
        a.emit("MOV_M2M", 0x100E0, 0x100E4)
        a.emit("SUB_M2M", base + 8, 0x100E4, cmt="neg = 0 - dx")
        a.emit("MOV_M2M", 0x100E4, base + 8)
        a.label(f"g_afterx{k}")
        a.comment("bounce on y: flip dy *and* 255*dy")
        a.emit("MOV_M2M", base + 4, 0x100E8)
        a.emit("SUB_IMM", BALL_SPAN, 0x100E8)
        a.emit("JNZ", f"g_y0{k}")
        a.emit("JMP", f"g_flipy{k}")
        a.label(f"g_y0{k}")
        a.emit("MOV_M2M", base + 4, 0x100E8)
        a.emit("SUB_IMM", 0, 0x100E8)
        a.emit("JNZ", f"g_aftery{k}")
        a.label(f"g_flipy{k}")
        a.emit("MOV_M2M", 0x100E0, 0x100E4)
        a.emit("SUB_M2M", base + 12, 0x100E4, cmt="neg = 0 - dy")
        a.emit("MOV_M2M", 0x100E4, base + 12)
        a.emit("MOV_M2M", 0x100E0, 0x100E4)
        a.emit("SUB_M2M", base + 24, 0x100E4, cmt="neg = 0 - 255*dy")
        a.emit("MOV_M2M", 0x100E4, base + 24)
        a.label(f"g_aftery{k}")
        a.comment("point the store at the new top-left corner and draw the square")
        a.emit("MOV8_M2R", 0x10120 + 4 * k, 2, cmt="r2 = square color")
        a.emit("MOV_M2M", base, base + 20)
        a.emit("ADD_M2M", base + 16, base + 20, cmt="addr = x + 255*y")
        a.emit("ADD_IMM", VRAM, base + 20)
        a.emit("MOV_M2M", base + 20, f"g_store{k}+2")
        a.emit("MOV_IMM", BALL_SIDE, 0x100EC, cmt="rows")
        a.label(f"g_row{k}")
        a.emit("MOV_IMM", BALL_SIDE, 0x100F0, cmt="cols")
        a.label(f"g_col{k}")
        a.label(f"g_store{k}")
        a.emit("MOV8_R2M", 2, 0, cmt="store r2 (square color) at the patched address")
        a.emit("ADD_IMM", 1, f"g_store{k}+2")
        a.emit("SUB_IMM", 1, 0x100F0)
        a.emit("JNZ", f"g_col{k}")
        a.emit("ADD_IMM", 255 - BALL_SIDE, f"g_store{k}+2", cmt="next row of the square")
        a.emit("SUB_IMM", 1, 0x100EC)
        a.emit("JNZ", f"g_row{k}")
    a.emit("INT_")
    a.emit("SUB_IMM", 1, 0x100F4)
    a.emit("JNZ", "g_frame")
    a.emit("HALT_")
    return a


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "--font-preview":
        cols = dict(font_columns())
        art = [[(" " if ch == " " else "#" if (cols[ord(ch)][c] >> r) & 1 else ".")
                for c in range(GLYPH_W)] for ch in TEXT for r in range(GLYPH_H)]
        art = [art[i * GLYPH_H:(i + 1) * GLYPH_H] for i in range(len(TEXT))]
        print(f"Adafruit 5x7 glyphs for \"{TEXT}\":")
        print("  " + " ".join(f"'{ch}'" for ch in TEXT))
        for row in range(GLYPH_H):
            print("   " + " ".join("".join(g[row]) for g in art))
        return
    samples = [
        ("fill", program_fill(), None, None, 0, None),
        ("gradient", program_gradient(), None, None, 0, None),
        ("stripes", program_stripes(), None, None, 0, None),
        ("bouncy", program_bouncy(), None, None, 16, "animated"),
        ("hello", program_hello(), FONT_ADDR, font_blob(), 150, "animated"),
        ("plasma", program_plasma(), PLASMA_A, plasma_tables(), 25, "animated, endless"),
        ("balls", program_balls(), None, None, 16, "animated"),
        ("wave", program_wave(), WAVE_TABLE, wave_blob(), 33, "animated"),
        ("swirl", program_swirl(), None, None, 33, "animated, endless"),
        ("stars", program_stars(), ST_TABLE, stars_blob(), 33, "animated, endless"),
    ]
    out = []
    out.append("""/* GENERATED FILE - DO NOT EDIT BY HAND
 * Regenerate with: python3 tools/gen_samples.py > samples.h
 *
 * Sample programs for the CPU emulator (see docs/zalozenia.md).
 * Encoded with the instruction macros below; operand order matches the
 * encoding in cpu.c (source first, destination second).
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

/* Big endian 32 bit word, MSB first (matches fetch_32/write_32 in cpu.c) */
#define U32BE(v) \\
    (uint8_t)((uint32_t)(v) >> 24), (uint8_t)((uint32_t)(v) >> 16), \\
    (uint8_t)((uint32_t)(v) >> 8), (uint8_t)(v)

#define NOP_ 0x00,

/* MOV / MOV8 */
#define MOV_IMM(imm, dst)         0x01, U32BE(imm), U32BE(dst),
#define MOV_M2M(src, dst)         0x02, U32BE(src), U32BE(dst),
#define MOV_R2M(r, dst)           0x03, (uint8_t)(r), U32BE(dst),
#define MOV_M2R(src, r)           0x04, U32BE(src), (uint8_t)(r),
#define MOV_R2R(src, dst)         0x05, (uint8_t)(src), (uint8_t)(dst),
#define MOV8_IMM(imm, dst)        0x06, (uint8_t)(imm), U32BE(dst),
#define MOV8_M2M(src, dst)        0x07, U32BE(src), U32BE(dst),
#define MOV8_R2M(r, dst)          0x08, (uint8_t)(r), U32BE(dst),
#define MOV8_M2R(src, r)          0x09, U32BE(src), (uint8_t)(r),
#define MOV8_R2R(src, dst)        0x0A, (uint8_t)(src), (uint8_t)(dst),

/* jumps */
#define JMP(target)               0x10, U32BE(target),
#define JNZ(target)               0x11, U32BE(target),
#define JZ(target)                0x12, U32BE(target),
#define JC(target)                0x13, U32BE(target),
#define JNC(target)               0x14, U32BE(target),
#define JN(target)                0x15, U32BE(target),
#define JL(target)                0x16, U32BE(target),
#define JGE(target)               0x17, U32BE(target),

/* ADD / ADD8 */
#define ADD_IMM(imm, dst)         0x30, U32BE(imm), U32BE(dst),
#define ADD_M2M(src, dst)         0x31, U32BE(src), U32BE(dst),
#define ADD_R2M(r, dst)           0x32, (uint8_t)(r), U32BE(dst),
#define ADD_M2R(src, r)           0x33, U32BE(src), (uint8_t)(r),
#define ADD_R2R(src, dst)         0x34, (uint8_t)(src), (uint8_t)(dst),
#define ADD8_IMM(imm, dst)        0x35, (uint8_t)(imm), U32BE(dst),
#define ADD8_M2M(src, dst)        0x36, U32BE(src), U32BE(dst),
#define ADD8_R2M(r, dst)          0x37, (uint8_t)(r), U32BE(dst),
#define ADD8_M2R(src, r)          0x38, U32BE(src), (uint8_t)(r),
#define ADD8_R2R(src, dst)        0x39, (uint8_t)(src), (uint8_t)(dst),

/* SUB / SUB8 */
#define SUB_IMM(imm, dst)         0x40, U32BE(imm), U32BE(dst),
#define SUB_M2M(src, dst)         0x41, U32BE(src), U32BE(dst),
#define SUB_R2M(r, dst)           0x42, (uint8_t)(r), U32BE(dst),
#define SUB_M2R(src, r)           0x43, U32BE(src), (uint8_t)(r),
#define SUB_R2R(src, dst)         0x44, (uint8_t)(src), (uint8_t)(dst),
#define SUB8_IMM(imm, dst)        0x45, (uint8_t)(imm), U32BE(dst),
#define SUB8_M2M(src, dst)        0x46, U32BE(src), U32BE(dst),
#define SUB8_R2M(r, dst)          0x47, (uint8_t)(r), U32BE(dst),
#define SUB8_M2R(src, r)          0x48, U32BE(src), (uint8_t)(r),
#define SUB8_R2R(src, dst)        0x49, (uint8_t)(src), (uint8_t)(dst),

/* CMP: sets flags for (dst - src), never writes anything back */
#define CMP_IMM(imm, dst)         0x50, U32BE(imm), U32BE(dst),
#define CMP_M2M(src, dst)         0x51, U32BE(src), U32BE(dst),
#define CMP_R2M(r, dst)           0x52, (uint8_t)(r), U32BE(dst),
#define CMP_M2R(src, r)           0x53, U32BE(src), (uint8_t)(r),
#define CMP_R2R(src, dst)         0x54, (uint8_t)(src), (uint8_t)(dst),

/* bitwise logic: flags = Z/N of the result */
#define AND_IMM(imm, dst)         0x60, U32BE(imm), U32BE(dst),
#define AND_M2M(src, dst)         0x61, U32BE(src), U32BE(dst),
#define AND_R2M(r, dst)           0x62, (uint8_t)(r), U32BE(dst),
#define AND_M2R(src, r)           0x63, U32BE(src), (uint8_t)(r),
#define AND_R2R(src, dst)         0x64, (uint8_t)(src), (uint8_t)(dst),
#define OR_IMM(imm, dst)          0x70, U32BE(imm), U32BE(dst),
#define OR_M2M(src, dst)          0x71, U32BE(src), U32BE(dst),
#define OR_R2M(r, dst)            0x72, (uint8_t)(r), U32BE(dst),
#define OR_M2R(src, r)            0x73, U32BE(src), (uint8_t)(r),
#define OR_R2R(src, dst)          0x74, (uint8_t)(src), (uint8_t)(dst),
#define XOR_IMM(imm, dst)         0x80, U32BE(imm), U32BE(dst),
#define XOR_M2M(src, dst)         0x81, U32BE(src), U32BE(dst),
#define XOR_R2M(r, dst)           0x82, (uint8_t)(r), U32BE(dst),
#define XOR_M2R(src, r)           0x83, U32BE(src), (uint8_t)(r),
#define XOR_R2R(src, dst)         0x84, (uint8_t)(src), (uint8_t)(dst),
/* NOT imm, dst clears every bit set in imm (dst &= ~imm); same for src forms */
#define NOT_IMM(imm, dst)         0x90, U32BE(imm), U32BE(dst),
#define NOT_M2M(src, dst)         0x91, U32BE(src), U32BE(dst),
#define NOT_R2M(r, dst)           0x92, (uint8_t)(r), U32BE(dst),
#define NOT_M2R(src, r)           0x93, U32BE(src), (uint8_t)(r),
#define NOT_R2R(src, dst)         0x94, (uint8_t)(src), (uint8_t)(dst),

/* shifts: count = imm8 & 0x1F, logical (SHL fills zeros, SHR fills zeros) */
#define SHL_IMM(imm, dst)         0xA0, (uint8_t)(imm), U32BE(dst),
#define SHL_R(imm, r)             0xA1, (uint8_t)(imm), (uint8_t)(r),
#define SHR_IMM(imm, dst)         0xA2, (uint8_t)(imm), U32BE(dst),
#define SHR_R(imm, r)             0xA3, (uint8_t)(imm), (uint8_t)(r),

/* MUL: low 32 bit product; C/V set when the full 64 bit product != low half */
#define MUL_IMM(imm, dst)         0xB0, U32BE(imm), U32BE(dst),
#define MUL_M2M(src, dst)         0xB1, U32BE(src), U32BE(dst),
#define MUL_R2M(r, dst)           0xB2, (uint8_t)(r), U32BE(dst),
#define MUL_M2R(src, r)           0xB3, U32BE(src), (uint8_t)(r),

/* CALL pushes the return address (pc after CALL) at [r15] -= 4, RET pops it.
 * r15 must be initialized by the program, the stack grows down through RAM. */
#define CALL(target)              0xC0, U32BE(target),
#define RET_ 0xC1,

#define INT_  0xE0,
#define INT8(num) 0xE1, (uint8_t)(num),
#define HALT_ 0xF0,

typedef struct {
    const char *name;
    const uint8_t *code;        /* loaded at 0x0000 (pc starts here) */
    size_t code_len;
    const uint8_t *data;        /* optional data blob (NULL when unused) */
    uint32_t data_addr;
    size_t data_len;
    uint32_t frame_ms;          /* delay after every INT, 0 = none */
    uint8_t loop;               /* 1 = animated: host restarts the sample after HALT */
} Sample;
""")

    for name, asm, blob_addr, blob, frame_ms, kind in samples:
        size = asm.layout()
        out.append(f"/* {name} ({size} bytes{', ' + kind if kind else ''}) */")
        out.append(f"static const uint8_t {name}_code[] = {{")
        out.append(asm.render())
        out.append("};")
        if blob:
            if name == "hello":
                lines = render_font_blob()
            else:  # plain byte tables, 16 per line
                lines = "\n".join(
                    "\t" + ", ".join(f"0x{b:02X}" for b in blob[i:i + 16]) + ","
                    for i in range(0, len(blob), 16))
            out.append(f"static const uint8_t {name}_data[] = "
                       f"{{ /* {len(blob)} bytes loaded at 0x{blob_addr:05X} */")
            out.append(lines)
            out.append("};")
        out.append("")

    out.append("static const Sample SAMPLES[] = {")
    for name, _asm, blob_addr, blob, frame_ms, kind in samples:
        data = (f"{name}_data, 0x{blob_addr:05X}, sizeof({name}_data)"
                if blob else "NULL, 0, 0")
        loop = 1 if kind == "animated" else 0
        out.append(f"\t{{ \"{name}\", {name}_code, sizeof({name}_code), {data}, {frame_ms}, {loop} }},")
    out.append("};")
    out.append("")
    out.append("#define SAMPLE_COUNT (sizeof(SAMPLES) / sizeof(SAMPLES[0]))")
    out.append("#define DEFAULT_SAMPLE 4 /* hello */")

    print("\n".join(out))


if __name__ == "__main__":
    main()
