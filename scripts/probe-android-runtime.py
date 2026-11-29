#!/usr/bin/env python3
"""Read-only probe for a candidate Android userspace/runtime directory."""
import argparse
import json
import tempfile
from pathlib import Path

REQUIRED_GROUPS = {
    "ART runtime": ["lib/libart.so", "lib64/libart.so"],
    "Android runtime bridge": ["lib/libandroid_runtime.so", "lib64/libandroid_runtime.so"],
    "JNI/native helper": ["lib/libnativehelper.so", "lib64/libnativehelper.so"],
    "Bionic libc": ["lib/libc.so", "lib64/libc.so"],
    "Android dynamic linker": ["bin/linker", "bin/linker64"],
    "Core Java framework": ["framework/core-oj.jar", "framework/core-libart.jar"],
    "ART boot image": ["framework/boot.art", "framework/arm/boot.art", "framework/arm64/boot.art"],
}


def inspect(root):
    root = Path(root)
    groups = {}
    for label, candidates in REQUIRED_GROUPS.items():
        found = [p for p in candidates if (root / p).is_file()]
        groups[label] = {"found": found, "missing": not bool(found)}
    return {
        "root": str(root),
        "exists": root.is_dir(),
        "components": groups,
        "all_groups_present": root.is_dir() and all(not v["missing"] for v in groups.values()),
        "warning": "File presence is only a structural check. It does not prove ART can boot on ArkOS, that Android framework services exist, or that apps can run.",
    }


def self_test():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        for group in REQUIRED_GROUPS.values():
            (root / group[0]).parent.mkdir(parents=True, exist_ok=True)
            (root / group[0]).touch()
        report = inspect(root)
        assert report["all_groups_present"]
    print("Android runtime probe self-test: PASS")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("runtime_root", nargs="?")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    if args.self_test:
        self_test()
        return 0
    if not args.runtime_root:
        ap.error("provide a candidate runtime root or use --self-test")
    report = inspect(args.runtime_root)
    if args.json:
        print(json.dumps(report, indent=2))
    else:
        print("Runtime root:", report["root"])
        for label, state in report["components"].items():
            print(("OK " if state["found"] else "FALTA "), label,
                  (" -> " + ", ".join(state["found"])) if state["found"] else "")
        print("\nEstruturalmente completo:", "sim" if report["all_groups_present"] else "nao")
        print("AVISO:", report["warning"])
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
