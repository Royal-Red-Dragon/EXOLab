"""Build and run the EXOLab native regression tests with HellForge's Zig."""
import argparse
import json
import re
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SRC = Path(__file__).resolve().parent
RUNTIME_TESTS = {"runtime", "dual_frame_runtime", "passive_runtime", "scout_resource", "hud_heat_latch", "reactor_runtime"}


def check_release_format(root):
    """Keep release notes, manifest, and paired equipment consistent."""
    readme = (root / "README.md").read_text(encoding="utf-8")
    mod = json.loads((root / "hellforge-mod.json").read_bytes())
    pack = json.loads((root / "mechlab-pack.json").read_bytes())
    version = mod["version"]
    if pack["version"] != version:
        raise ValueError("Equipment pack and manifest versions differ")
    sections = ["**REQUIREMENTS:**", "**CHANGE LOG:**", "**KNOWN ISSUES:**"]
    if not readme.startswith("# EXOLab\n") or any(s not in readme for s in sections):
        raise ValueError("Missing EXOLab README heading or release section")
    notes = readme.split(sections[1], 1)[1].strip()
    entry = re.match(r"- v([0-9.]+): \*\*(.+?)\*\*(?: \(Development\))?\n\t- ", notes)
    if not entry or entry[1] != version or mod["description"] != "EXOLab - " + entry[2]:
        raise ValueError("Match the first changelog version and title to the manifest")
    weapons = {w["name"]: w["description"] for w in pack["weapons"]}
    for name, text in weapons.items():
        partner = name.removesuffix(" / Left") + " / Right"
        if name.endswith(" / Left") and partner in weapons and weapons[partner].rstrip(". ") != text.rstrip(". "):
            raise ValueError("Check paired weapon descriptions for " + name)


def run_test(test, zig, output):
    group = test.parent.parent
    name = test.stem.removesuffix("_test")
    exe = Path(output) / (test.stem + ".exe")
    command = [zig, "cc", "-O1", "-UNDEBUG", "-I", group, test]
    if name in RUNTIME_TESTS:
        command.append(SRC / "core/ml_runtime.c")
    args = []
    if name in {"catalog", "weapon_catalog", "external_arsenal", "equipment_picker"}:
        args.append(SRC.parent / "mechlab-pack.json")
    if name == "external_arsenal":
        args.append(SRC.parent / "examples/extended-gatling.mechlab-pack.json")
    for step in [command + ["-o", exe], [exe, *args]]:
        result = subprocess.run(step, capture_output=True, text=True, cwd=SRC.parent)
        if result.returncode:
            return f"FAIL {name} ({result.returncode})\n{result.stderr}{result.stdout}"
    return f"PASS {name}"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("zig", help="Path to zig.exe")
    options = parser.parse_args()
    check_release_format(SRC.parent)
    tests = sorted([*SRC.glob("*/tests/*_test.c"), *SRC.glob("wrench*_test.c")])
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder, ThreadPoolExecutor(4) as pool:
        results = list(pool.map(lambda test: run_test(test, options.zig, folder), tests))
    print("\n".join(results))
    raise SystemExit(any(line.startswith("FAIL") for line in results))
