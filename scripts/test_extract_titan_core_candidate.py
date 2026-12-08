#!/usr/bin/env python3
"""Unit tests for Titan Android APEX/CAPEX container handling."""
from __future__ import annotations

import importlib.util
import tempfile
import unittest
import zipfile
from pathlib import Path

MODULE_PATH = Path(__file__).resolve().with_name("extract-titan-core-candidate.py")
SPEC = importlib.util.spec_from_file_location("titan_core_candidate", MODULE_PATH)
if SPEC is None or SPEC.loader is None:
    raise RuntimeError(f"Cannot load extractor module: {MODULE_PATH}")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)
decompress_capex = MODULE.decompress_capex
validate_apex_archive = MODULE.validate_apex_archive


class ApexContainerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="titan-apex-test-")
        self.root = Path(self.temp.name)
        self.work = self.root / "work"
        self.work.mkdir()

    def tearDown(self):
        self.temp.cleanup()

    def make_apex(self, path: Path, payload: bytes = b"APEX-PAYLOAD"):
        with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as archive:
            archive.writestr("apex_manifest.pb", b"manifest-proto")
            archive.writestr("apex_pubkey", b"public-key")
            archive.writestr("apex_payload.img", payload)
        return path

    def test_regular_apex_validation(self):
        apex = self.make_apex(self.root / "com.android.runtime.apex")
        report = validate_apex_archive(apex)
        self.assertEqual(report["payload_bytes"], len(b"APEX-PAYLOAD"))
        self.assertEqual(report["manifest_bytes"], len(b"manifest-proto"))
        self.assertTrue(report["has_public_key"])

    def test_capex_original_apex_is_unwrapped_and_validated(self):
        inner = self.make_apex(self.root / "inner.apex")
        capex = self.root / "com.android.art@30.capex"
        with zipfile.ZipFile(capex, "w", compression=zipfile.ZIP_DEFLATED) as wrapper:
            wrapper.write(inner, "original_apex")
        result = decompress_capex(capex, self.work)
        self.assertEqual(result.name, "com.android.art@30.apex")
        report = validate_apex_archive(result)
        self.assertEqual(report["payload_bytes"], len(b"APEX-PAYLOAD"))
        self.assertTrue(result.is_file())

    def test_capex_missing_original_apex_is_rejected(self):
        capex = self.root / "broken.capex"
        with zipfile.ZipFile(capex, "w") as wrapper:
            wrapper.writestr("not_original_apex", b"wrong")
        with self.assertRaises(ValueError):
            decompress_capex(capex, self.work)

    def test_capex_with_non_apex_payload_is_rejected(self):
        capex = self.root / "bad-inner.capex"
        with zipfile.ZipFile(capex, "w") as wrapper:
            wrapper.writestr("original_apex", b"not a zip file")
        with self.assertRaises(ValueError):
            decompress_capex(capex, self.work)
        self.assertFalse((self.work / "bad-inner.apex").exists())

    def test_apex_with_missing_manifest_is_rejected(self):
        bad = self.root / "bad.apex"
        with zipfile.ZipFile(bad, "w") as archive:
            archive.writestr("apex_payload.img", b"payload")
        with self.assertRaises(ValueError):
            validate_apex_archive(bad)

    def test_capex_does_not_overwrite_existing_destination(self):
        capex = self.root / "sample.capex"
        inner = self.make_apex(self.root / "sample-inner.apex")
        with zipfile.ZipFile(capex, "w") as wrapper:
            wrapper.write(inner, "original_apex")
        destination = self.work / "sample.apex"
        destination.write_bytes(b"keep")
        with self.assertRaises(ValueError):
            decompress_capex(capex, self.work)
        self.assertEqual(destination.read_bytes(), b"keep")


if __name__ == "__main__":
    unittest.main(verbosity=2)
