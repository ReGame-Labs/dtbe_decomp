#!/usr/bin/env python3
"""Turn the Japanese text of a preprocessed C or C++ file's string literals into Shift JIS escapes.

The sources are UTF-8, so their literals can show the game's text as it reads ("たまいれゲーム"); the game
has it in Shift JIS. cc1 2.95 copies a literal's bytes as they are, and a Shift JIS character whose second
byte is 0x5C ('\\', as in ソ) would end in an escape, so each non-ASCII character becomes its Shift JIS
bytes as three-digit octal escapes (ソ is "\\203\\134"). Literals with ASCII only, comments (gone after
the preprocessor) and the rest of the file stay as they are.

usage: sjis_literals.py <file.i>   (rewrites the file in place when it has non-ASCII text)
"""

import sys


def escape(literal: str) -> str:
    """The literal with each non-ASCII character as its Shift JIS bytes in octal escapes"""
    return "".join(
        c if ord(c) < 0x80 else "".join(f"\\{b:03o}" for b in c.encode("shift_jis")) for c in literal
    )


def convert(text: str) -> str:
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c not in "\"'":
            out.append(c)
            i += 1
            continue
        # a string or character literal: up to the closing quote, past escapes
        j = i + 1
        while j < n and text[j] != c and text[j] != "\n":
            j += 2 if text[j] == "\\" else 1
        out.append(escape(text[i : j + 1]))
        i = j + 1
    return "".join(out)


def main() -> None:
    path = sys.argv[1]
    with open(path, encoding="utf-8") as f:
        text = f.read()
    if text.isascii():
        return
    with open(path, "w", encoding="ascii") as f:
        f.write(convert(text))


if __name__ == "__main__":
    main()
