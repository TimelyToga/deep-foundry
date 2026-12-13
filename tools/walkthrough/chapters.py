"""Set the MP4 chapter language for automatic selection by AVFoundation."""
from mmap import mmap
from pathlib import Path
from struct import unpack_from
from sys import argv


def children(data, bounds, name):
    start, end = bounds
    while start + 8 <= end:
        size, kind = unpack_from(">I4s", data, start)
        header = 8
        if size == 1:
            size = unpack_from(">Q", data, start+8)[0]
            header = 16
        if not size:
            size = end - start
        if size < header or start + size > end:
            raise ValueError(f"Invalid {kind} box at {start}")
        if kind == name:
            yield start + header, start + size
        start += size


def chapter_language(data):
    # The recorder emits exactly one text track, referenced by the picture
    # and sound tracks as their chapter list. No samples need to be changed.
    movie, = children(data, (0, len(data)), b"moov")
    for track in children(data, movie, b"trak"):
        media, = children(data, track, b"mdia")
        (handler, _), = children(data, media, b"hdlr")
        if data[handler+8:handler+12] != b"text":
            continue
        (header, end), = children(data, media, b"mdhd")
        offset = header + {0: 20, 1: 32}[data[header]]
        if offset + 4 > end:
            raise ValueError("Incomplete media header")
        yield offset


for name in argv[1:]:
    with Path(name).open("r+b") as f, mmap(f.fileno(), 0) as data:
        at, = chapter_language(data)
        # ISO 639-2 "eng", encoded as three 5-bit letters in the mdhd field.
        data[at:at+2] = ((5 << 10) | (14 << 5) | 7).to_bytes(2, "big")
