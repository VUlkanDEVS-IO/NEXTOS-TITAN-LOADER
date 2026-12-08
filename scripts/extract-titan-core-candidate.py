#!/usr/bin/env python3
"""Extract a 32-bit Android runtime candidate from an R36S Android 11 image.

This is a build-time extraction tool. It does not flash, boot, or install Android.
It excludes the Android UI, installed apps, kernel, bootloader, userdata and full image.
Vendor GPU/audio libraries are inventoried, not redistributed.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zipfile

APEX_MODULES = (
    "com.android.runtime",
    "com.android.art",
    "com.android.i18n",
    "com.android.conscrypt",
    "com.android.tzdata",
)
SYSTEM_FILES = (
    "build.prop",
    "bin/app_process32",
    "bin/app_process",
    "bin/servicemanager",
    "bin/hwservicemanager",
    "bin/vndservicemanager",
    "bin/dex2oat32",
    "bin/dalvikvm32",
    "bin/profman",
    "bin/dexoptanalyzer",
    "bin/linker",
)
SYSTEM_DIRS = (
    "lib",
    "framework",
    "etc/permissions",
    "etc/vintf",
    "etc/security/cacerts",
    "usr/share/zoneinfo",
)

def run(args: list[str]) -> None:
    subprocess.run(args, check=True)

def ignore_non_arm32(directory: str, names: list[str]) -> list[str]:
    drop = {"lib64", "arm64", "aarch64", "x86", "x86_64"}
    return [name for name in names if name.lower() in drop]

def copy_node(src: Path, dst: Path) -> bool:
    if not src.exists() and not src.is_symlink():
        return False
    dst.parent.mkdir(parents=True, exist_ok=True)
    if src.is_symlink():
        if dst.exists() or dst.is_symlink():
            if dst.is_dir() and not dst.is_symlink():
                shutil.rmtree(dst)
            else:
                dst.unlink()
        os.symlink(os.readlink(src), dst)
    elif src.is_dir():
        shutil.copytree(src, dst, symlinks=True, dirs_exist_ok=True, ignore=ignore_non_arm32)
    elif src.is_file():
        shutil.copy2(src, dst, follow_symlinks=False)
    else:
        return False
    return True

MAX_CAPEX_BYTES = 1536 * 1024 * 1024
MAX_APEX_PAYLOAD_BYTES = 2048 * 1024 * 1024


def validate_apex_archive(apex_path: Path) -> dict:
    """Validate an APEX container without extracting arbitrary ZIP paths."""
    try:
        with zipfile.ZipFile(apex_path, "r") as archive:
            names = set(archive.namelist())
            if "original_apex" in names:
                raise ValueError("compressed CAPEX wrapper is not a normalized APEX")
            payload = archive.getinfo("apex_payload.img")
            manifest = archive.getinfo("apex_manifest.pb")
            if payload.file_size <= 0 or payload.file_size > MAX_APEX_PAYLOAD_BYTES:
                raise ValueError("APEX payload size is outside the accepted bound")
            if manifest.file_size <= 0 or manifest.file_size > 1024 * 1024:
                raise ValueError("APEX manifest size is outside the accepted bound")
            return {
                "payload_bytes": payload.file_size,
                "manifest_bytes": manifest.file_size,
                "has_public_key": "apex_pubkey" in names,
            }
    except (OSError, zipfile.BadZipFile, KeyError) as exc:
        raise ValueError(f"invalid APEX archive: {exc}") from exc


def decompress_capex(capex_path: Path, work_root: Path) -> Path:
    """Unwrap CAPEX's original_apex member to a temporary regular APEX file.

    The member is streamed to a private temporary build directory; no archive
    member path is used as a filesystem destination.
    """
    if capex_path.suffix.lower() != ".capex":
        raise ValueError("CAPEX input must have a .capex suffix")
    output = work_root / (capex_path.name[:-len(".capex")] + ".apex")
    if output.exists() or output.is_symlink():
        raise ValueError(f"refusing to overwrite existing APEX output: {output}")
    try:
        with zipfile.ZipFile(capex_path, "r") as wrapper:
            try:
                member = wrapper.getinfo("original_apex")
            except KeyError as exc:
                raise ValueError("CAPEX is missing original_apex") from exc
            if member.is_dir() or member.file_size <= 0 or member.file_size > MAX_CAPEX_BYTES:
                raise ValueError("CAPEX original_apex size is outside the accepted bound")
            with wrapper.open(member, "r") as source, output.open("xb") as target:
                copied = 0
                while True:
                    block = source.read(1024 * 1024)
                    if not block:
                        break
                    copied += len(block)
                    if copied > MAX_CAPEX_BYTES:
                        raise ValueError("CAPEX expanded beyond its accepted bound")
                    target.write(block)
                target.flush()
        if output.stat().st_size == 0:
            raise ValueError("CAPEX decompressed to an empty APEX")
        validate_apex_archive(output)
        return output
    except Exception:
        output.unlink(missing_ok=True)
        raise


def detect_apex_payload_filesystem(payload: Path) -> str:
    """Recognize raw ext4/EROFS APEX payloads without guessing."""
    with payload.open("rb") as image:
        image.seek(1024)
        superblock = image.read(128)
    if len(superblock) >= 58 and superblock[56:58] == b"\x53\xef":
        return "ext4"
    if len(superblock) >= 4 and superblock[:4] == b"\xe2\xe1\xf5\xe0":
        return "erofs"
    return "unknown"


def mount_apex_payload(apex_path: Path, dest_root: Path, work_root: Path) -> dict:
    source_format = "CAPEX" if apex_path.suffix.lower() == ".capex" else "APEX"
    info = {
        "package": apex_path.name,
        "source_path": str(apex_path),
        "source_format": source_format,
        "status": "not-extracted",
    }
    try:
        if source_format == "CAPEX":
            normalized_apex = decompress_capex(apex_path, work_root)
        elif apex_path.suffix.lower() == ".apex":
            normalized_apex = apex_path
        else:
            info["status"] = "unsupported-container-format"
            return info

        apex_details = validate_apex_archive(normalized_apex)
        name = normalized_apex.name[:-len(".apex")]
        payload = work_root / (name + ".payload.img")
        with zipfile.ZipFile(normalized_apex) as archive:
            with archive.open("apex_payload.img", "r") as source, payload.open("xb") as target:
                copied = 0
                while True:
                    block = source.read(1024 * 1024)
                    if not block:
                        break
                    copied += len(block)
                    if copied > MAX_APEX_PAYLOAD_BYTES:
                        raise ValueError("APEX payload expanded beyond its accepted bound")
                    target.write(block)
            manifest = archive.read("apex_manifest.pb")
            public_key = archive.read("apex_pubkey") if "apex_pubkey" in archive.namelist() else None

        filesystem = detect_apex_payload_filesystem(payload)
        if filesystem not in ("ext4", "erofs"):
            info["status"] = "unsupported-payload-filesystem"
            info["payload_filesystem"] = filesystem
            info["payload_bytes"] = payload.stat().st_size
            return info

        mount_dir = work_root / (name + ".mount")
        mount_dir.mkdir(parents=True, exist_ok=True)
        loop = subprocess.check_output(
            ["losetup", "--find", "--show", "--read-only", str(payload)],
            text=True,
        ).strip()
        mounted = False
        try:
            if filesystem == "ext4":
                run(["mount", "-t", "ext4", "-o", "ro,noload", loop, str(mount_dir)])
            else:
                run(["mount", "-t", "erofs", "-o", "ro", loop, str(mount_dir)])
            mounted = True
            out = dest_root / "apex" / name
            for rel in ("bin", "lib", "javalib", "etc", "framework"):
                source_dir = mount_dir / rel
                if source_dir.exists():
                    copy_node(source_dir, out / rel)

            package_dir = dest_root / "apex" / "packages"
            package_dir.mkdir(parents=True, exist_ok=True)
            package_copy = package_dir / normalized_apex.name
            if package_copy.exists():
                raise ValueError(f"refusing to overwrite candidate APEX package: {package_copy}")
            shutil.copy2(normalized_apex, package_copy)

            metadata_dir = dest_root / "apex" / "metadata"
            metadata_dir.mkdir(parents=True, exist_ok=True)
            (metadata_dir / (name + ".apex_manifest.pb")).write_bytes(manifest)
            if public_key is not None:
                (metadata_dir / (name + ".apex_pubkey")).write_bytes(public_key)

            info.update({
                "status": "payload-extracted",
                "payload_filesystem": filesystem,
                "payload_bytes": payload.stat().st_size,
                "manifest_bytes": len(manifest),
                "has_public_key": apex_details["has_public_key"],
                "candidate_content_path": str(out.relative_to(dest_root)),
                "candidate_package_path": str(package_copy.relative_to(dest_root)),
            })
        finally:
            if mounted:
                subprocess.run(["umount", str(mount_dir)], check=False)
            subprocess.run(["losetup", "-d", loop], check=False)
    except (OSError, subprocess.CalledProcessError, zipfile.BadZipFile, ValueError) as exc:
        info["status"] = "extraction-error"
        info["error"] = str(exc)[:400]
    return info

def elf_info(path: Path) -> dict | None:
    try:
        with path.open("rb") as f:
            header = f.read(20)
        if len(header) < 20 or header[:4] != b"\x7fELF":
            return None
        byte_order = "<" if header[5] == 1 else ">"
        machine = struct.unpack(byte_order + "H", header[18:20])[0]
        return {
            "class": {1: "ELF32", 2: "ELF64"}.get(header[4], f"ELFCLASS{header[4]}"),
            "machine": machine,
            "machine_name": "ARM" if machine == 40 else "AArch64" if machine == 183 else str(machine),
        }
    except (OSError, struct.error):
        return None

def hash_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

def inventory_tree(root: Path) -> tuple[list[dict], list[dict]]:
    files = []
    elfs = []
    for path in sorted(root.rglob("*")):
        if path.is_symlink() or not path.is_file():
            continue
        rel = path.relative_to(root).as_posix()
        entry = {"path": rel, "bytes": path.stat().st_size, "sha256": hash_file(path)}
        info = elf_info(path)
        if info:
            entry.update(info)
            elfs.append(entry.copy())
        files.append(entry)
    return files, elfs

def inventory_vendor(vendor_root: Path) -> list[dict]:
    tokens = ("libEGL", "libGLES", "libmali", "vulkan", "gralloc", "hwcomposer", "audio")
    roots = (
        vendor_root / "lib", vendor_root / "lib" / "egl", vendor_root / "lib" / "hw",
        vendor_root / "lib64", vendor_root / "lib64" / "egl", vendor_root / "lib64" / "hw",
    )
    found = []
    seen = set()
    for root in roots:
        if not root.exists():
            continue
        for path in root.rglob("*.so"):
            if path in seen or path.is_symlink() or not path.is_file():
                continue
            seen.add(path)
            if not any(token.lower() in path.name.lower() for token in tokens):
                continue
            info = elf_info(path) or {}
            found.append({
                "path": path.relative_to(vendor_root).as_posix(),
                "bytes": path.stat().st_size,
                "sha256": hash_file(path),
                **info,
            })
    return sorted(found, key=lambda item: item["path"])

def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--system-root", type=Path, required=True)
    parser.add_argument("--vendor-root", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()

    system = args.system_root.resolve()
    vendor = args.vendor_root.resolve()
    out = args.output_dir.resolve()
    # R36S image is system-as-root: the mounted system partition can hold
    # a nested /system directory. Normalize both layouts before selecting files.
    if (system / "system" / "apex").is_dir() and (system / "system" / "framework").is_dir():
        system = system / "system"
    if (vendor / "vendor" / "lib").is_dir():
        vendor = vendor / "vendor"
    if not (system / "apex").is_dir() or not (system / "framework").is_dir():
        entries = sorted(p.name for p in system.iterdir())[:40] if system.is_dir() else []
        raise SystemExit(f"Not an Android system partition: apex/framework missing; root entries={entries}")
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)

    copied = []
    missing = []
    for rel in SYSTEM_FILES:
        if copy_node(system / rel, out / "system" / rel):
            copied.append(rel)
        else:
            missing.append(rel)

    for rel in SYSTEM_DIRS:
        if copy_node(system / rel, out / "system" / rel):
            copied.append(rel + "/")

    # Some device builds place runtime/framework portions under product or
    # system_ext. Copy only library/framework/config roots, never priv-app,
    # system-app, SystemUI, Settings, or home-screen packages.
    for partition_name in ("product", "system_ext"):
        partition_root = system / partition_name
        for rel in ("lib", "framework", "etc/permissions", "etc/vintf"):
            if copy_node(partition_root / rel, out / partition_name / rel):
                copied.append(partition_name + "/" + rel + "/")
        for pattern in ("ld.config*", "public.libraries*.txt"):
            for candidate in sorted((partition_root / "etc").glob(pattern)):
                if copy_node(candidate, out / partition_name / "etc" / candidate.name):
                    copied.append(partition_name + "/etc/" + candidate.name)

    for pattern in ("ld.config*", "public.libraries*.txt"):
        for candidate in sorted((system / "etc").glob(pattern)):
            if copy_node(candidate, out / "system" / "etc" / candidate.name):
                copied.append("etc/" + candidate.name)

    apex_reports = []
    apex_roots = (system, vendor)
    with tempfile.TemporaryDirectory(prefix="titan-apex-") as temp:
        work = Path(temp)
        for prefix in APEX_MODULES:
            candidates = []
            for root in apex_roots:
                if root.exists():
                    candidates.extend(p for p in root.rglob(prefix + "*.apex") if p.is_file())
                    candidates.extend(p for p in root.rglob(prefix + "*.capex") if p.is_file())
            candidates = sorted(set(candidates), key=lambda p: (
                p.suffix == ".capex",
                ".debug." in p.name,
                ".test." in p.name,
                str(p),
            ))
            if not candidates:
                apex_reports.append({
                    "package": prefix,
                    "status": "missing",
                    "searched_roots": [str(x) for x in apex_roots],
                })
                continue
            chosen = next(
                (p for p in candidates if ".debug." not in p.name and ".test." not in p.name),
                candidates[0]
            )
            apex_reports.append(mount_apex_payload(chosen, out, work))

    # JARs can live in system/framework or inside the matching ART/runtime APEX.
    def jar_present(name: str) -> bool:
        direct_roots = (
            out / "system" / "framework",
            out / "product" / "framework",
            out / "system_ext" / "framework",
        )
        if any((root / name).exists() for root in direct_roots):
            return True
        return any((out / "apex").glob("*/javalib/" + name))

    runtime_ready_candidates = {
        "app_process32": (out / "system/bin/app_process32").exists() or (out / "system/bin/app_process").exists(),
        "core-oj.jar": jar_present("core-oj.jar"),
        "core-libart.jar": jar_present("core-libart.jar"),
        "framework.jar": jar_present("framework.jar"),
        "ART APEX payload": any(x["package"].startswith("com.android.art") and x["status"] == "payload-extracted" for x in apex_reports),
        "Bionic/runtime APEX payload": any(x["package"].startswith("com.android.runtime") and x["status"] == "payload-extracted" for x in apex_reports),
    }

    files, elfs = inventory_tree(out)
    arm32 = [x for x in elfs if x.get("class") == "ELF32" and x.get("machine") == 40]
    vendor_manifest = inventory_vendor(vendor)
    report = {
        "source": "andr36oid R36S Android 11 release image",
        "scope": "Titan runtime candidate only; no kernel, bootloader, UI, installed apps, userdata or full OS image",
        "system_components_copied": copied,
        "system_components_missing": missing,
        "apex": apex_reports,
        "required_runtime_components": runtime_ready_candidates,
        "runtime_core_candidate_complete": all(runtime_ready_candidates.values()),
        "files": files,
        "elf_files": elfs,
        "arm32_elf_count": len(arm32),
        "vendor_graphics_audio_candidates": vendor_manifest,
        "vendor_blobs_copied": False,
        "warning": "This is a component candidate, not a bootable ART runtime. Kernel/Binder compatibility, ART boot, framework services, EGL/GLES, audio, network and APK execution still require integration tests.",
    }
    (out / "TITAN-COMPONENT-MANIFEST.json").write_text(
        json.dumps(report, indent=2) + "\n", encoding="utf-8"
    )
    (out / "README-TITAN-CANDIDATE.txt").write_text(
        "TITAN ANDROID 11 ARM32 COMPONENT CANDIDATE\n\n"
        "Selected runtime components extracted from the R36S Android 11 system partition.\n"
        "This is NOT a firmware image, does not boot Android, and is not a runnable APK runtime by itself.\n"
        "No SystemUI, Settings, Android home screen, installed apps, kernel, bootloader, vendor binary blobs or userdata are included.\n"
        "Proprietary vendor graphics/audio candidates are inventoried only in TITAN-COMPONENT-MANIFEST.json.\n"
        "Do not mark the Dark Loader runtime ready until ART and a real DEX/JNI test pass on the target kernel.\n",
        encoding="utf-8"
    )
    summary = {
        "output": str(out),
        "files": len(files),
        "elf32_arm": len(arm32),
        "apex": apex_reports,
        "required": runtime_ready_candidates,
        "runtime_core_candidate_complete": all(runtime_ready_candidates.values()),
        "vendor_candidates": len(vendor_manifest),
    }
    print(json.dumps(summary, indent=2))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
