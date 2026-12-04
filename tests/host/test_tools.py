#!/usr/bin/env python3
"""Tests for the repo tooling (checksum generator, asset checker, JIGTEST parser)."""
import importlib.util
import pathlib
import subprocess
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tools"


def load_module(name: str, path: pathlib.Path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


checksums = load_module("spiffs_checksums", TOOLS / "spiffs_checksums.py")
smoke = load_module("smoke", TOOLS / "smoke.py")


class TestChecksums(unittest.TestCase):
    def test_generated_table_matches_assets(self):
        """SPIFFSChecksum.hpp must be in sync with spiffs_image/."""
        self.assertEqual(
            dict(checksums.collect()),
            dict(checksums.parse_existing()),
            "run tools/spiffs_checksums.py --write",
        )

    def test_byte_sum_matches_known_values(self):
        # Sanity-check the algorithm against the first entries in the header.
        entries = dict(checksums.parse_existing())
        self.assertGreater(len(entries), 100)
        for name, expected in list(entries.items())[:5]:
            path = checksums.ASSETS / name.removeprefix("/spiffs/")
            self.assertEqual(checksums.byte_sum(path), expected, name)

    def test_wrap_around_is_uint32(self):
        # JigHWTest::calcChecksum uses uint32_t; make sure we do too.
        self.assertEqual(checksums.byte_sum(checksums.ASSETS / "Splash.raw") & ~0xFFFFFFFF, 0)


class TestAssetRefs(unittest.TestCase):
    def test_all_referenced_assets_exist(self):
        result = subprocess.run(
            [sys.executable, str(TOOLS / "asset_refs.py")],
            capture_output=True, text=True,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


class TestSmokeParser(unittest.TestCase):
    PASS_LOG = """\
ESP-ROM:esp32s3-20210327
[SYSTEM] boot
TEST:begin:001122334455
TEST:startTest:RTC
TEST:endTest:pass
TEST:startTest:SPIFFS
TEST:endTest:pass
TEST:passall
"""

    FAIL_LOG = """\
TEST:begin:001122334455
TEST:startTest:RTC
TEST:endTest:pass
TEST:startTest:SPIFFS
TEST:endTest:fail
TEST:fail:SPIFFS
"""

    NO_START_LOG = """\
ESP-ROM:esp32s3-20210327
[SIM] init complete
"""

    def test_pass(self):
        result = smoke.parse(self.PASS_LOG.splitlines())
        self.assertTrue(result["started"])
        self.assertTrue(result["passed"])
        self.assertEqual(len(result["tests"]), 2)
        self.assertEqual(smoke.report(result), 0)

    def test_fail(self):
        result = smoke.parse(self.FAIL_LOG.splitlines())
        self.assertFalse(result["passed"])
        self.assertEqual(result["failed_test"], "SPIFFS")
        self.assertEqual(smoke.report(result), 1)

    def test_not_started(self):
        result = smoke.parse(self.NO_START_LOG.splitlines())
        self.assertFalse(result["started"])
        self.assertEqual(smoke.report(result), 2)

    def test_panic_detected(self):
        lines = self.PASS_LOG.splitlines() + ["Guru Meditation Error: Core 0 panic'ed"]
        result = smoke.parse(lines)
        self.assertTrue(result["panic"])
        self.assertEqual(smoke.report(result), 1)

    def test_colour_codes_stripped(self):
        lines = ["\x1b[0;33mTEST:begin:abc\x1b[0m", "\x1b[0mTEST:passall"]
        result = smoke.parse(lines)
        self.assertTrue(result["started"])
        self.assertTrue(result["passed"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
