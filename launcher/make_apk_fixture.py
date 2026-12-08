#!/usr/bin/env python3
"""Build a tiny APK fixture with a binary manifest, resource table and PNG icon."""
import struct
import sys
import zipfile
import zlib
from pathlib import Path

def chunk(kind: int, body: bytes) -> bytes:
    return struct.pack("<HHI", kind, 8, len(body) + 8) + body

def string_pool(strings):
    encoded = []
    offsets = []
    for value in strings:
        raw = value.encode("utf-8")
        offsets.append(sum(len(x) for x in encoded))
        encoded.append(bytes([len(value), len(raw)]) + raw + b"\0")
    strings_blob = b"".join(encoded)
    header_size = 28
    strings_start = header_size + 4 * len(strings)
    total = strings_start + len(strings_blob)
    header = struct.pack("<HHIIIIII", 0x0001, header_size, total,
                         len(strings), 0, 0x100, strings_start, 0)
    return header + b"".join(struct.pack("<I", x) for x in offsets) + strings_blob

def manifest_binary():
    strings = ["manifest", "application", "label", "icon", "Demo Game"]
    pool = string_pool(strings)
    attrs = b"".join([
        struct.pack("<IIIHBBI", 0xFFFFFFFF, 2, 4, 8, 0, 0x03, 4),
        struct.pack("<IIIHBBI", 0xFFFFFFFF, 3, 0xFFFFFFFF, 8, 0, 0x01, 0x7F020000),
    ])
    attr_ext = struct.pack("<IIHHHHHH", 0xFFFFFFFF, 1, 20, 20, 2, 0, 0, 0)
    element_body = struct.pack("<II", 1, 0xFFFFFFFF) + attr_ext + attrs
    element = chunk(0x0102, element_body)
    element = struct.pack("<HHI", 0x0102, 16, len(element_body) + 16) + element_body
    total = 8 + len(pool) + len(element)
    return struct.pack("<HHI", 0x0003, 8, total) + pool + element

def resource_type(type_id: int, string_index: int) -> bytes:
    header_size = 24
    entries_start = header_size + 4
    entry = struct.pack("<HHI", 8, 0, 0) + struct.pack("<HBBI", 8, 0, 0x03, string_index)
    size = header_size + 4 + len(entry)
    config = struct.pack("<I", 4)
    header = struct.pack("<HHIBB HII", 0x0201, header_size, size,
                         type_id, 0, 0, 1, entries_start)
    return header + config + struct.pack("<I", 0) + entry

def resources_binary():
    strings = ["Demo Game", "res/mipmap-xxxhdpi-v4/ic_launcher.png"]
    pool = string_pool(strings)
    types = resource_type(1, 0) + resource_type(2, 1)
    package_id = 0x7F
    package_name = "com.example.darkloadertest".encode("utf-16le")
    package_name = package_name + b"\0" * (256 - len(package_name))
    header_size = 288
    package_size = header_size + len(types)
    package_header = struct.pack("<HHII", 0x0200, header_size, package_size, package_id)
    package_header += package_name
    package_header += struct.pack("<IIIII", 0, 0, 0, 0, 0)
    package = package_header + types
    total = 12 + len(pool) + len(package)
    root = struct.pack("<HHII", 0x0002, 12, total, 1)
    return root + pool + package

def png_icon():
    def png_chunk(name: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data) & 0xFFFFFFFF)
    width = height = 2
    raw = b"".join([b"\0" + bytes([255, 120, 30, 255] * width) for _ in range(height)])
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr) +
            png_chunk(b"IDAT", zlib.compress(raw)) + png_chunk(b"IEND", b""))

def main():
    target = Path(sys.argv[1])
    target.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(target, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("AndroidManifest.xml", manifest_binary())
        zf.writestr("resources.arsc", resources_binary())
        zf.writestr("res/mipmap-xxxhdpi-v4/ic_launcher.png", png_icon())

if __name__ == "__main__":
    main()
