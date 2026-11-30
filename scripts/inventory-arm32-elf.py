#!/usr/bin/env python3
"""Inventory ARM32 Android shared objects using GNU readelf; no binary mutation."""
from __future__ import annotations
import argparse
import collections
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
from typing import Dict, List, Tuple

RELOC_RE = re.compile(
    r"^\s*([0-9a-fA-F]{1,16})\s+([0-9a-fA-F]{1,16})\s+"
    r"(R_[A-Z0-9_]+)(?:\s+([0-9a-fA-F]{1,16}))?(?:\s+(.*?))?\s*$"
)
DYNAMIC_RE = re.compile(r"^\s*0x[0-9a-fA-F]+\s+\(([^)]+)\)\s+(.*?)\s*$")
SYMTAB_RE = re.compile(r"^\s*Symbol table '([^']+)' contains (\d+) entries:")
SYMBOL_RE = re.compile(
    r"^\s*(\d+):\s+([0-9a-fA-F]+)\s+(\d+)\s+"
    r"(\S+)\s+(\S+)\s+(\S+)\s+(\S+)\s*(.*?)\s*$"
)
RELOC_SECTION_RE = re.compile(r"^Relocation section '([^']+)' .* contains (\d+) entries:")


def parse_header(text: str) -> Dict[str, str]:
    out: Dict[str, str] = {}
    for line in text.splitlines():
        for label in ("Class", "Data", "Type", "Machine", "Flags"):
            match = re.match(rf"^\s*{label}:\s*(.*?)\s*$", line)
            if match:
                out[label.lower()] = match.group(1)
    return out


def parse_dynamic(text: str) -> Tuple[List[str], List[str], str | None, List[str]]:
    tags: List[str] = []
    needed: List[str] = []
    soname = None
    raw: List[str] = []
    for line in text.splitlines():
        match = DYNAMIC_RE.match(line)
        if not match:
            continue
        tag, value = match.groups()
        tags.append(tag)
        raw.append(line.strip())
        bracket = re.search(r"\[([^]]*)\]", value)
        if tag == "NEEDED" and bracket:
            needed.append(bracket.group(1))
        elif tag == "SONAME" and bracket:
            soname = bracket.group(1)
    return tags, sorted(set(needed)), soname, raw


def parse_relocations(text: str) -> Tuple[Dict[str, int], Dict[str, List[str]], Dict[str, int], List[str]]:
    counts: collections.Counter[str] = collections.Counter()
    symbols: Dict[str, set[str]] = collections.defaultdict(set)
    sections: Dict[str, int] = {}
    unknown_lines: List[str] = []
    for line in text.splitlines():
        section_match = RELOC_SECTION_RE.match(line.strip())
        if section_match:
            sections[section_match.group(1)] = int(section_match.group(2))
            continue
        match = RELOC_RE.match(line)
        if not match:
            continue
        _offset, _info, reloc_type, _sym_value, tail = match.groups()
        counts[reloc_type] += 1
        if tail:
            tail = tail.strip()
            if tail and tail != "0":
                symbols[reloc_type].add(tail)
    return (
        dict(sorted(counts.items())),
        {k: sorted(v) for k, v in sorted(symbols.items())},
        dict(sorted(sections.items())),
        unknown_lines,
    )


def parse_symbols(text: str) -> Dict[str, object]:
    current_table = ""
    dynsym_total = None
    undefined: List[Dict[str, str]] = []
    defined_exports: List[Dict[str, str]] = []
    for line in text.splitlines():
        table_match = SYMTAB_RE.match(line)
        if table_match:
            current_table = table_match.group(1)
            if current_table == ".dynsym":
                dynsym_total = int(table_match.group(2))
            continue
        if current_table != ".dynsym":
            continue
        match = SYMBOL_RE.match(line)
        if not match:
            continue
        _index, _value, _size, typ, bind, visibility, ndx, name = match.groups()
        name = name.strip()
        if ndx == "UND" and name:
            undefined.append({"name": name, "type": typ, "bind": bind, "visibility": visibility})
        elif ndx not in ("UND", "ABS") and name and bind != "LOCAL":
            defined_exports.append({"name": name, "type": typ, "bind": bind, "visibility": visibility})
    return {
        "dynsym_entries": dynsym_total,
        "undefined_count": len(undefined),
        "undefined": sorted(undefined, key=lambda x: (x["name"], x["bind"])),
        "export_count": len(defined_exports),
        "exports": sorted(defined_exports, key=lambda x: (x["name"], x["bind"])),
    }


def _run_readelf(readelf: str, flag: str, path: Path) -> str:
    result = subprocess.run(
        [readelf, flag, str(path)], text=True, errors="replace",
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    if result.returncode != 0:
        detail = result.stderr.strip() or result.stdout.strip() or f"exit {result.returncode}"
        raise RuntimeError(f"readelf {flag} failed: {detail}")
    return result.stdout


def inspect_module(path: Path, root: Path, readelf: str) -> Dict[str, object]:
    header_text = _run_readelf(readelf, "-hW", path)
    program_text = _run_readelf(readelf, "-lW", path)
    dynamic_text = _run_readelf(readelf, "-dW", path)
    relocation_text = _run_readelf(readelf, "-rW", path)
    symbol_text = _run_readelf(readelf, "-WsW", path)
    version_text = _run_readelf(readelf, "-VW", path)
    header = parse_header(header_text)
    tags, needed, soname, raw_dynamic = parse_dynamic(dynamic_text)
    reloc_counts, reloc_symbols, reloc_sections, _ = parse_relocations(relocation_text)
    symbols = parse_symbols(symbol_text)
    segments = [
        line.strip() for line in program_text.splitlines()
        if re.match(r"^\s*(LOAD|TLS|EXIDX)\s", line)
    ]
    versions = [
        line.strip() for line in version_text.splitlines()
        if re.search(r"Version (needs|definition|symbols) section|Name:\s", line)
    ]
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    valid = (
        header.get("class", "").startswith("ELF32")
        and "little endian" in header.get("data", "").lower()
        and header.get("machine", "").startswith("ARM")
        and header.get("type", "").startswith("DYN")
    )
    return {
        "path": path.relative_to(root).as_posix(),
        "sha256": digest,
        "size_bytes": path.stat().st_size,
        "valid_arm32_android_elf_candidate": valid,
        "header": header,
        "soname": soname,
        "needed": needed,
        "dynamic_tag_counts": dict(sorted(collections.Counter(tags).items())),
        "dynamic_entries": raw_dynamic,
        "relocation_sections": reloc_sections,
        "relocation_type_counts": reloc_counts,
        "relocation_occurrences": sum(reloc_counts.values()),
        "relocation_symbols_by_type": reloc_symbols,
        "symbols": symbols,
        "program_segments": segments,
        "version_information_excerpt": versions,
        "abi_note": "ELF header/flags are evidence only; float PCS and runtime ABI still require separate validation.",
    }


def collect_shared_objects(root: Path) -> List[Path]:
    found: List[Path] = []
    for current, dirs, filenames in os.walk(root, followlinks=False):
        dirs[:] = [name for name in dirs if not (Path(current) / name).is_symlink()]
        for filename in filenames:
            if filename.lower().endswith(".so"):
                path = Path(current) / filename
                if path.is_file() and not path.is_symlink():
                    found.append(path)
    return sorted(found)


def run_self_test() -> int:
    header = parse_header("""ELF Header:
  Class: ELF32
  Data: 2's complement, little endian
  Type: DYN (Shared object file)
  Machine: ARM
  Flags: 0x5000200, Version5 EABI, soft-float ABI
""")
    assert header["class"] == "ELF32"
    assert header["machine"] == "ARM"
    tags, needed, soname, _ = parse_dynamic("""Dynamic section at offset 0x100 contains 2 entries:
 0x00000001 (NEEDED) Shared library: [libc.so]
 0x0000000e (SONAME) Library soname: [libfixture.so]
""")
    assert tags == ["NEEDED", "SONAME"]
    assert needed == ["libc.so"] and soname == "libfixture.so"
    counts, relsyms, sections, _ = parse_relocations("""Relocation section '.rel.dyn' at offset 0x200 contains 2 entries:
 Offset     Info    Type                 Sym. Value  Symbol's Name
00002000  00000017 R_ARM_RELATIVE
00002004  00000016 R_ARM_GLOB_DAT 00000000 fixture_fn
""")
    assert counts == {"R_ARM_GLOB_DAT": 1, "R_ARM_RELATIVE": 1}
    assert sections == {".rel.dyn": 2}
    assert relsyms["R_ARM_GLOB_DAT"] == ["fixture_fn"]
    symbols = parse_symbols("""Symbol table '.dynsym' contains 2 entries:
   Num:    Value  Size Type    Bind   Vis      Ndx Name
     0: 00000000     0 NOTYPE  LOCAL  DEFAULT  UND
     1: 00000000     0 FUNC    GLOBAL DEFAULT  UND imported_fn
Symbol table '.symtab' contains 1 entries:
""")
    assert symbols["dynsym_entries"] == 2 and symbols["undefined_count"] == 1
    print("ARM32 ELF inventory parser self-test: PASS")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input-dir", type=Path, help="Directory containing extracted ARM32 .so files")
    parser.add_argument("--output", type=Path, help="Write JSON report to this path (default: stdout)")
    parser.add_argument("--readelf", default="readelf", help="GNU readelf executable")
    parser.add_argument("--self-test", action="store_true", help="Run parser unit tests")
    args = parser.parse_args()
    if args.self_test:
        return run_self_test()
    if not args.input_dir:
        parser.error("--input-dir is required unless --self-test is used")
    root = args.input_dir.resolve()
    if not root.is_dir():
        parser.error(f"input directory does not exist: {root}")
    readelf = shutil.which(args.readelf)
    if not readelf:
        parser.error(f"readelf executable not found: {args.readelf}")
    paths = collect_shared_objects(root)
    if not paths:
        parser.error(f"no .so files found under: {root}")
    modules = []
    errors = []
    for path in paths:
        try:
            modules.append(inspect_module(path, root, readelf))
        except (OSError, RuntimeError, ValueError) as exc:
            errors.append({"path": path.relative_to(root).as_posix(), "error": str(exc)})
    totals: collections.Counter[str] = collections.Counter()
    for module in modules:
        totals.update(module["relocation_type_counts"])
    report = {
        "format": 1,
        "tool": "inventory-arm32-elf.py",
        "readelf": Path(readelf).name,
        "input_directory": root.name,
        "module_count": len(modules),
        "valid_arm32_candidate_count": sum(bool(m["valid_arm32_android_elf_candidate"]) for m in modules),
        "relocation_type_totals": dict(sorted(totals.items())),
        "undefined_symbol_occurrences": sum(int(m["symbols"]["undefined_count"]) for m in modules),
        "modules": modules,
        "errors": errors,
    }
    encoded = json.dumps(report, indent=2, ensure_ascii=False, sort_keys=True) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        sys.stdout.write(encoded)
    return 1 if errors or report["valid_arm32_candidate_count"] != len(modules) else 0


if __name__ == "__main__":
    raise SystemExit(main())
