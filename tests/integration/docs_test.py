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
assert "18" not in mapping.values(), "GPIO18 must remain free"
table = (root / "docs/hardware.md").read_text()
schematic = rows("schematic.svg")
soldering = rows("soldering.svg")
for key, signal, label in [
    ("Busy", "BUSY", "BUSY"), ("Cs", "CS-M", "CS"), ("Clk", "CLK", "CLK"),
    ("Din", "DIN", "SDA"), ("Rst", "RST", "RST"), ("Dc", "D/C", "DC"),
    ("CsS", "CS-S", "商品图未见 CS-S"),
]:
    number = mapping[key]
    pin = "GPIO" + number
    assert f"| {label} | {pin} |" in table, (key, pin, "hardware.md")
    assert any({signal, pin} <= row for row in schematic), (key, pin, "schematic.svg")
    if key != "CsS":
        assert any({label, "IO" + number} <= row for row in soldering), (key, pin, "soldering.svg")
supply_rows = [row for row in soldering if "VCC" in row]
assert len(supply_rows) == 2 and all("3V3" in row for row in supply_rows), "check both VCC labels"
assert any("GND" in row for row in soldering), "missing ground"
for name in ("schematic.svg", "soldering.svg", "routing.svg"):
    diagram = (root / "hardware/wiring" / name).read_text()
    assert all(label in diagram for label in ("3V3", "GND", "VCC")), name
    assert not re.search(r"\b(SW1|PWR_N)\b", diagram), name
print(f"docs: {len(pages)} pages, SVG syntax, seven GPIO assignments, six solder pairs and supply labels passed")
