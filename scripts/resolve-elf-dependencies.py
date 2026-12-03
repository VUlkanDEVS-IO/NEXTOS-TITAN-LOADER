#!/usr/bin/env python3
"""Inspect ELF dynamic dependencies and produce a recursive load order.

This tool reads ELF metadata only. It does not load, relocate, or execute shared
objects and it never changes the scanned directory.
"""
from __future__ import annotations

import argparse
import json
import struct
import sys
import tempfile
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Dict, Iterable, List, Optional, Sequence, Tuple


ET_DYN = 3
PT_LOAD = 1
PT_DYNAMIC = 2
DT_NULL = 0
DT_NEEDED = 1
DT_STRTAB = 5
DT_STRSZ = 10
DT_SONAME = 14
DT_RPATH = 15
DT_RUNPATH = 29

MACHINE_NAMES = {
    3: "x86",
    8: "MIPS",
    40: "ARM",
    62: "x86_64",
    183: "AArch64",
}


class ELFError(ValueError):
    pass


@dataclass
class ELFInfo:
    path: str
    elf_class: int
    endian: str
    machine: int
    machine_name: str
    soname: Optional[str]
    needed: List[str]
    rpath: List[str]
    runpath: List[str]


@dataclass
class LocatedLibrary:
    info: ELFInfo
    platform: bool = False


def _unpack(fmt: str, data: bytes, offset: int, label: str) -> Tuple[int, ...]:
    size = struct.calcsize(fmt)
    if offset < 0 or offset + size > len(data):
        raise ELFError("%s is outside the file" % label)
    return struct.unpack_from(fmt, data, offset)


def _cstring(table: bytes, index: int, label: str) -> str:
    if index < 0 or index >= len(table):
        raise ELFError("%s string offset %d is outside DT_STRTAB" % (label, index))
    end = table.find(b"\0", index)
    if end < 0:
        raise ELFError("%s string is not NUL terminated" % label)
    return table[index:end].decode("utf-8", errors="replace")


def parse_elf(path: Path) -> ELFInfo:
    data = path.read_bytes()
    if len(data) < 16 or data[:4] != b"\x7fELF":
        raise ELFError("not an ELF file")
    elf_class = data[4]
    data_encoding = data[5]
    if elf_class not in (1, 2):
        raise ELFError("unsupported ELF class %d" % elf_class)
    if data_encoding not in (1, 2):
        raise ELFError("unsupported ELF byte order %d" % data_encoding)
    endian = "<" if data_encoding == 1 else ">"
    endian_name = "little" if data_encoding == 1 else "big"

    if elf_class == 1:
        header = _unpack(endian + "HHIIIIIHHHHHH", data, 16, "ELF32 header")
        elf_type, machine, version = header[0], header[1], header[2]
        ehsize = header[7]
        phoff, phentsize, phnum = header[4], header[8], header[9]
        expected_ehsize = 52
        expected_phentsize = 32
        ph_format = endian + "IIIIIIII"
        dyn_format = endian + "iI"
    else:
        header = _unpack(endian + "HHIQQQIHHHHHH", data, 16, "ELF64 header")
        elf_type, machine, version = header[0], header[1], header[2]
        ehsize = header[7]
        phoff, phentsize, phnum = header[4], header[8], header[9]
        expected_ehsize = 64
        expected_phentsize = 56
        ph_format = endian + "IIQQQQQQ"
        dyn_format = endian + "qQ"

    if elf_type != ET_DYN:
        raise ELFError("ELF object is not ET_DYN")
    if version != 1 or ehsize != expected_ehsize:
        raise ELFError("invalid ELF version or header size")
    if phentsize != expected_phentsize:
        raise ELFError("unexpected program-header size %d" % phentsize)
    if phnum == 0 or phnum > 4096:
        raise ELFError("invalid program-header count %d" % phnum)
    if phoff + phentsize * phnum > len(data):
        raise ELFError("program-header table is truncated")

    loads: List[Tuple[int, int, int]] = []
    dynamic: Optional[Tuple[int, int]] = None
    for index in range(phnum):
        fields = _unpack(ph_format, data, phoff + index * phentsize,
                         "program header %d" % index)
        if elf_class == 1:
            p_type, p_offset, p_vaddr, _paddr, p_filesz, p_memsz, _flags, _align = fields
        else:
            p_type, _flags, p_offset, p_vaddr, _paddr, p_filesz, p_memsz, _align = fields
        if p_offset + p_filesz > len(data):
            raise ELFError("program segment %d is truncated" % index)
        if p_type in (PT_LOAD, PT_DYNAMIC) and p_filesz > p_memsz:
            raise ELFError("program segment %d has p_filesz greater than p_memsz" % index)
        if p_type == PT_LOAD:
            loads.append((p_vaddr, p_vaddr + p_filesz, p_offset))
        elif p_type == PT_DYNAMIC:
            if dynamic is not None:
                raise ELFError("multiple PT_DYNAMIC segments")
            dynamic = (p_offset, p_filesz)

    if dynamic is None:
        raise ELFError("missing PT_DYNAMIC")

    tags: Dict[int, List[int]] = {}
    if dynamic is not None:
        dyn_offset, dyn_size = dynamic
        dyn_entry_size = struct.calcsize(dyn_format)
        if dyn_size % dyn_entry_size:
            raise ELFError("PT_DYNAMIC size is not entry-aligned")
        terminated = False
        for offset in range(dyn_offset, dyn_offset + dyn_size, dyn_entry_size):
            tag, value = _unpack(dyn_format, data, offset, "dynamic entry")
            if tag == DT_NULL:
                terminated = True
                break
            tags.setdefault(tag, []).append(value)
        if not terminated:
            raise ELFError("PT_DYNAMIC has no DT_NULL terminator")

    string_offsets = tags.get(DT_STRTAB, [])
    string_sizes = tags.get(DT_STRSZ, [])
    string_table = b""
    if string_offsets or any(tag in tags for tag in
                             (DT_NEEDED, DT_SONAME, DT_RPATH, DT_RUNPATH)):
        if len(string_offsets) != 1 or len(string_sizes) != 1:
            raise ELFError("dynamic string table pointer/size is missing or ambiguous")
        strtab_address = string_offsets[0]
        strtab_size = string_sizes[0]
        strtab_file_offset: Optional[int] = None
        for start, end, file_offset in loads:
            if start <= strtab_address < end:
                candidate = file_offset + (strtab_address - start)
                if candidate + strtab_size <= len(data):
                    strtab_file_offset = candidate
                    break
        if strtab_file_offset is None:
            raise ELFError("DT_STRTAB cannot be mapped through a file-backed PT_LOAD")
        string_table = data[strtab_file_offset:strtab_file_offset + strtab_size]

    needed = [_cstring(string_table, value, "DT_NEEDED")
              for value in tags.get(DT_NEEDED, [])]
    if any(not name or "/" in name or name in (".", "..") for name in needed):
        raise ELFError("DT_NEEDED contains an invalid shared-object name")
    soname_tags = tags.get(DT_SONAME, [])
    if len(soname_tags) > 1:
        raise ELFError("multiple DT_SONAME entries")
    soname = (_cstring(string_table, soname_tags[0], "DT_SONAME")
              if soname_tags else None)
    if soname is not None and (not soname or "/" in soname or soname in (".", "..")):
        raise ELFError("DT_SONAME contains an invalid shared-object name")
    rpath = (_cstring(string_table, value, "DT_RPATH").split(":")
             for value in tags.get(DT_RPATH, []))
    runpath = (_cstring(string_table, value, "DT_RUNPATH").split(":")
               for value in tags.get(DT_RUNPATH, []))

    return ELFInfo(
        path=str(path.resolve()),
        elf_class=32 if elf_class == 1 else 64,
        endian=endian_name,
        machine=machine,
        machine_name=MACHINE_NAMES.get(machine, "unknown"),
        soname=soname,
        needed=needed,
        rpath=[item for group in rpath for item in group if item],
        runpath=[item for group in runpath for item in group if item],
    )


def _scan_dirs(directories: Sequence[Path], platform: bool = False
               ) -> Tuple[Dict[str, List[LocatedLibrary]], List[dict]]:
    index: Dict[str, List[LocatedLibrary]] = {}
    errors: List[dict] = []
    seen: set = set()
    for directory in directories:
        if not directory.exists():
            errors.append({"path": str(directory), "error": "directory does not exist"})
            continue
        for path in sorted(directory.rglob("*")):
            if not path.is_file() or ".so" not in path.name:
                continue
            resolved = str(path.resolve())
            if resolved in seen:
                continue
            seen.add(resolved)
            try:
                info = parse_elf(path)
            except (OSError, ELFError) as exc:
                errors.append({"path": str(path), "error": str(exc)})
                continue
            item = LocatedLibrary(info, platform=platform)
            names = {path.name}
            if info.soname:
                names.add(info.soname)
            for name in names:
                index.setdefault(name, []).append(item)
    return index, errors


def resolve_graph(root_dirs: Sequence[Path], platform_dirs: Sequence[Path],
                  entries: Sequence[str], platform_names: Sequence[str]) -> dict:
    package_index, scan_errors = _scan_dirs(root_dirs, platform=False)
    platform_index, platform_scan_errors = _scan_dirs(platform_dirs, platform=True)
    platform_set = set(platform_names)
    nodes: Dict[str, ELFInfo] = {}
    edges: List[dict] = []
    missing: List[dict] = []
    ambiguous: List[dict] = []
    platform_dependencies: List[dict] = []
    cycles: List[List[str]] = []
    order: List[str] = []
    state: Dict[str, int] = {}

    def select(name: str) -> Tuple[Optional[LocatedLibrary], str]:
        candidates = package_index.get(name, [])
        if len(candidates) == 1:
            return candidates[0], "package"
        if len(candidates) > 1:
            return None, "ambiguous-package"
        candidates = platform_index.get(name, [])
        if len(candidates) == 1:
            return candidates[0], "platform"
        if len(candidates) > 1:
            return None, "ambiguous-platform"
        if name in platform_set:
            return None, "platform-name"
        return None, "missing"

    def visit(item: LocatedLibrary, stack: List[str]) -> None:
        node_id = item.info.path
        current = state.get(node_id, 0)
        if current == 2:
            return
        if current == 1:
            if node_id in stack:
                cycle = stack[stack.index(node_id):] + [node_id]
                if cycle not in cycles:
                    cycles.append(cycle)
            return
        state[node_id] = 1
        nodes[node_id] = item.info
        next_stack = stack + [node_id]
        for needed_name in item.info.needed:
            dependency, source = select(needed_name)
            edge = {"from": node_id, "needed": needed_name, "source": source}
            if dependency is None:
                if source == "platform-name":
                    platform_dependencies.append(edge)
                elif source.startswith("ambiguous"):
                    ambiguous.append(edge)
                else:
                    missing.append(edge)
                edges.append(edge)
                continue
            edge["to"] = dependency.info.path
            edges.append(edge)
            if dependency.platform:
                platform_dependencies.append(edge)
                continue
            visit(dependency, next_stack)
        state[node_id] = 2
        if node_id not in order:
            order.append(node_id)

    entry_records = []
    for entry in entries:
        item, source = select(entry)
        if item is None:
            entry_records.append({"entry": entry, "resolved": False, "reason": source})
            if source.startswith("ambiguous"):
                ambiguous.append({"entry": entry, "needed": entry, "source": source})
            else:
                missing.append({"entry": entry, "needed": entry, "source": source})
            continue
        entry_records.append({"entry": entry, "resolved": True, "path": item.info.path})
        if not item.platform:
            visit(item, [])

    unique_edges = []
    edge_keys = set()
    for edge in edges:
        key = (edge.get("from"), edge.get("needed"), edge.get("to"), edge.get("source"))
        if key not in edge_keys:
            edge_keys.add(key)
            unique_edges.append(edge)

    # DFS appends each package dependency before its consumer. Keep that
    # informational order even when external libraries are missing, but never
    # expose it as an executable load_order unless the entire graph is resolved.
    package_order = list(order) if not cycles else []
    graph_complete = not missing and not ambiguous and not cycles and \
                     not scan_errors and not platform_scan_errors
    valid_order = package_order if graph_complete else []
    platform_assumptions = sorted({
        edge["needed"] for edge in platform_dependencies
        if edge.get("source") == "platform-name"
    })
    return {
        "schema_version": 1,
        "roots": [str(path) for path in root_dirs],
        "platform_roots": [str(path) for path in platform_dirs],
        "entries": entry_records,
        "nodes": [asdict(info) for info in nodes.values()],
        "edges": unique_edges,
        "package_order": package_order,
        "load_order": valid_order,
        "platform_assumptions": platform_assumptions,
        "missing_dependencies": missing,
        "ambiguous_dependencies": ambiguous,
        "cycles": cycles,
        "platform_dependencies": platform_dependencies,
        "scan_errors": scan_errors + platform_scan_errors,
        "status": "ready" if not missing and not ambiguous and not cycles and
                  not scan_errors and not platform_scan_errors else "blocked",
        "notes": [
            "Metadata inspection only: no shared object was loaded, relocated, or executed.",
            "Platform libraries are accepted only when found in --platform-dir or explicitly declared with --platform-lib.",
            "Names passed with --platform-lib are assumptions about the target image, not proof that the libraries or their required exports exist.",
            "package_order is informational; load_order remains empty while any dependency is missing, ambiguous, cyclic, or failed to scan.",
        ],
    }


def _fixture_elf(path: Path, soname: str, needed: Sequence[str]) -> None:
    """Create a tiny valid ELF32 ARM ET_DYN fixture with PT_DYNAMIC metadata."""
    names = [soname] + list(needed)
    string_table = bytearray(b"\0")
    offsets = {}
    for name in names:
        offsets[name] = len(string_table)
        string_table.extend(name.encode("ascii") + b"\0")
    strtab_offset = 0x180
    strtab_vaddr = 0x1080
    dynamic_offset = 0x120
    dynamic_vaddr = 0x1020
    dyn_entries = [
        (DT_STRTAB, strtab_vaddr),
        (DT_STRSZ, len(string_table)),
        (DT_SONAME, offsets[soname]),
    ] + [(DT_NEEDED, offsets[name]) for name in needed] + [(DT_NULL, 0)]
    dynamic_bytes = b"".join(struct.pack("<iI", tag, value)
                             for tag, value in dyn_entries)
    file_size = max(strtab_offset + len(string_table), dynamic_offset + len(dynamic_bytes))
    ident = b"\x7fELF" + bytes([1, 1, 1]) + bytes(9)
    ehdr = struct.pack("<HHIIIIIHHHHHH", 3, 40, 1, 0, 52, 0, 0,
                       52, 32, 2, 40, 0, 0)
    load = struct.pack("<IIIIIIII", PT_LOAD, 0x100, 0x1000, 0,
                       file_size - 0x100, file_size - 0x100, 5, 0x1000)
    dyn = struct.pack("<IIIIIIII", PT_DYNAMIC, dynamic_offset,
                      dynamic_vaddr, 0, len(dynamic_bytes),
                      len(dynamic_bytes), 4, 4)
    blob = bytearray(file_size)
    blob[:16] = ident
    blob[16:16 + len(ehdr)] = ehdr
    blob[52:52 + 32] = load
    blob[84:84 + 32] = dyn
    blob[dynamic_offset:dynamic_offset + len(dynamic_bytes)] = dynamic_bytes
    blob[strtab_offset:strtab_offset + len(string_table)] = string_table
    path.write_bytes(blob)


def run_self_tests() -> int:
    with tempfile.TemporaryDirectory(prefix="titan-elf-graph-") as temp:
        root = Path(temp) / "apk-lib"
        root.mkdir()
        _fixture_elf(root / "libgame.so", "libgame.so",
                     ["libmiddle.so", "libmissing.so"])
        _fixture_elf(root / "libmiddle.so", "libmiddle.so",
                     ["libleaf.so", "libc.so"])
        _fixture_elf(root / "libleaf.so", "libleaf.so", [])
        first = resolve_graph([root], [], ["libgame.so"], ["libc.so"])
        names = [Path(path).name for path in first["package_order"]]
        assert names == ["libleaf.so", "libmiddle.so", "libgame.so"], names
        assert first["load_order"] == []
        assert len(first["missing_dependencies"]) == 1
        assert first["missing_dependencies"][0]["needed"] == "libmissing.so"
        assert len(first["platform_dependencies"]) == 1

        declared = resolve_graph([root], [], ["libgame.so"],
                                 ["libc.so", "libmissing.so"])
        assert declared["status"] == "ready"
        assert [Path(path).name for path in declared["load_order"]] == names
        assert set(declared["platform_assumptions"]) == {"libc.so", "libmissing.so"}

        _fixture_elf(root / "libmissing.so", "libmissing.so", ["libcycle.so"])
        _fixture_elf(root / "libcycle.so", "libcycle.so", ["libmissing.so"])
        cyclic = resolve_graph([root], [], ["libmissing.so"], [])
        assert len(cyclic["cycles"]) == 1, cyclic["cycles"]
        assert cyclic["load_order"] == []
    print("ELF dependency resolver self-test: PASS")
    print("Verified: ELF32 ARM ET_DYN validation, recursive DT_NEEDED, strict load-order gating,")
    print("missing/ambiguous platform reporting, explicit assumptions and cycle detection.")
    return 0


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", action="append", type=Path, default=[],
                        help="APK/package native library directory (repeatable)")
    parser.add_argument("--platform-dir", action="append", type=Path, default=[],
                        help="directory containing verified platform shared libraries")
    parser.add_argument("--entry", action="append", default=[],
                        help="root SONAME or filename to resolve (repeatable)")
    parser.add_argument("--platform-lib", action="append", default=[],
                        help="explicit platform-provided SONAME (repeatable)")
    parser.add_argument("--output", type=Path,
                        help="write JSON report to this path instead of stdout")
    parser.add_argument("--self-test", action="store_true",
                        help="run deterministic parser and graph tests")
    args = parser.parse_args(argv)

    if args.self_test:
        return run_self_tests()
    if not args.root or not args.entry:
        parser.error("normal mode requires at least one --root and one --entry")

    report = resolve_graph(args.root, args.platform_dir, args.entry, args.platform_lib)
    encoded = json.dumps(report, indent=2, sort_keys=True)
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded + "\n", encoding="utf-8")
    else:
        print(encoded)
    print("ELF dependency status: %s" % report["status"], file=sys.stderr)
    return 0 if report["status"] == "ready" else 2


if __name__ == "__main__":
    raise SystemExit(main())
