#!/usr/bin/env python3
"""Read-only APK/XAPK/APKM structure and native ABI auditor. No APK is modified."""
import argparse
import hashlib
import json
import re
import struct
import sys
import zipfile
from pathlib import Path

ABI_NAMES = {
    40: "armeabi-v7a (ARM32)",
    183: "arm64-v8a (AArch64)",
    3: "x86",
    62: "x86_64",
}
APK_EXTS = (".apk",)
ARCHIVE_EXTS = (".xapk", ".apkm", ".zip")


def elf_info(data):
    if len(data) < 20 or data[:4] != b"\x7fELF":
        return {"valid_elf": False, "reason": "not an ELF shared object"}
    elf_class = {1: "ELF32", 2: "ELF64"}.get(data[4], "unknown")
    endian = {1: "<", 2: ">"}.get(data[5])
    if not endian:
        return {"valid_elf": False, "reason": "unknown ELF byte order"}
    machine = struct.unpack(endian + "H", data[18:20])[0]
    return {
        "valid_elf": True,
        "class": elf_class,
        "byte_order": "little" if endian == "<" else "big",
        "machine": machine,
        "architecture": ABI_NAMES.get(machine, "unknown ELF machine"),
    }


def inspect_apk_bytes(name, raw):
    report = {"name": name, "size": len(raw), "sha256": hashlib.sha256(raw).hexdigest()}
    try:
        import io
        zf = zipfile.ZipFile(io.BytesIO(raw))
        names = zf.namelist()
    except Exception as exc:
        report["error"] = "invalid ZIP/APK: " + str(exc)
        return report
    report["manifest_present"] = "AndroidManifest.xml" in names
    dex = sorted(n for n in names if re.fullmatch(r"classes(?:[2-9][0-9]*)?\.dex", n))
    report["dex_files"] = []
    for item in dex:
        head = zf.read(item)[:8]
        report["dex_files"].append({
            "name": item,
            "magic": head[:4].decode("ascii", "replace"),
            "version": head[4:7].decode("ascii", "replace") if head.startswith(b"dex\n") else "invalid",
        })
    libs = []
    for item in names:
        if not item.startswith("lib/") or not item.endswith(".so"):
            continue
        parts = item.split("/")
        if len(parts) != 3:
            continue
        data = zf.read(item)[:64]
        entry = {"path": item, "abi_directory": parts[1]}
        entry.update(elf_info(data))
        libs.append(entry)
    report["native_libraries"] = libs
    report["abi_directories"] = sorted({x["abi_directory"] for x in libs})
    report["native_library_count"] = len(libs)
    report["notes"] = [
        "Presence of AndroidManifest.xml is not proof that the manifest is valid or that the package can run.",
        "ABI directories are reported from ZIP paths; ELF headers are checked independently.",
        "This audit does not execute DEX, parse every binary manifest field, or establish Android API compatibility.",
    ]
    zf.close()
    return report


def inspect_file(path):
    path = Path(path)
    result = {"file": str(path), "container_type": path.suffix.lower(), "apk_packages": []}
    try:
        with zipfile.ZipFile(path) as outer:
            entries = [n for n in outer.namelist() if n.lower().endswith(APK_EXTS)]
            if path.suffix.lower() == ".apk":
                entries = [path.name]
                result["apk_packages"].append(inspect_apk_bytes(path.name, path.read_bytes()))
            else:
                for entry in entries:
                    result["apk_packages"].append(inspect_apk_bytes(entry, outer.read(entry)))
    except Exception as exc:
        result["error"] = str(exc)
    result["embedded_apk_count"] = len(result["apk_packages"])
    return result


def self_test():
    import io
    import tempfile
    # Synthetic APK ZIP with a DEX header and a valid ELF32/ARM header.
    buf = io.BytesIO()
    elf = bytearray(64)
    elf[:6] = b"\x7fELF\x01\x01"
    elf[18:20] = struct.pack("<H", 40)
    with zipfile.ZipFile(buf, "w") as z:
        z.writestr("AndroidManifest.xml", b"manifest")
        z.writestr("classes.dex", b"dex\n035\x00" + b"\x00" * 24)
        z.writestr("lib/armeabi-v7a/libtest.so", bytes(elf))
    report = inspect_apk_bytes("synthetic.apk", buf.getvalue())
    assert report["manifest_present"]
    assert report["dex_files"][0]["version"] == "035"
    assert report["native_libraries"][0]["architecture"] == "armeabi-v7a (ARM32)"
    print("APK auditor self-test: PASS")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", help="APK, XAPK or APKM files")
    parser.add_argument("--json", action="store_true", help="emit JSON")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return 0
    if not args.files:
        parser.error("provide at least one APK/XAPK/APKM or use --self-test")
    reports = [inspect_file(p) for p in args.files]
    if args.json:
        print(json.dumps(reports, indent=2, ensure_ascii=False))
    else:
        for report in reports:
            print("\n==", report["file"], "==")
            if report.get("error"):
                print("ERRO:", report["error"])
                continue
            print("APKs internos:", report["embedded_apk_count"])
            for apk in report["apk_packages"]:
                print("-", apk["name"], "| manifest:", apk["manifest_present"], "| DEX:", len(apk["dex_files"]))
                print("  ABIs:", ", ".join(apk["abi_directories"]) or "nenhuma biblioteca nativa")
                for lib in apk["native_libraries"]:
                    print("  ", lib["path"], "=>", lib.get("architecture"), lib.get("class"), "valid ELF:", lib.get("valid_elf"))
    return 0 if all(not r.get("error") for r in reports) else 1


if __name__ == "__main__":
    sys.exit(main())
