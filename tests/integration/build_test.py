"""Exercise incremental and parallel builds without editing the working tree."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import shutil
import subprocess
import tempfile


root = Path(__file__).resolve().parents[2]
consumers = ("drop_test", "pipeline_test", "board_test", "board_debug_test")


def build(directory, out="build/host", names=(*consumers, "render_test")):
    subprocess.run(
        ["make", "-j4", f"B={out}", *(f"{out}/{name}" for name in names)],
        cwd=directory, check=True, stdout=subprocess.DEVNULL,
    )


with tempfile.TemporaryDirectory() as tmp:
    # A source archive can live inside another Git working tree.
    subprocess.run(["git", "init", "-q", tmp], check=True)
    work = Path(tmp) / "checkout"
    work.mkdir()
    shutil.copy(root / "Makefile", work)
    for folder in ("firmware", "third_party", "patches", "tools", "tests"):
        shutil.copytree(root / folder, work / folder)

    # Cleaning or previewing a single file needs no Python build helpers.
    subprocess.run(["make", "-n", "PYTHON=false", "clean", "build/host/preview"],
                   cwd=work, check=True, stdout=subprocess.DEVNULL)

    def times():
        return {name: (work / "build/host" / name).stat().st_mtime_ns
                for name in (*consumers, "render_test")}

    # Two make processes share the initially empty dependency cache.
    with ThreadPoolExecutor(max_workers=2) as pool:
        other = pool.submit(build, work, "build/other", ("drop_test",))
        build(work)
        other.result()
    subprocess.run(["build/other/drop_test"], cwd=work, check=True)
    baseline = times()
    build(work)
    assert times() == baseline, "unchanged inputs rebuilt a test"

    header = work / "third_party/ESP32Drop/ESP32Drop/src/airdrop/core/ad_pack.h"
    patch = work / "patches/esp32drop-stream.patch"
    inputs = (header, patch, work / "tools/prepare.sh")
    originals = {path: path.read_bytes() for path in inputs}
    for source in inputs:
        before = times()
        with source.open("a") as f:
            f.write("\n")
        build(work)
        after = times()
        for name in consumers:
            assert after[name] != before[name], f"{source.name} did not rebuild {name}"
        assert after["render_test"] == baseline["render_test"]

    valid = patch.read_bytes()
    patch.write_text("invalid patch\n")
    failed = subprocess.run(["make", "build/host/drop_test"], cwd=work, capture_output=True)
    assert failed.returncode != 0, "invalid patch silently reused an old build"
    patch.write_bytes(valid)
    build(work)
    assert times() == after, "failed preparation invalidated the last good build"
    # Both keys are valid. Public paths must now return to the first generation.
    for path, data in originals.items():
        path.write_bytes(data)
    build(work)
    assert times() == baseline, "returning to the first key left stale links or rebuilt it"
    print("build: nested, parallel, input edits, recovery and cache switching passed")
