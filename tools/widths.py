#!/usr/bin/env python3
"""Writes src/util/widths.inc: how many columns of a terminal each character takes.

    tools/widths.py > src/util/widths.inc

Two columns for the characters East Asian Width calls wide or fullwidth (Chinese,
Japanese, Korean, most emoji); none for the marks that go on the character before
them, and for the invisible ones that only format the text. The rest takes one.
The tables are made from the Unicode data of the Python that runs this.
"""
import sys
import unicodedata


def ranges(wanted):
    found, start = [], None
    for c in range(0x110000):
        if wanted(c):
            if start is None:
                start = c
        elif start is not None:
            found.append((start, c - 1))
            start = None
    if start is not None:
        found.append((start, 0x10FFFF))
    return found


def zero(c):
    if 0x1160 <= c <= 0x11FF or 0xD7B0 <= c <= 0xD7FF:  # the parts of a Korean syllable after the first
        return True
    if c == 0xAD or 0x600 <= c <= 0x605 or c in (0x6DD, 0x70F, 0x8E2, 0x110BD, 0x110CD):  # they are seen
        return False
    return unicodedata.category(chr(c)) in ("Mn", "Me", "Cf")


def wide(c):
    return not zero(c) and unicodedata.east_asian_width(chr(c)) in ("W", "F")


def table(name, found):
    lines = [f"static const Range {name}[] = {{"]
    row = ""
    for a, b in found:
        item = f"{{0x{a:X}, 0x{b:X}}}, "
        if len(row) + len(item) > 100:
            lines.append("    " + row.rstrip())
            row = ""
        row += item
    if row:
        lines.append("    " + row.rstrip())
    lines.append("};")
    return "\n".join(lines)


# Letters that are not made of a letter and an accent, and signs with a plain look-alike.
# One character each: a terminal of ASCII keeps every column where it was.
OWN = {"ß": "s", "æ": "a", "Æ": "A", "œ": "o", "Œ": "O", "ø": "o", "Ø": "O", "đ": "d", "Đ": "D", "ð": "d", "Ð": "D",
       "ł": "l", "Ł": "L", "ı": "i", "þ": "p", "Þ": "P", "ħ": "h", "Ħ": "H", "ŋ": "n", "Ŋ": "N", "ĸ": "k",
       " ": " ", "¡": "!", "¿": "?", "ª": "a", "º": "o", "°": "o", "×": "x", "÷": "/", "«": "<", "»": ">",
       "¦": "|", "©": "c", "®": "r", "±": "+", "µ": "u", "¹": "1", "²": "2", "³": "3", "¼": "/", "½": "/", "¾": "/",
       "‐": "-", "‑": "-", "‒": "-", "–": "-", "—": "-", "―": "-", "‘": "'", "’": "'", "‚": "'", "‛": "'",
       "“": '"', "”": '"', "„": '"', "‟": '"', "′": "'", "″": '"', "‹": "<", "›": ">", "€": "E", "£": "L", "¥": "Y",
       "¢": "c", "§": "S", "¶": "P", "¬": "!", "¯": "-", "´": "'", "¨": '"', "¸": ",", "·": "."}


def fold(c):
    ch = chr(c)
    if ch in OWN:
        return OWN[ch]
    base = unicodedata.normalize("NFD", ch)[0]
    return base if base != ch and base.isascii() and base.isalpha() else None


def folds():
    lines, row = ["static const Fold FOLD[] = {"], ""
    for c in sorted(set(range(0xA0, 0x250)) | {ord(k) for k in OWN}):
        to = fold(c)
        if not to:
            continue
        item = "{0x%X, '%s'}, " % (c, "\\'" if to == "'" else to)
        if len(row) + len(item) > 100:
            lines.append("    " + row.rstrip())
            row = ""
        row += item
    lines.append("    " + row.rstrip())
    lines.append("};")
    return "\n".join(lines)


def compositions():
    """A letter of ASCII and one mark on it, as one character of Latin: what a
    terminal with a font of Latin shows, when it shows no marks."""
    lines, row = ["static const Compose COMPOSE[] = {"], ""
    found = []
    for c in range(0xC0, 0x250):
        parts = unicodedata.decomposition(chr(c)).split()
        if len(parts) == 2 and not parts[0].startswith("<") and int(parts[0], 16) < 0x80:
            found.append((int(parts[0], 16), int(parts[1], 16), c))
    for base, mark, whole in sorted(found):
        item = "{'%s', 0x%X, 0x%X}, " % (chr(base), mark, whole)
        if len(row) + len(item) > 100:
            lines.append("    " + row.rstrip())
            row = ""
        row += item
    lines.append("    " + row.rstrip())
    lines.append("};")
    return "\n".join(lines)


out = sys.stdout
out.write(f"/* Made by tools/widths.py from Unicode {unicodedata.unidata_version}: do not change by hand. */\n\n")
out.write(table("ZERO", ranges(zero)) + "\n\n")
out.write(table("WIDE", ranges(wide)) + "\n\n")
out.write(folds() + "\n\n")
out.write(compositions() + "\n")
