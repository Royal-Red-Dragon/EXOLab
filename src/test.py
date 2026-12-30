"""Build and run the EXOLab native regression tests with HellForge's Zig."""
import argparse
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SRC = Path(__file__).resolve().parent
RUNTIME_TESTS = {"runtime", "dual_frame_runtime", "passive_runtime", "scout_resource", "hud_heat_latch", "reactor_runtime"}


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
    tests = sorted([*SRC.glob("*/tests/*_test.c"), *SRC.glob("wrench*_test.c")])
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder, ThreadPoolExecutor(4) as pool:
        results = list(pool.map(lambda test: run_test(test, options.zig, folder), tests))
    print("\n".join(results))
    raise SystemExit(any(line.startswith("FAIL") for line in results))
