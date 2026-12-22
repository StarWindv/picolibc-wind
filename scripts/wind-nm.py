#!/usr/bin/env python
"""nm-like symbol lister for Wind RWINDOBJ objects and ar archives.

Supports the subset of `nm` options used by picolibc's build scripts:
`-g` (list external/exported symbols).
"""
from __future__ import annotations

import struct
import sys

OBJECT_MAGIC = b"RWINDOBJ"
OBJECT_HEADER_SIZE = 32
OBJECT_SECTION_ENTRY_SIZE = 56
OBJECT_SYMBOL_ENTRY_SIZE = 80
OBJECT_SYMBOL_UNDEFINED_SECTION = 0xFFFFFFFF

IMAGE_FLAG_READ = 0x1
IMAGE_FLAG_WRITE = 0x2
IMAGE_FLAG_EXECUTE = 0x4
IMAGE_FLAG_BSS = 0x8
OBJECT_SYMBOL_FLAG_EXPORTED = 0x1


def parse_ar(data: bytes) -> list[tuple[str, bytes]]:
    if not data.startswith(b"!<arch>\n"):
        return []
    members: list[tuple[str, bytes]] = []
    long_names = b""
    pos = 8
    while pos + 60 <= len(data):
        header = data[pos : pos + 60]
        pos += 60
        name_field = header[0:16].decode("latin1")
        size_field = header[48:58].decode("latin1").strip()
        if not size_field:
            break
        size = int(size_field, 10)
        body = data[pos : pos + size]
        pos += size
        if pos & 1:
            pos += 1
        if name_field.startswith("//"):
            long_names = body
            continue
        if name_field.startswith("/") and name_field[1:].strip().isdigit():
            offset = int(name_field[1:].strip(), 10)
            end = long_names.find(b"/\n", offset)
            if end < 0:
                end = long_names.find(b"\n", offset)
            name = long_names[offset:end].decode("latin1") if end >= 0 else ""
        else:
            name = name_field.strip()
            if name.endswith("/"):
                name = name[:-1]
            if name.startswith("#1/"):
                # BSD extended name: length follows the marker.
                try:
                    name_len = int(name[3:], 10)
                except ValueError:
                    name_len = 0
                name = body[:name_len].split(b"\0", 1)[0].decode("latin1")
                body = body[name_len:]
        members.append((name, body))
    return members


def parse_object(data: bytes) -> list[tuple[str, str, int]]:
    if len(data) < OBJECT_HEADER_SIZE or data[:8] != OBJECT_MAGIC:
        return []
    version, section_count, symbol_count, relocation_count = struct.unpack_from(
        "<IIII", data, 8
    )
    if version != 1:
        return []
    sections = []
    cursor = OBJECT_HEADER_SIZE
    for _ in range(section_count):
        name = data[cursor : cursor + 32].split(b"\0", 1)[0].decode(
            "latin1", errors="replace"
        )
        flags, alignment, size, data_offset = struct.unpack_from(
            "<IIQQ", data, cursor + 32
        )
        del alignment, size, data_offset
        sections.append((name, flags))
        cursor += OBJECT_SECTION_ENTRY_SIZE
    cursor += relocation_count * 40  # relocation table follows the symbol table
    symbols = []
    sym_cursor = OBJECT_HEADER_SIZE + section_count * OBJECT_SECTION_ENTRY_SIZE
    for _ in range(symbol_count):
        name = data[sym_cursor : sym_cursor + 64].split(b"\0", 1)[0].decode(
            "latin1", errors="replace"
        )
        section_index, flags, value = struct.unpack_from(
            "<IIQ", data, sym_cursor + 64
        )
        del value
        sym_cursor += OBJECT_SYMBOL_ENTRY_SIZE
        if section_index == OBJECT_SYMBOL_UNDEFINED_SECTION:
            continue
        if section_index >= len(sections):
            continue
        if not (flags & OBJECT_SYMBOL_FLAG_EXPORTED):
            continue
        _, section_flags = sections[section_index]
        if section_flags & IMAGE_FLAG_EXECUTE:
            kind = "T"
        elif section_flags & IMAGE_FLAG_BSS:
            kind = "B"
        elif section_flags & IMAGE_FLAG_WRITE:
            kind = "D"
        else:
            kind = "R"
        symbols.append((kind, name, 0))
    return symbols


def list_symbols(data: bytes) -> list[tuple[str, str, int]]:
    if data.startswith(b"!<arch>\n"):
        result: list[tuple[str, str, int]] = []
        for _name, body in parse_ar(data):
            result.extend(parse_object(body))
        return result
    return parse_object(data)


def main(argv: list[str]) -> int:
    args = argv[1:]
    if args and args[0] in ("--version", "-V"):
        print("wind-nm 1.0")
        return 0
    files = [a for a in args if not a.startswith("-")]
    for path in files:
        with open(path, "rb") as f:
            data = f.read()
        for kind, name, value in list_symbols(data):
            print(f"{value:016x} {kind} {name}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
