"""Pack the two print parts and drawings. Exclude reference solids and build files."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED, ZipInfo

root = Path(__file__).resolve().parents[1]
output = root.parents[1] / "build" / "AirPaper-R1-fit-check.zip"
files = ["ORDER.txt", "step/front.step", "step/back.step", "stl/front.stl", "stl/back.stl",
         "drawings/dimensions.svg", "drawings/section.svg", "drawings/assembly.svg",
         "drawings/stops.svg"]


def pack():
    output.parent.mkdir(parents=True, exist_ok=True)
    contents = {name: (root/name).read_bytes() for name in files}
    contents["SHA256SUMS.txt"] = "".join(
        f"{sha256(content).hexdigest()}  {name}\n" for name, content in contents.items()
    ).encode()
    with ZipFile(output, "w") as archive:
        for name, data in contents.items():
            archive.writestr(ZipInfo(name), data, compress_type=ZIP_DEFLATED)
    with ZipFile(output) as archive:
        for name, data in contents.items():
            if archive.read(name) != data:
                raise ValueError(f"Unexpected contents: {name}")
    print(output)


if __name__ == "__main__":
    pack()
