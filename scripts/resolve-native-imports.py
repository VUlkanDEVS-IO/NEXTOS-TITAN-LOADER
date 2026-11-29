#!/usr/bin/env python3
"""Map one ELF's undefined symbols to exports in sibling APK libraries; static only."""
import argparse
import collections
import json
import sys

def resolve(report, target):
    libs = report.get("libraries", [])
    matches = [lib for lib in libs if lib.get("name", "").split("/")[-1] == target]
    if len(matches) != 1:
        raise ValueError(f"expected exactly one {target}, found {len(matches)}")
    target_lib = matches[0]
    providers = collections.defaultdict(list)
    for lib in libs:
        name = lib.get("name", "").split("/")[-1]
        if name == target:
            continue
        for symbol in lib.get("defined_symbols", []):
            providers[symbol].append(name)
    rows = []
    counts = collections.Counter()
    for symbol in sorted(set(target_lib.get("undefined_symbols", []))):
        found = sorted(set(providers.get(symbol, [])))
        status = "provided-by-apk" if found else "not-exported-by-sibling-apks"
        counts[status] += 1
        rows.append({"symbol": symbol, "status": status, "providers": found})
    return {
        "target": target,
        "unique_imports": len(rows),
        "provided_by_sibling_apks": counts["provided-by-apk"],
        "not_exported_by_sibling_apks": counts["not-exported-by-sibling-apks"],
        "resolution": rows,
        "warning": "Not exported by sibling APKs does not mean missing: Android platform/Bionic symbols may be external. No ELF code was loaded."
    }

def self_test():
    sample = {"libraries": [
        {"name": "libg.so", "undefined_symbols": ["JNI_OnLoad", "fmod", "unknown"]},
        {"name": "libfmod.so", "defined_symbols": ["fmod"]},
        {"name": "libother.so", "defined_symbols": ["unused_export"]}
    ]}
    result = resolve(sample, "libg.so")
    assert result["provided_by_sibling_apks"] == 1
    assert result["not_exported_by_sibling_apks"] == 2
    print("Static import-provider resolver self-test: PASS")

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("audit_json", nargs="?")
    p.add_argument("--library", default="libg.so")
    p.add_argument("--self-test", action="store_true")
    a = p.parse_args()
    if a.self_test:
        self_test()
        return 0
    if not a.audit_json:
        p.error("provide audit JSON or --self-test")
    try:
        with open(a.audit_json, encoding="utf-8-sig") as f:
            report = json.load(f)
        print(json.dumps(resolve(report, a.library), indent=2, ensure_ascii=False))
        return 0
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

if __name__ == "__main__":
    sys.exit(main())
