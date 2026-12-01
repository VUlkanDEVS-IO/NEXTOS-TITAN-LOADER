#!/usr/bin/env python3
"""Compare unique imports in an APK native audit with Titan guest exports."""
import argparse
import collections
import json
import sys


def compare(audit, provider_names):
    providers = set(provider_names)
    rows = []
    totals = collections.Counter()
    for lib in audit.get("libraries", []):
        imports = sorted(set(lib.get("undefined_symbols", [])))
        resolved = [name for name in imports if name in providers]
        missing = [name for name in imports if name not in providers]
        totals["imports"] += len(imports)
        totals["resolved"] += len(resolved)
        totals["missing"] += len(missing)
        rows.append({
            "library": lib.get("name", "<unnamed>").split("/")[-1],
            "unique_imports": len(imports),
            "provider_name_matches": len(resolved),
            "unmatched_unique_imports": len(missing),
            "unmatched_symbols": missing,
        })
    return {
        "mode": "name-only static comparison; ABI, version, symbol type and behavior are NOT validated",
        "provider_export_count": len(providers),
        "library_count": len(rows),
        "totals": dict(totals),
        "libraries": rows,
        "warning": "A name match is not proof of ABI or semantic compatibility. A missing name may be supplied by peer APK libraries or Android/Bionic platform libraries.",
    }


def self_test():
    audit = {"libraries": [
        {"name": "liba.so", "undefined_symbols": ["memcpy", "JNI_OnLoad", "memcpy"]},
        {"name": "libb.so", "undefined_symbols": ["pthread_create", "unknown_api"]},
    ]}
    result = compare(audit, ["memcpy", "pthread_create"])
    assert result["totals"] == {"imports": 4, "resolved": 2, "missing": 2}
    assert result["libraries"][0]["unmatched_symbols"] == ["JNI_OnLoad"]
    assert result["provider_export_count"] == 2
    print("Native provider coverage comparator self-test: PASS")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("audit_json", nargs="?")
    parser.add_argument("provider_symbols", nargs="?")
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--output")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return 0
    if not args.audit_json or not args.provider_symbols:
        parser.error("provide audit JSON and provider symbol list, or --self-test")
    try:
        with open(args.audit_json, encoding="utf-8-sig") as stream:
            audit = json.load(stream)
        with open(args.provider_symbols, encoding="utf-8-sig") as stream:
            names = [line.strip() for line in stream if line.strip() and not line.startswith("#")]
        report = compare(audit, names)
        rendered = json.dumps(report, indent=2, ensure_ascii=False)
        if args.output:
            with open(args.output, "w", encoding="utf-8") as stream:
                stream.write(rendered + "\\n")
        print(rendered)
        return 0
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
