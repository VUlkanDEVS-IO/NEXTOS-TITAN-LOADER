#!/usr/bin/env python3
"""Compare APK ELF imports with Titan exports after resolving sibling APK libraries."""
import argparse
import collections
import json
import sys


def compare(audit, provider_names):
    providers = set(provider_names)
    libraries = audit.get("libraries", [])
    global_import_names = set()
    global_unmatched_names = set()
    rows = []
    totals = collections.Counter()

    for lib in libraries:
        name = lib.get("name", lib.get("library", "<unnamed>")).split("/")[-1]
        occurrences = lib.get("undefined_symbol_occurrences")
        if occurrences is None:
            occurrences = lib.get("undefined_symbols", [])
        occurrences = list(occurrences)
        unique_imports = set(occurrences)
        global_import_names.update(unique_imports)

        peer_exports = set()
        for peer in libraries:
            peer_name = peer.get("name", peer.get("library", "<unnamed>")).split("/")[-1]
            if peer_name != name:
                peer_exports.update(peer.get("defined_symbols", []))

        peer_resolved = [symbol for symbol in occurrences if symbol in peer_exports]
        after_peer = [symbol for symbol in occurrences if symbol not in peer_exports]
        provider_matches = [symbol for symbol in after_peer if symbol in providers]
        unmatched = [symbol for symbol in after_peer if symbol not in providers]
        unmatched_unique = sorted(set(unmatched))
        global_unmatched_names.update(unmatched_unique)

        totals["import_occurrences"] += len(occurrences)
        totals["peer_resolved_occurrences"] += len(peer_resolved)
        totals["provider_name_matches_after_peer"] += len(provider_matches)
        totals["unmatched_occurrences"] += len(unmatched)
        rows.append({
            "library": name,
            "import_occurrences": len(occurrences),
            "unique_import_names": len(unique_imports),
            "peer_resolved_occurrences": len(peer_resolved),
            "provider_name_matches_after_peer": len(provider_matches),
            "unmatched_occurrences": len(unmatched),
            "unmatched_unique_names": len(unmatched_unique),
            "unmatched_symbols": unmatched_unique,
        })

    return {
        "mode": "ELF import occurrences; peer exports removed before exact-name provider comparison",
        "provider_export_count": len(providers),
        "library_count": len(rows),
        "totals": {
            **dict(totals),
            "unique_import_names_global": len(global_import_names),
            "unmatched_unique_names_global": len(global_unmatched_names),
        },
        "libraries": rows,
        "warning": "Static name comparison only. A matching name does not prove ABI, symbol-version, calling-convention, or behavioral compatibility. Required unresolved imports must continue to block loading.",
    }


def self_test():
    audit = {"libraries": [
        {"name": "liba.so", "undefined_symbol_occurrences": [
            "memcpy", "JNI_OnLoad", "memcpy", "peer_only"
        ]},
        {"name": "libb.so", "undefined_symbol_occurrences": [
            "pthread_create", "unknown_api"
        ], "defined_symbols": ["peer_only"]},
    ]}
    result = compare(audit, ["memcpy", "pthread_create"])
    assert result["totals"] == {
        "import_occurrences": 6,
        "peer_resolved_occurrences": 1,
        "provider_name_matches_after_peer": 3,
        "unmatched_occurrences": 2,
        "unique_import_names_global": 5,
        "unmatched_unique_names_global": 2,
    }
    assert result["libraries"][0]["unmatched_symbols"] == ["JNI_OnLoad"]
    assert result["provider_export_count"] == 2
    print("Peer-aware native provider coverage self-test: PASS")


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
        parser.error("provide the ELF audit JSON and ARM32 provider symbol list, or --self-test")
    try:
        with open(args.audit_json, encoding="utf-8-sig") as stream:
            audit = json.load(stream)
        with open(args.provider_symbols, encoding="utf-8-sig") as stream:
            names = [line.strip() for line in stream if line.strip() and not line.startswith("#")]
        if len(names) != len(set(names)):
            raise ValueError("provider symbol list contains duplicate names")
        report = compare(audit, names)
        rendered = json.dumps(report, indent=2, ensure_ascii=False)
        if args.output:
            with open(args.output, "w", encoding="utf-8") as stream:
                stream.write(rendered + "\n")
        print(rendered)
        return 0
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
