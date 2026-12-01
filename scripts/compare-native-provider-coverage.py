#!/usr/bin/env python3
"""Compare APK ARM32 imports with Titan exports, accounting for peer APK libraries."""
import argparse
import collections
import json
import sys


def compare(audit, provider_names):
    providers = set(provider_names)
    libraries = audit.get("libraries")
    if libraries is not None:
        rows = []
        totals = collections.Counter()
        all_import_names = set()
        all_missing_names = set()
        for index, lib in enumerate(libraries):
            imports = lib.get("undefined_symbol_occurrences")
            if imports is None:
                imports = lib.get("undefined_symbols", [])
            imports = list(imports)
            peer_exports = set()
            for other_index, other in enumerate(libraries):
                if other_index != index:
                    peer_exports.update(other.get("defined_symbols", []))
            peer = [name for name in imports if name in peer_exports]
            after_peer = [name for name in imports if name not in peer_exports]
            matched = [name for name in after_peer if name in providers]
            missing = [name for name in after_peer if name not in providers]
            unique_imports = set(imports)
            unique_missing = set(missing)
            all_import_names.update(unique_imports)
            all_missing_names.update(unique_missing)
            totals["import_occurrences"] += len(imports)
            totals["peer_resolved_occurrences"] += len(peer)
            totals["provider_name_matches_after_peer"] += len(matched)
            totals["unmatched_occurrences"] += len(missing)
            rows.append({
                "library": lib.get("name", "<unnamed>").split("/")[-1],
                "import_occurrences": len(imports),
                "unique_import_names": len(unique_imports),
                "peer_resolved_occurrences": len(peer),
                "provider_name_matches_after_peer": len(matched),
                "unmatched_occurrences": len(missing),
                "unmatched_unique_names": len(unique_missing),
                "unmatched_symbols": sorted(unique_missing),
            })
        totals["unique_import_names_global"] = len(all_import_names)
        totals["unmatched_unique_names_global"] = len(all_missing_names)
        return {
            "mode": "ELF import occurrences; peer exports removed before exact-name provider comparison",
            "provider_export_count": len(providers),
            "library_count": len(rows),
            "totals": dict(totals),
            "libraries": rows,
            "warning": "Name matches do not validate symbol versions, ABI, symbol type, semantics, runtime relocation or execution.",
        }

    # Compatibility path for the previous symbol-resolution audit format.
    unresolved = audit.get("unresolved_symbols")
    if unresolved is None:
        unresolved = audit.get("unresolved_symbols_build695")
    if isinstance(unresolved, dict):
        matched = {name: count for name, count in unresolved.items() if name in providers}
        missing = {name: count for name, count in unresolved.items() if name not in providers}
        module_map = audit.get("unresolved_by_module") or audit.get("unresolved_by_module_build695") or {}
        rows = []
        for path, symbols in module_map.items():
            names = set(symbols)
            rows.append({
                "library": path.split("/")[-1],
                "previously_unresolved_unique": len(names),
                "provider_name_matches": len(names & providers),
                "still_unmatched_unique": len(names - providers),
                "unmatched_symbols": sorted(names - providers),
            })
        return {
            "mode": "recheck of previously unresolved symbols; exact-name comparison only",
            "provider_export_count": len(providers),
            "library_count": audit.get("arm32_library_count", len(rows)),
            "totals": {
                "previously_unresolved_unique": len(unresolved),
                "previously_unresolved_occurrences": sum(unresolved.values()),
                "provider_name_matches_unique": len(matched),
                "provider_name_matches_occurrences": sum(matched.values()),
                "still_unmatched_unique": len(missing),
                "still_unmatched_occurrences": sum(missing.values()),
            },
            "libraries": rows,
            "unmatched_symbols": sorted(missing.items(), key=lambda item: (-item[1], item[0])),
            "warning": "This is a delta against an older unresolved-symbol snapshot, not a fresh ELF audit. Name matches do not validate ABI or behavior.",
        }

    raise ValueError("unsupported audit JSON schema: expected 'libraries' or 'unresolved_symbols'")


def self_test():
    basic = {"libraries": [
        {"name": "liba.so", "undefined_symbols": ["memcpy", "JNI_OnLoad", "memcpy"]},
        {"name": "libb.so", "undefined_symbols": ["pthread_create", "unknown_api"]},
    ]}
    result = compare(basic, ["memcpy", "pthread_create"])
    assert result["totals"]["import_occurrences"] == 5
    assert result["totals"]["provider_name_matches_after_peer"] == 3
    assert result["totals"]["unmatched_occurrences"] == 2
    assert result["libraries"][0]["unmatched_symbols"] == ["JNI_OnLoad"]

    fresh = {"libraries": [
        {"name": "liba.so", "undefined_symbol_occurrences": ["peer_api", "provided", "missing", "missing"], "defined_symbols": []},
        {"name": "libb.so", "undefined_symbol_occurrences": ["other"], "defined_symbols": ["peer_api"]},
    ]}
    result = compare(fresh, ["provided"])
    assert result["totals"]["import_occurrences"] == 5
    assert result["totals"]["peer_resolved_occurrences"] == 1
    assert result["totals"]["provider_name_matches_after_peer"] == 1
    assert result["totals"]["unmatched_occurrences"] == 3
    assert result["totals"]["unmatched_unique_names_global"] == 2

    legacy = {"unresolved_symbols": {"old_api": 3, "missing_api": 2},
              "unresolved_by_module": {"liba.so": ["old_api", "missing_api"]},
              "arm32_library_count": 1}
    result = compare(legacy, ["old_api"])
    assert result["totals"]["provider_name_matches_occurrences"] == 3
    assert result["totals"]["still_unmatched_occurrences"] == 2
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
