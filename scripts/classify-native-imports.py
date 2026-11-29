#!/usr/bin/env python3
"""Classify undefined ELF imports from audit-native-libs.py JSON; never loads ELF code."""
import argparse
import collections
import json
import sys

PREFIXES = [
    ("jni", ("JNI_", "Java_")),
    ("android-asset/native", ("AAsset", "ANative", "AConfiguration", "ALooper", "ASensor")),
    ("egl/gles", ("egl", "gl", "EGL", "GLES")),
    ("android-log", ("__android_log_",)),
    ("pthread/synchronization", ("pthread_", "sem_", "pthread_once")),
    ("dynamic-loader", ("dl",)),
    ("c++-abi", ("_Z", "__cxa", "__gxx", "_Unwind_", "typeinfo")),
    ("aeabi/compiler-runtime", ("__aeabi_",)),
    ("libc-memory/string", ("mem", "str", "wcs")),
    ("math", ("sin", "cos", "tan", "sqrt", "pow", "exp", "log", "floor", "ceil", "atan")),
    ("network", ("socket", "connect", "send", "recv", "getaddrinfo", "gethostby", "inet_", "htons", "ntohs")),
    ("time", ("clock_", "gettimeofday", "nanosleep", "time")),
    ("file/io", ("open", "close", "read", "write", "stat", "fopen", "fread", "fwrite", "ioctl")),
]

def classify(symbol):
    for category, prefixes in PREFIXES:
        if symbol.startswith(prefixes):
            return category
    return "other-review-required"

def summarize(report, soname):
    libs = [x for x in report.get("libraries", []) if x.get("name", "").split("/")[-1] == soname]
    if len(libs) != 1:
        raise ValueError(f"expected exactly one {soname}, found {len(libs)}")
    symbols = libs[0].get("undefined_symbols", [])
    groups = collections.defaultdict(list)
    for symbol in sorted(set(symbols)):
        groups[classify(symbol)].append(symbol)
    return {"library": soname, "unique_undefined_symbols": len(set(symbols)),
            "categories": {k: {"count": len(v), "symbols": v}
                           for k, v in sorted(groups.items())}}

def self_test():
    assert classify("eglCreateContext") == "egl/gles"
    assert classify("pthread_mutex_lock") == "pthread/synchronization"
    assert classify("__aeabi_memcpy") == "aeabi/compiler-runtime"
    assert classify("mystery_supercell_api") == "other-review-required"
    print("Native import classifier self-test: PASS")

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
            result = summarize(json.load(f), a.library)
        print(json.dumps(result, indent=2, ensure_ascii=False))
        return 0
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

if __name__ == "__main__":
    sys.exit(main())
