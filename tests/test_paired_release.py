"""Exercise pair validation and publication rollback with isolated files."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import struct
import sys
import tempfile
import unittest
from unittest import mock
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_paired_release as pair


class PairReleaseTest(unittest.TestCase):
    project = "zt"

    def setUp(self):
        parent = (ROOT / "build").resolve()
        parent.mkdir(parents=True, exist_ok=True)
        self.temporary = tempfile.TemporaryDirectory(prefix="pair-test-", dir=parent)
        self.directory = Path(self.temporary.name).resolve()
        self.assertEqual(self.directory.parent, parent)
        self.addCleanup(self.temporary.cleanup)
        self.stage = self.directory / "stage"
        self.stage.mkdir()
        self.other = "lj" if self.project == "zt" else "zt"
        self.sources = {"product_commit": "a" * 40, "platform_commit": "b" * 40,
                        "product_dirty": None, "platform_dirty": None, "candidate_only": True}
        for board, (_, _, mcu, _, _) in pair.BOARDS.items():
            version = f"top-flying-wing-9.8.7-{self.project}-{board}"
            app = bytearray(struct.pack("<II", 0x20010000, 0x08008009))
            app += b"\x00" * 8 + ("TOP_FLYING_WING_MCU=" + mcu).encode() + b"\x00"
            app += ("TOP_FLYING_WING_FW_VERSION=" + version).encode() + b"\x00"
            app += pair.CAN_MODES[self.project].encode() + b"\0"
            path = self.directory / (board + "-app.bin")
            path.write_bytes(app)
            pair.create_variant(self.stage, board, path, version, self.sources, "test compiler", self.project)

    def refresh(self, board):
        folder = self.stage / board
        path = folder / "manifest.json"
        manifest = json.loads(path.read_text(encoding="utf-8"))
        manifest["artifacts"] = [pair.artifact(folder / item["name"]) for item in manifest["artifacts"]]
        pair.save_json(path, manifest)
        readme = folder / "README_FLASH.md"
        text = readme.read_text(encoding="utf-8")
        import re
        text = re.sub(r"Full SHA-256：[0-9a-f]{64}", "Full SHA-256：" +
                      pair.sha((folder / "TopFlyingWing_Full.bin").read_bytes()), text)
        readme.write_text(text, encoding="utf-8", newline="\n")

    def test_tagged_versions_only(self):
        self.assertTrue(pair.valid_version(pair.DEFAULT_VERSIONS[self.project], "v2", self.project))
        for board, alias in (("v1", "gd"), ("v2", "st")):
            prefix = "top-flying-wing-1.2.3-"
            for suffix in (board, alias):
                self.assertFalse(pair.valid_version(prefix + suffix, board, self.project))
                version = f"{prefix}{self.project}-{suffix}"
                self.assertTrue(pair.valid_version(version, board, self.project))
                self.assertFalse(pair.valid_version(version, board, self.other))
                self.assertFalse(pair.valid_version(version, "v1" if board == "v2" else "v2", self.project))
                self.assertFalse(pair.valid_version(f"top-flying-wing-1.2.123456-{self.project}-{suffix}",
                                                    board, self.project))

    def test_cmake_projects_buses_and_sources(self):
        # GD32's platform attachment requires a cross toolchain even at configure time.
        # Host-only installations can still check the STM32 configuration.
        output = self.directory / "cmake"
        toolchain = (["-DCMAKE_TOOLCHAIN_FILE=cmake/gcc-arm-none-eabi.cmake"]
                     if shutil.which("arm-none-eabi-gcc") else [])

        def configure(project, board="v2", version="", bus="2", bitrate="500000", error=None):
            result = subprocess.run(["cmake", "-S", ROOT / "app", "-B", output, "-G", "Ninja", *toolchain,
                                     "-DTOP_WING_PROJECT=" + project, "-DABOX_BOARD_VERSION=" + board,
                                     "-DTOP_FLYING_WING_APP_FW_VERSION=" + version,
                                     "-DTOP_WING_CAN_BUS=" + bus, "-DWL300D_CAN_BITRATE=" + bitrate],
                                    text=True, capture_output=True)
            if error:
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(error, result.stderr)
                return
            self.assertEqual(result.returncode, 0, result.stderr)
            entries = json.loads((output / "compile_commands.json").read_text(encoding="utf-8"))
            sources = {Path(item["file"]).name: item["command"] for item in entries}
            self.assertIn("TOP_WING_PROJECT=" + project, sources["wing_controller.c"])
            self.assertIn("TOP_WING_CAN_BUS=" + bus, sources["wing_controller.c"])
            self.assertIn("main_gd32.c" if board == "v1" else "main.c", sources)
            optional = {name for name in sources if name.startswith(("anti_pinch_", "ultrasonic_", "wing_power."))}
            expected = {"wing_power.c", "anti_pinch_alarm.c", "anti_pinch_board.c",
                        "ultrasonic_alarm.c", "ultrasonic_board.c", "ultrasonic_monitor.c"}
            self.assertEqual(optional, expected if project == "zt" else set())

        configure(self.project)
        configure("other", error="TOP_WING_PROJECT must be")
        configure(self.project, bus="3", error="TOP_WING_CAN_BUS must be")
        configure(self.project, bitrate="125000", error="WL300D_CAN_BITRATE must be")
        configure(self.project, bus="1", error="CAN1 is reserved" if self.project == "zt" else None)
        configure(self.project, bitrate="250000", error="Leju requires" if self.project == "lj" else None)
        for board, alias in (("v1", "gd"), ("v2", "st")):
            prefix = "top-flying-wing-1.2.3-"
            for suffix in (board, alias):
                if board == "v2" or toolchain:
                    configure(self.project, board, f"{prefix}{self.project}-{suffix}")
                configure(self.project, board, f"{prefix}{self.other}-{suffix}", error="Expected -")
                configure(self.project, board, prefix + suffix, error="Expected -")
            wrong_board = "v2" if board == "v1" else "v1"
            configure(self.project, board, f"{prefix}{self.project}-{wrong_board}", error="Expected -")
            configure(self.project, board, f"top-flying-wing-1.2.123456-{self.project}-{board}", error="Expected -")

    def test_wrong_cli_version_cannot_start_build(self):
        dest = self.directory / "bad"
        for version in (pair.DEFAULT_VERSIONS[self.other], "top-flying-wing-1.2.3-st"):
            result = subprocess.run([sys.executable, "-B", ROOT / "tools/build_paired_release.py",
                                     "--project", self.project, "--version", version, "--candidate", dest],
                                    capture_output=True)
            self.assertEqual(result.returncode, 2)
            self.assertFalse(dest.exists())

    def test_mode_required_and_unambiguous(self):
        right = pair.CAN_MODES[self.project].encode() + b"\0"
        wrong = pair.CAN_MODES[self.other].encode() + b"\0"
        for app in (b"", wrong, right + wrong):
            with self.assertRaisesRegex(ValueError, "CAN session marker"):
                pair.can_metadata(app, self.project)
        for name in ("manifest.json", "release.manifest.json"):
            path = self.stage / "v2" / name
            data = json.loads(path.read_text(encoding="utf-8"))
            data.update(pair.can_metadata(wrong, self.other))
            pair.save_json(path, data)
        with self.assertRaisesRegex(ValueError, "CAN session metadata"):
            pair.validate_pair(self.stage, True, self.project)

    def test_verify_cli_checks_board_pair_project_and_candidate(self):
        cmd = [sys.executable, "-B", ROOT / "tools/verify_release.py", "--project", self.project,
               "--version", f"top-flying-wing-9.8.7-{self.project}-v2"]
        for path in (self.stage, self.stage / "v2"):
            subprocess.run([*cmd, "--candidate", path], check=True, capture_output=True)
            self.assertNotEqual(subprocess.run([*cmd, path], capture_output=True).returncode, 0)
        with self.assertRaisesRegex(ValueError, "version invalid"):
            pair.validate_pair(self.stage, True, self.other)

    def test_candidate_pair_and_formal_gate(self):
        pair.validate_pair(self.stage, True, self.project)
        with self.assertRaises(ValueError):
            pair.validate_pair(self.stage, False, self.project)

    def test_boot_swap_is_rejected_after_manifest_refresh(self):
        folder = self.stage / "v1"
        boot = (self.stage / "v2/ABox_Boot.bin").read_bytes()
        (folder / "ABox_Boot.bin").write_bytes(boot)
        full_path = folder / "TopFlyingWing_Full.bin"
        full = bytearray(full_path.read_bytes())
        full[:pair.APP_OFFSET] = boot
        full_path.write_bytes(full)
        self.refresh("v1")
        with self.assertRaisesRegex(ValueError, "Boot mismatch"):
            pair.validate_pair(self.stage, True, self.project)

    def test_wrong_state_is_rejected_after_hashes_are_refreshed(self):
        folder = self.stage / "v1"
        path = folder / "TopFlyingWing_BootState.bin"
        state = bytearray(path.read_bytes())
        struct.pack_into("<I", state, 24, struct.unpack_from("<I", state, 24)[0] ^ 1)
        struct.pack_into("<I", state, 108, zlib.crc32(state[:108]))
        path.write_bytes(state)
        full_path = folder / "TopFlyingWing_Full.bin"
        full = bytearray(full_path.read_bytes())
        full[pair.STATE_OFFSET:] = state
        full_path.write_bytes(full)
        self.refresh("v1")
        with self.assertRaisesRegex(ValueError, "State/App mismatch"):
            pair.validate_pair(self.stage, True, self.project)

    def test_full_must_exclude_device_config(self):
        path = self.stage / "v2/TopFlyingWing_Full.bin"
        path.write_bytes(path.read_bytes() + b"\xff" * 2048)
        self.refresh("v2")
        with self.assertRaisesRegex(ValueError, "Full image"):
            pair.validate_pair(self.stage, True, self.project)

    def formal_fixture(self):
        sources = {"product_commit": "a" * 40, "platform_commit": "b" * 40,
                   "product_dirty": False, "platform_dirty": False, "candidate_only": False}
        for board in pair.BOARDS:
            folder = self.stage / board
            for name in ("manifest.json", "release.manifest.json"):
                path = folder / name
                data = json.loads(path.read_text(encoding="utf-8"))
                data.update(sources)
                if name == "release.manifest.json":
                    data["immutable"] = True
                pair.save_json(path, data)
        return sources

    def test_replaces_only_one_project(self):
        sources = self.formal_fixture()
        dist = self.directory / "dist"
        with mock.patch.object(pair, "ROOT", self.directory), \
             mock.patch.object(pair, "formal_sources", return_value=sources):
            pair.publish_pair(self.stage, sources, self.project)
            sibling = dist / self.other
            sibling.mkdir()
            (sibling / "old.txt").write_text("keep", encoding="utf-8")
            pair.publish_pair(self.stage, sources, self.project)
            pair.validate_pair(dist / self.project, False, self.project)
            self.assertEqual((sibling / "old.txt").read_text(encoding="utf-8"), "keep")

    def test_failed_replacement_restores_previous_dist(self):
        sources = self.formal_fixture()
        destination = self.directory / "dist" / self.project
        destination.mkdir(parents=True)
        (destination / "old.txt").write_text("previous release", encoding="utf-8")
        original_replace = os.replace

        def fail_publish(src, dst):
            if Path(dst) == destination and ".dist-incoming-" in Path(src).name:
                raise OSError("injected publication failure")
            original_replace(src, dst)

        with mock.patch.object(pair, "ROOT", self.directory), \
             mock.patch.object(pair, "formal_sources", return_value=sources), \
             mock.patch.object(pair.os, "replace", side_effect=fail_publish):
            with self.assertRaisesRegex(OSError, "injected"):
                pair.publish_pair(self.stage, sources, self.project)
        self.assertEqual((destination / "old.txt").read_text(encoding="utf-8"), "previous release")
        self.assertFalse((self.directory / ".dist-publish.lock").exists())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument("--project", choices=("zt", "lj"), default="zt")
    args, remaining = parser.parse_known_args()
    PairReleaseTest.project = args.project
    unittest.main(argv=[sys.argv[0], *remaining])
