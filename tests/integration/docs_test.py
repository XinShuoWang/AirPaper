"""Check local navigation and the three descriptions of the firmware pin map."""
from collections import defaultdict
from pathlib import Path
import re
from urllib.parse import unquote, urlsplit
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[2]
folders = [root / "docs", root / "hardware", root / "tests/fixtures"]
pages = [root / "README.md", root / "third_party/README.md"]
pages.extend(page for folder in folders for page in folder.rglob("*.md"))
for page in pages:
    for url in re.findall(r"\]\(([^)\s]+)\)", page.read_text()):
        link = urlsplit(url)
        if link.scheme or link.netloc:
            continue
        target = page.parent / unquote(link.path) if link.path else page
        assert target.exists(), f"{page}: missing {url}"
        if link.fragment and target.suffix == ".md":
            headings = re.findall(r"^#+ (.+)$", target.read_text(), re.MULTILINE)
            anchors = {re.sub(r"[^\w -]", "", s.lower()).replace(" ", "-") for s in headings}
            assert unquote(link.fragment).lower() in anchors, f"{page}: missing anchor {url}"

for folder in folders:
    for svg in folder.rglob("*.svg"):
        assert ET.parse(svg).getroot().tag == "{http://www.w3.org/2000/svg}svg", svg


def rows(name):
    """Collect labels on the same horizontal line of the drawing."""
    drawing = ET.parse(root / "hardware/wiring" / name)
    labels = defaultdict(set)
    for text in drawing.findall(".//{*}text"):
        labels[text.get("y")].add(text.text)
    return labels.values()


pins = (root / "firmware/AirPaper/src/board/pcb20261113.h").read_text()
mapping = dict(re.findall(r"(\w+) = GPIO_NUM_(\d+)", pins))
table = (root / "docs/hardware.md").read_text()
schematic = rows("schematic.svg")
soldering = rows("soldering.svg")
for key, signal, label in [
    ("Busy", "BUSY", "BUSY"), ("Cs", "CS-M", "CS"), ("Clk", "CLK", "CLK"),
    ("Din", "DIN", "SDA"), ("Rst", "RST", "RST"), ("Dc", "D/C", "DC"),
    ("CsS", "CS-S", "商品图未见 CS-S"), ("PwrN", "PWR_N", "外接负载开关使能端"),
]:
    number = mapping[key]
    pin = "GPIO" + number
    assert f"| {label} | {pin} |" in table, (key, pin, "hardware.md")
    assert any({signal, pin} <= row for row in schematic), (key, pin, "schematic.svg")
    if key not in ("CsS", "PwrN"):
        assert any({label, "IO" + number} <= row for row in soldering), (key, pin, "soldering.svg")
print(f"docs: {len(pages)} pages, SVG syntax, eight GPIO assignments and six solder pairs passed")
