"""Check product V4 examples, envelope and Profile fields."""
from __future__ import annotations
import argparse
import json
import re
import os
from pathlib import Path
import subprocess
ROOT = Path(__file__).resolve().parents[1]



def product_protocol():
    path = "docs/protocols/A-BOX飞翼设备业务协议-V4.0.md"
    checkout = Path(os.environ.get("ABOX_PROTOCOL_REPO", ROOT.parent / "ABox_MQTT_Contracts"))
    ref = os.environ.get("ABOX_PROTOCOL_REF", "v4-2026.11.18.1")
    try:
        return subprocess.check_output(
            ["git", "-C", str(checkout), "show", f"{ref}:{path}"], stderr=subprocess.PIPE,
        ).decode("utf-8")
    except subprocess.CalledProcessError as exc:
        raise RuntimeError(
            f"Cannot read {path} at {ref} from {checkout}. "
            "Clone abox-mqtt-contracts or set ABOX_PROTOCOL_REPO to its checkout."
        ) from exc


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", choices=("zt", "lj"))
    parser.add_argument("--packet-test", type=Path)
    args = parser.parse_args()
    if bool(args.project) != bool(args.packet_test):
        parser.error("--project and --packet-test must be specified together")
    text = product_protocol()
    blocks = re.findall(r"```json\s*(.*?)\s*```", text, re.S)
    assert blocks, "no public V4 examples"
    fields = {"motionState", "activeAction", "positionMm", "topLimitMm", "bottomLimitMm",
              "atEndpoint", "faultCode", "controllerOnline", "statusFresh", "safetyStopReason"}
    if args.packet_test:
        packets = json.loads(subprocess.check_output([args.packet_test, "--describe"]))["packets"]
        manifest, heartbeat, state = (p["payload"]["data"] for p in packets)
        profiles = [{"name": "wing", "version": "1.0"}]
        if args.project == "zt":
            profiles.insert(0, {"name": "device_power", "version": "1.0"})
        assert manifest["profiles"] == profiles
        assert manifest["firmware"] == heartbeat["firmware"]
        from build_paired_release import DEFAULT_VERSIONS
        assert manifest["firmware"] == DEFAULT_VERSIONS[args.project]
        assert state["reportName"] == "wing_status"
        blocks.extend(json.dumps(p["payload"], ensure_ascii=False, separators=(",", ":")) for p in packets)
    for index, block in enumerate(blocks, 1):
        obj = json.loads(block)
        assert obj["version"] == "4.0", index
        assert type(obj["timestamp"]) is int and 0 <= obj["timestamp"] <= 9007199254740991, index
        data = obj["data"]
        assert isinstance(data, dict) and "deviceType" not in data and "product" not in data, index
        assert len(block.encode("utf-8")) <= 1024, index
        for field in ("params", "result", "payload"):
            if field in data:
                assert len(json.dumps(data[field], ensure_ascii=False, separators=(",", ":")).encode()) <= 768, index
        if "command" in data:
            assert data["command"] in ("wing_control", "power_on", "power_off", "sync_state"), index
            if data["command"] in ("power_on", "power_off"):
                assert data["params"] is None, index
                if data["command"] == "power_on":
                    assert 0 < data["expiresAt"] - obj["timestamp"] <= 5000, index
                elif "expiresAt" in data:
                    assert data["expiresAt"] > obj["timestamp"], index
            elif data["command"] == "wing_control":
                action = data["params"]["action"]
                assert action in ("ascend", "descend", "stop"), index
                if action != "stop":
                    assert 0 < data["expiresAt"] - obj["timestamp"] <= 5000, index
                else:
                    assert "expiresAt" not in data, index
            else:
                assert data["params"] is None and "expiresAt" not in data, index
        if "reportName" in data:
            assert data["reportName"] in ("wing_status", "wing_position", "power_status"), index
            if data["reportName"] == "wing_status":
                assert data["reportType"] == "state" and set(data["payload"]) == fields, index
            elif data["reportName"] == "wing_position":
                assert data["reportType"] == "telemetry" and set(data["payload"]) == {"positionMm", "statusFresh"}, index
            else:
                assert data["reportType"] == "state" and set(data["payload"]) == {"powerOutputOn"}, index
                assert type(data["payload"]["powerOutputOn"]) is bool, index
        if isinstance(data.get("result"), dict) and "powerOutputOn" in data["result"]:
            assert data["code"] == 200 and type(data["result"]["powerOutputOn"]) is bool, index
        if "profiles" in data:
            profiles = data["profiles"]
            assert all(p in ({"name": "wing", "version": "1.0"},
                             {"name": "device_power", "version": "1.0"}) for p in profiles), index
            assert sum(p["name"] == "wing" for p in profiles) == 1, index
            assert sum(p["name"] == "device_power" for p in profiles) <= 1, index
    print(f"V4 public protocol examples checked: {len(blocks)}")


if __name__ == "__main__":
    main()
