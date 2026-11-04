#!/usr/bin/env python3
"""Bake FONT_BOOK: Libron Latin + 29LT Adir Arabic (HarfBuzz-shaped, true metrics, 4-bit AA)."""
from pathlib import Path

import freetype
import uharfbuzz as hb
from PIL import Image, ImageChops, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
FONT_LATIN = ROOT / "assets" / "fonts" / "Libron-Regular.ttf"
FONT_ARAB = ROOT / "assets" / "fonts" / "29LTAdir-Regular.otf"
OUT = ROOT / "src" / "core" / "font_book.h"

LAT_W, H = 12, 18
LAT_BPR = (LAT_W + 7) // 8
PX_LAT, PX_AR = 13, 15
THRESH = 96

# One Adir bake per UI font size (1x, 1.5x, 2x) so glyphs are never resampled
AR_SCALES = [(1, 1), (3, 2), (2, 1)]
TATWEEL = "\u0640"
AR_BASES = list(range(0x0621, 0x064B))
LAMALEF_ALEFS = [0x0622, 0x0623, 0x0625, 0x0627]


def pack(img: Image.Image, width: int) -> list[int]:
    px = img.load()
    bpr = (width + 7) // 8
    out = []
    for y in range(H):
        bits = 0
        for x in range(width):
            if px[x, y] >= THRESH:
                bits |= 1 << x
        for b in range(bpr):
            out.append((bits >> (8 * b)) & 0xFF)
    return out


def fit(cropped: Image.Image, width: int) -> Image.Image:
    out = Image.new("L", (width, H), 0)
    cw, ch = cropped.size
    if cw < 1 or ch < 1:
        return out
    if cw > width or ch > H:
        scale = min(width / cw, H / ch)
        nw = max(1, int(round(cw * scale)))
        nh = max(1, int(round(ch * scale)))
        cropped = cropped.resize((nw, nh), Image.Resampling.LANCZOS)
        cw, ch = cropped.size
    out.paste(cropped, (max(0, (width - cw) // 2), max(0, H - ch - 1)))
    return out


def render_latin(ch: str, font: ImageFont.FreeTypeFont) -> list[int]:
    canvas = Image.new("L", (LAT_W * 4, H * 3), 0)
    ImageDraw.Draw(canvas).text((LAT_W, H // 3), ch, font=font, fill=255)
    bbox = canvas.getbbox()
    if not bbox:
        return [0] * (H * LAT_BPR)
    return pack(fit(canvas.crop(bbox), LAT_W), LAT_W)


class Glyph:
    """Ink bitmap relative to pen origin on the baseline."""

    def __init__(self, img: Image.Image | None, left: int, top: int, adv: int):
        self.img, self.left, self.top, self.adv = img, left, top, adv


class AdirBaker:
    def __init__(self, path: Path, px: float):
        self.px26 = int(round(px * 64))
        self.font = hb.Font(hb.Face(hb.Blob.from_file_path(str(path))))
        self.font.scale = (self.px26, self.px26)
        self.ft = freetype.Face(str(path))
        self.ft.set_char_size(self.px26)

    def shape(self, text: str):
        buf = hb.Buffer()
        buf.add_str(text)
        buf.guess_segment_properties()
        hb.shape(self.font, buf)
        return list(zip(buf.glyph_infos, buf.glyph_positions))

    def composite(self, text: str, clusters: set[int]) -> Glyph:
        """Render glyphs of `text` whose cluster is in `clusters`, exactly as HarfBuzz positions them."""
        canvas = Image.new("L", (self.px26 // 8, self.px26 // 8), 0)
        ox, oy = canvas.width // 4, canvas.height // 2
        pen = 0
        for info, pos in self.shape(text):
            if info.cluster not in clusters:
                continue
            vec = freetype.Vector(pen + pos.x_offset, pos.y_offset)
            self.ft.set_transform(freetype.Matrix(0x10000, 0, 0, 0x10000), vec)
            self.ft.load_glyph(info.codepoint, freetype.FT_LOAD_RENDER | freetype.FT_LOAD_NO_HINTING)
            slot = self.ft.glyph
            bm = slot.bitmap
            if bm.width and bm.rows:
                src = Image.new("L", (bm.width, bm.rows), 0)
                data = bytes(bm.buffer)
                for row in range(bm.rows):
                    line = data[row * bm.pitch : row * bm.pitch + bm.width]
                    src.paste(Image.frombytes("L", (bm.width, 1), line), (0, row))
                dst = (ox + slot.bitmap_left, oy - slot.bitmap_top)
                region = canvas.crop((*dst, dst[0] + bm.width, dst[1] + bm.rows))
                canvas.paste(ImageChops.lighter(region, src), dst)
            pen += pos.x_advance
        adv = int(round(pen / 64))
        bbox = canvas.getbbox()
        if not bbox:
            return Glyph(None, 0, 0, adv)
        return Glyph(canvas.crop(bbox), bbox[0] - ox, oy - bbox[1], adv)

    def letter_forms(self, cp: int) -> list[Glyph]:
        """[iso, final, initial, medial] picked from real Adir contextual shaping."""
        c = chr(cp)
        if cp == 0x0640:
            g = self.composite(c, {0})
            return [g, g, g, g]
        return [
            self.composite(c, {0}),
            self.composite(TATWEEL + c, {1}),
            self.composite(c + TATWEEL, {0}),
            self.composite(TATWEEL + c + TATWEEL, {1}),
        ]

    def lamalef(self, alef: int) -> list[Glyph]:
        s = "\u0644" + chr(alef)
        return [self.composite(s, {0, 1}), self.composite(TATWEEL + s, {1, 2})]

    def single(self, cp: int) -> Glyph:
        return self.composite(chr(cp), {0})


def bake_arabic(px: float) -> list[Glyph]:
    """Glyph order must match ADIR_* indices in gfx.c."""
    baker = AdirBaker(FONT_ARAB, px)
    glyphs: list[Glyph] = []
    for cp in AR_BASES:
        glyphs += baker.letter_forms(cp)
    for alef in LAMALEF_ALEFS:
        glyphs += baker.lamalef(alef)
    glyphs += [baker.single(0x0660 + d) for d in range(10)]
    # comma, semi, qmark, then ASCII ()-+ for Hijri offset (Adir-aligned)
    glyphs += [baker.single(cp) for cp in (0x060C, 0x061B, 0x061F, 0x0028, 0x0029, 0x002D, 0x002B)]
    return glyphs


def pack4(img: Image.Image) -> list[int]:
    """4-bit alpha, rows padded to whole bytes, low nibble = left pixel."""
    px = img.load()
    out = []
    for y in range(img.height):
        for x in range(0, img.width, 2):
            lo = (px[x, y] + 8) // 17
            hi = (px[x + 1, y] + 8) // 17 if x + 1 < img.width else 0
            out.append(lo | (hi << 4))
    return out


def fmt(data: list[int]) -> str:
    return "{" + ",".join(f"0x{b:02X}" for b in data) + "}"


def main() -> None:
    if not FONT_LATIN.is_file() or not FONT_ARAB.is_file():
        raise SystemExit(f"Need:\n  {FONT_LATIN}\n  {FONT_ARAB}")

    latin_f = ImageFont.truetype(str(FONT_LATIN), PX_LAT)
    latin = [render_latin(chr(c), latin_f) for c in range(32, 128)]

    sizes = []
    for num, den in AR_SCALES:
        glyphs = bake_arabic(PX_AR * num / den)
        cell_h = H * num // den
        below = max((g.img.height - g.top for g in glyphs if g.img), default=0)
        above = max((g.top for g in glyphs if g.img), default=0)
        # Never clip ascenders; descenders may spill into the line gap (gfx_line_h adds 4px)
        baseline = max(above, cell_h - below)
        if baseline + below > cell_h:
            print(f"note: {num}/{den}x Arabic descends {baseline + below - cell_h}px below the cell")
        sizes.append((cell_h, baseline, glyphs))

    bits: list[int] = []
    rows = []
    for cell_h, baseline, glyphs in sizes:
        entries = []
        for g in glyphs:
            if g.img:
                entries.append(f"{{{len(bits)},{g.left},{g.top},{g.img.width},{g.img.height},{g.adv}}}")
                bits += pack4(g.img)
            else:
                entries.append(f"{{0,0,0,0,0,{g.adv}}}")
        rows.append(entries)

    n_glyphs = len(sizes[0][2])
    lines = [
        "#ifndef POCKETPIP_FONT_BOOK_H",
        "#define POCKETPIP_FONT_BOOK_H",
        "/* Generated by tools/gen_font_book.py — Libron Latin + 29LT Adir Arabic. */",
        f"#define FONT_BOOK_H {H}",
        f"#define FONT_BOOK_LAT_W {LAT_W}",
        f"#define FONT_BOOK_LAT_BPR {LAT_BPR}",
        f"#define FONT_BOOK_LAT_BYTES (FONT_BOOK_H * FONT_BOOK_LAT_BPR)",
        "",
        "static const unsigned char FONT_BOOK_LATIN[96][FONT_BOOK_LAT_BYTES] = {",
    ]
    for i, g in enumerate(latin):
        ch = 32 + i
        name = chr(ch) if 32 <= ch < 127 else "?"
        lines.append(f"    {fmt(g)}, /* {ch} {name!r} */")
    lines += [
        "};",
        "",
        "/* Adir glyph: ink bitmap offset from pen (left) and baseline (top, up = +). */",
        "typedef struct { unsigned off; signed char left, top; unsigned char w, h, adv; } AdirGlyph;",
        f"#define ADIR_SIZES {len(sizes)}",
        f"#define ADIR_GLYPHS {n_glyphs}",
        "/* Glyph order: 42 letters x [iso,fina,init,medi], 4 lam-alef x [iso,fina], 10 digits,",
        " * comma, semi, qmark, (, ), -, + */",
        "#define ADIR_LAMALEF (42 * 4)",
        "#define ADIR_DIGIT (ADIR_LAMALEF + 8)",
        "#define ADIR_COMMA (ADIR_DIGIT + 10)",
        "#define ADIR_SEMI (ADIR_COMMA + 1)",
        "#define ADIR_QMARK (ADIR_SEMI + 1)",
        "#define ADIR_LPAREN (ADIR_QMARK + 1)",
        "#define ADIR_RPAREN (ADIR_LPAREN + 1)",
        "#define ADIR_MINUS (ADIR_RPAREN + 1)",
        "#define ADIR_PLUS (ADIR_MINUS + 1)",
        f"static const unsigned char ADIR_BASELINE[ADIR_SIZES] = {{{','.join(str(s[1]) for s in sizes)}}};",
        "static const AdirGlyph ADIR_GLYPH[ADIR_SIZES][ADIR_GLYPHS] = {",
    ]
    for entries in rows:
        lines.append("    {")
        for i in range(0, len(entries), 8):
            lines.append("        " + ",".join(entries[i : i + 8]) + ",")
        lines.append("    },")
    lines += ["};", "", "/* 4-bit alpha, rows padded to bytes, low nibble = left pixel */",
              f"static const unsigned char ADIR_BITS[{len(bits)}] = {{"]
    for i in range(0, len(bits), 32):
        lines.append("    " + ",".join(f"0x{b:02X}" for b in bits[i : i + 32]) + ",")
    lines += ["};", "", "#endif"]
    OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Wrote {OUT} ({OUT.stat().st_size} bytes, Arabic {len(bits)} bytes)")


if __name__ == "__main__":
    main()
