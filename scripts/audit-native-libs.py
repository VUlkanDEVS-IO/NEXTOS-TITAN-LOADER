#!/usr/bin/env python3
"""Read-only ELF dependency/JNI audit for APK/XAPK native libraries."""
import argparse
import io
import json
import struct
import sys
import zipfile
from pathlib import Path

EM_ARM = 40
ET_DYN = 3
PT_LOAD = 1
PT_DYNAMIC = 2
DT_NULL, DT_NEEDED, DT_HASH, DT_STRTAB, DT_SYMTAB = 0, 1, 4, 5, 6
DT_STRSZ, DT_SYMENT, DT_SONAME, DT_GNU_HASH = 10, 11, 14, 0x6FFFFEF5
EF_ARM_ABI_FLOAT_SOFT = 0x200
EF_ARM_ABI_FLOAT_HARD = 0x400
SYSTEM_LIBS = {
    "libc.so", "libm.so", "libdl.so", "liblog.so", "libandroid.so",
    "libEGL.so", "libGLESv1_CM.so", "libGLESv2.so", "libjnigraphics.so",
    "libz.so", "libstdc++.so", "libOpenSLES.so", "libmediandk.so",
    "libvulkan.so", "libcamera2ndk.so", "libaaudio.so",
}


def parse_elf32(data, name="<memory>"):
    if len(data) < 52 or data[:4] != b"\x7fELF":
        raise ValueError(f"{name}: invalid ELF header")
    if data[4] != 1 or data[5] != 1:
        raise ValueError(f"{name}: expected ELF32 little-endian")
    e_type, machine = struct.unpack_from("<HH", data, 16)
    e_phoff = struct.unpack_from("<I", data, 28)[0]
    e_flags = struct.unpack_from("<I", data, 36)[0]
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 42)
    if machine != EM_ARM or e_type != ET_DYN:
        raise ValueError(f"{name}: expected ARM ET_DYN (machine={machine}, type={e_type})")
    if e_phentsize != 32 or e_phoff + e_phentsize * e_phnum > len(data):
        raise ValueError(f"{name}: invalid program-header table")

    loads, dynamic = [], None
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, _, p_filesz, _, _, _ = struct.unpack_from("<IIIIIIII", data, off)
        if p_type == PT_LOAD:
            loads.append((p_vaddr, p_offset, p_filesz))
        elif p_type == PT_DYNAMIC:
            dynamic = (p_offset, struct.unpack_from("<I", data, off + 16)[0])

    def vaddr_to_offset(addr):
        for vaddr, offset, filesz in loads:
            if vaddr <= addr < vaddr + filesz:
                return offset + addr - vaddr
        raise ValueError(f"{name}: unmapped ELF virtual address 0x{addr:x}")

    tags = []
    if dynamic:
        off, size = dynamic
        if off + size > len(data):
            raise ValueError(f"{name}: dynamic segment outside file")
        for pos in range(off, off + size - 7, 8):
            tag, value = struct.unpack_from("<II", data, pos)
            if tag == DT_NULL:
                break
            tags.append((tag, value))
    tag_map = dict(tags)
    strings = b""
    if DT_STRTAB in tag_map and DT_STRSZ in tag_map:
        so = vaddr_to_offset(tag_map[DT_STRTAB])
        strings = data[so:so + tag_map[DT_STRSZ]]

    def cstr(index):
        if index >= len(strings):
            return "<bad-string-index>"
        end = strings.find(b"\0", index)
        if end < 0:
            end = len(strings)
        return strings[index:end].decode("utf-8", "replace")

    needed = [cstr(value) for tag, value in tags if tag == DT_NEEDED]
    soname = cstr(tag_map[DT_SONAME]) if DT_SONAME in tag_map else None
    sym_count = None
    if DT_HASH in tag_map:
        h = vaddr_to_offset(tag_map[DT_HASH])
        if h + 8 <= len(data):
            _, sym_count = struct.unpack_from("<II", data, h)
    elif DT_GNU_HASH in tag_map:
        h = vaddr_to_offset(tag_map[DT_GNU_HASH])
        nbuckets, symoffset, bloom_size, _ = struct.unpack_from("<IIII", data, h)
        buckets_off = h + 16 + bloom_size * 4
        chains_off = buckets_off + nbuckets * 4
        max_symbol = symoffset - 1
        for i in range(nbuckets):
            bucket = struct.unpack_from("<I", data, buckets_off + i * 4)[0]
            if bucket < symoffset:
                continue
            index = bucket
            while True:
                chain_off = chains_off + (index - symoffset) * 4
                if chain_off + 4 > len(data):
                    raise ValueError(f"{name}: malformed GNU hash chain")
                chain = struct.unpack_from("<I", data, chain_off)[0]
                max_symbol = max(max_symbol, index)
                if chain & 1:
                    break
                index += 1
                if index - symoffset > 2_000_000:
                    raise ValueError(f"{name}: unreasonable GNU hash chain")
        sym_count = max_symbol + 1

    undefined, defined, jni = [], [], []
    if sym_count is not None and DT_SYMTAB in tag_map and tag_map.get(DT_SYMENT, 16) == 16:
        symoff = vaddr_to_offset(tag_map[DT_SYMTAB])
        for i in range(min(sym_count, 2_000_000)):
            pos = symoff + i * 16
            if pos + 16 > len(data):
                raise ValueError(f"{name}: dynamic symbol table outside file")
            st_name = struct.unpack_from("<I", data, pos)[0]
            st_info = data[pos + 12]
            st_shndx = struct.unpack_from("<H", data, pos + 14)[0]
            symbol = cstr(st_name)
            if not symbol or symbol.startswith("<bad-"):
                continue
            if st_shndx == 0:
                undefined.append(symbol)
            else:
                if (st_info >> 4) in (1, 2):  # STB_GLOBAL or STB_WEAK
                    defined.append(symbol)
                if symbol.startswith("Java_") or symbol in ("JNI_OnLoad", "JNI_OnUnload"):
                    jni.append(symbol)

    float_abi = "hard" if e_flags & EF_ARM_ABI_FLOAT_HARD else (
        "soft" if e_flags & EF_ARM_ABI_FLOAT_SOFT else "unspecified"
    )
    return {
        "name": name,
        "size": len(data),
        "elf": "ELF32 little-endian ARM ET_DYN",
        "machine": machine,
        "e_flags": f"0x{e_flags:08x}",
        "eabi_version": (e_flags >> 24) & 0xFF,
        "float_abi_flag": float_abi,
        "soname": soname,
        "needed": needed,
        "dynsym_count": sym_count,
        "undefined_symbol_count": len(undefined),
        "undefined_symbols": sorted(set(undefined)),
        "undefined_symbol_occurrences": sorted(undefined),
        "defined_symbol_count": len(set(defined)),
        "defined_symbols": sorted(set(defined)),
        "jni_exports": sorted(set(jni)),
    }


def inspect_archive(path, abi):
    path = Path(path)
    result = {"file": str(path), "abi": abi, "libraries": [], "errors": []}
    with zipfile.ZipFile(path) as outer:
        if path.suffix.lower() == ".apk":
            apk_items = [(path.name, path.read_bytes())]
        else:
            apk_items = [(n, outer.read(n)) for n in outer.namelist()
                         if n.lower().endswith(".apk")]
    for apk_name, raw in apk_items:
        try:
            with zipfile.ZipFile(io.BytesIO(raw)) as apk:
                for entry in apk.namelist():
                    if not entry.endswith(".so") or f"/{abi}/" not in entry:
                        continue
                    try:
                        result["libraries"].append(parse_elf32(apk.read(entry), entry))
                    except Exception as exc:
                        result["errors"].append(f"{apk_name}:{entry}: {exc}")
        except Exception as exc:
            result["errors"].append(f"{apk_name}: {exc}")
    names = {Path(x["name"]).name for x in result["libraries"]}
    for lib in result["libraries"]:
        lib["internal_dependencies"] = [x for x in lib["needed"] if x in names]
        lib["android_platform_dependencies"] = [
            x for x in lib["needed"] if x in SYSTEM_LIBS
        ]
        lib["other_unresolved_dependencies"] = [
            x for x in lib["needed"]
            if x not in names and x not in SYSTEM_LIBS
        ]
    result["library_count"] = len(result["libraries"])
    return result


def self_test():
    header = bytearray(52)
    header[:6] = b"\x7fELF\x01\x01"
    struct.pack_into("<HH", header, 16, ET_DYN, EM_ARM)
    struct.pack_into("<I", header, 36, 0x05000200)
    struct.pack_into("<HH", header, 42, 32, 0)
    parsed = parse_elf32(bytes(header), "synthetic.so")
    assert parsed["float_abi_flag"] == "soft"
    assert parsed["eabi_version"] == 5
    try:
        parse_elf32(b"not-elf")
    except ValueError:
        pass
    else:
        raise AssertionError("invalid ELF accepted")
    print("Native ELF auditor self-test: PASS")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", nargs="?")
    parser.add_argument("--abi", default="armeabi-v7a")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return 0
    if not args.file:
        parser.error("provide an APK/XAPK/APKM file or --self-test")
    report = inspect_archive(args.file, args.abi)
    if args.json:
        print(json.dumps(report, indent=2, ensure_ascii=False))
    else:
        print(f"Native libraries found: {report['library_count']}")
        for lib in report["libraries"]:
            print(f"\n{lib['name']} [{lib['elf']}] flags={lib['e_flags']} float={lib['float_abi_flag']}")
            print("  NEEDED:", ", ".join(lib["needed"]) or "(none)")
            print("  Internal:", ", ".join(lib["internal_dependencies"]) or "(none)")
            print("  Android platform:", ", ".join(lib["android_platform_dependencies"]) or "(none)")
            print("  Undefined symbols:", lib["undefined_symbol_count"])
            print("  JNI exports:", ", ".join(lib["jni_exports"]) or "(none detected)")
        for error in report["errors"]:
            print("ERROR:", error)
    return 1 if report["errors"] else 0


if __name__ == "__main__":
    sys.exit(main())
