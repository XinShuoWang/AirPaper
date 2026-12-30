"""Check only the SR soldered v20261209 adapter STEP against a Card layout."""
from pathlib import Path
import sys

from model import Card, back, block, cq, envelopes, front, pads, require


def check(path, p=None):
    if p is None:
        p = Card()
    # This revision has U1 near -X on the component side. Rotate it to +Y
    # and turn the components toward -Z. Register the actual PCB seating face.
    ref = cq.importers.importStep(str(path)).rotate((0, 0, 0), (1, -1, 0), 180)
    solids = ref.solids().vals()
    board = max(solids, key=lambda s: s.Volume()).BoundingBox()
    require(len(solids) == 96 and abs(board.zlen-1.6) < 0.001 and
            all(abs(n-34.975) < 0.001 for n in (board.xlen, board.ylen)),
            "Unexpected model, check the axes and PCB datum for this revision")
    assembly = ref.translate((-(board.xmin+board.xmax)/2,
                              p.drv_bottom+p.drv_size/2-(board.ymin+board.ymax)/2,
                              p.drv_base+p.drv_component-board.zmin))
    parts = sorted(assembly.solids().vals(), key=lambda s: -s.Volume())
    extents = [(s, s.BoundingBox()) for s in parts]

    def overlap(name, body):
        # Exclude separated extents before testing each component on the STEP.
        b = body.BoundingBox()
        volume = sum(s.intersect(body).Volume() for s, a in extents
                     if a.xmax >= b.xmin and a.xmin <= b.xmax and
                     a.ymax >= b.ymin and a.ymin <= b.ymax and
                     a.zmax >= b.zmin and a.zmin <= b.zmax)
        require(volume < 1e-5, f"Adapter overlaps {name} by {volume:.6f} mm^3")
        print(f"{name}: {volume:.6f} mm^3 overlap")

    for name, obj in (("back", back(p)), ("front", front(p)), *envelopes(p)):
        if name != "driver":
            overlap(name, obj.val())
    for x, y, w, h, base in list(pads(p))[4:]:
        pad = block(w, h, base-p.pcb_tape, base, x, y, 0.7).val()
        overlap(f"tape at {x}, {y}", pad)
        require(pad.distance(parts[0]) < 1e-5, "Tape misses PCB")
    print("Static fit only. Missing the mating plug, wires, solder and actual FPC landing.")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: check_adapter.py /path/to/SR-EPD37-480X720")
    model, = (Path(sys.argv[1])/"models").glob("*v20261209.step")
    check(model)
