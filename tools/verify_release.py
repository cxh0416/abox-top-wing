#!/usr/bin/env python3
"""Validate a local wing pair or one board using the same checks as publication."""

import argparse
import json
from pathlib import Path
import struct

from build_paired_release import BOARDS, CAN_MODES, require, validate_pair, validate_variant


def summary(manifest):
    images = {item["name"]: item for item in manifest["artifacts"]}
    app = images["TopFlyingWing_App.bin"]
    full = images["TopFlyingWing_Full.bin"]
    return {"product": manifest["product"], "project": manifest["project"],
            "version": manifest["firmware_version"], "mcu": manifest["mcu"],
            "can_session_mode": manifest["can_session_mode"],
            "idle_status_poll_enabled": manifest["idle_status_poll_enabled"],
            "boot_version": manifest["boot_version"],
            "boot_state": manifest["boot_state_initialization"],
            "app_size": app["size"], "app_crc32": app["crc32"], "app_sha256": app["sha256"],
            "full_size": full["size"], "full_sha256": full["sha256"]}


def verify(directory, expected_version=None, *, project, candidate=False):
    directory = Path(directory)
    if (directory / "manifest.json").is_file():
        board = json.loads((directory / "manifest.json").read_text(encoding="utf-8"))["hardware_target"]
        require(board in BOARDS, "unknown board")
        if directory.name in BOARDS:
            require(board == directory.name, "board directory mismatch")
        manifest = validate_variant(directory, board, candidate, project)
        result = summary(manifest)
        version = result["version"]
    else:
        pair = validate_pair(directory, candidate, project)
        result = {board: summary(item) for board, item in pair.items()}
        version = result["v2"]["version"]
    if expected_version is not None:
        require(version == expected_version, "unexpected release version")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--project", required=True, choices=CAN_MODES)
    parser.add_argument("--version", help="expected version (V2 when verifying a pair)")
    parser.add_argument("--candidate", action="store_true", help="require a candidate instead of a formal release")
    args = parser.parse_args()
    try:
        result = verify(args.directory, args.version, project=args.project, candidate=args.candidate)
    except (ValueError, KeyError, OSError, struct.error) as error:
        raise SystemExit(f"Release validation failed: {error}") from error
    print("Candidate verified" if args.candidate else "Formal release verified")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
