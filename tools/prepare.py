"""Publish a complete, immutable ESP32Drop tree for each set of build inputs."""
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


source = Path("third_party/ESP32Drop")
patch = Path("patches/esp32drop-stream.patch")
cache = Path(".work/patched")


def version():
    digest = sha256()
    for path in [Path("tools/prepare.py"), Path("tools/prepare.sh"), patch,
                 *sorted(source.rglob("*"))]:
        if path.is_file():
            digest.update(bytes(path) + b"\0")
            digest.update(sha256(path.read_bytes()).digest())
    return digest.hexdigest()


def prepare(key):
    target = cache / key
    library = target / "ESP32Drop"
    if library.is_dir():
        return library

    cache.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=cache) as tmp:
        stage = Path(tmp).resolve()
        shutil.copytree(source, stage, dirs_exist_ok=True)
        # Apply to the copied library in isolation. An enclosing repository
        # would otherwise make git filter paths relative to its own root.
        subprocess.run(["git", "apply", "--whitespace=nowarn", patch.resolve()],
                       cwd=stage, check=True,
                       env={**os.environ, "GIT_CEILING_DIRECTORIES": str(stage.parent)})
        src = stage / "ESP32Drop/src/airdrop"
        if not (src / "core/ad_airpaper.h").is_file() or not any(
            line == "#define ESP32DROP_AIRPAPER_STREAM 1"
            for line in (src / "port/ad_port_esp32.h").read_text().splitlines()
        ):
            raise SystemExit("Missing ESP32Drop streaming adapter")
        if version() != key:
            raise SystemExit("ESP32Drop inputs changed during preparation, retry the build")
        try:
            stage.rename(target)
        except OSError:
            # A concurrent builder may have already published the same version.
            if not library.is_dir():
                raise
    return library


if __name__ == "__main__":
    key = version()
    print(key if sys.argv[1:] == ["--key"] else prepare(key))
