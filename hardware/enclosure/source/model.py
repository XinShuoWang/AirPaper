"""AirPaper R1. Millimetres. Rear origin, +Z toward the viewer, +Y toward the top.

Run this file to regenerate parts, assembly and inspection results. The solids whose
names start with REF are fit envelopes. Never send those parts for fabrication.
"""
from dataclasses import dataclass
from itertools import combinations
from math import pi
from pathlib import Path
from typing import Optional

import cadquery as cq
import trimesh

ROOT = Path(__file__).resolve().parents[1]


@dataclass(frozen=True)
class Card:
    width: float = 68.4
    height: float = 96
    depth: float = 11.8
    radius: float = 4
    wall: float = 1.6
    lid: float = 1.4
    seam: float = 0.15
    lip: float = 1.0
    display_tape: float = 0.20
    glass_w: float = 58
    glass_h: float = 85.64
    glass_t: float = 1.00  # maximum thickness in drawing, excluding PF
    active_w: float = 51.60
    active_h: float = 77.04
    active_top: float = 2.55
    active_y: float = 3
    reveal: float = 0.60
    glass_play: float = 0.45
    pcb_tape: float = 0.20
    stop_play: float = 0.25  # nominal gap per PCB edge, not a press fit
    stop_wall: float = 1.40
    usb_stop_wall: float = 0.80
    stop_engagement: float = 1.00  # above the PCB seating plane
    rib_width: float = 1.40
    mcu_rib: float = 2.20
    drv_rib: float = 4.20
    mcu_w: float = 57.15
    mcu_h: float = 27.94
    mcu_t: float = 6
    mcu_left: float = -31.25
    antenna: float = 6.0
    mcu_y: float = 20
    mcu_base: float = 2.4
    jack_offset: float = -6
    jack_z: float = 3.2  # from underside of PCB
    jack_overhang: float = 2
    port_w: float = 26
    port_h: float = 6.4
    port_r: float = 1.6
    drv_size: float = 35
    drv_bottom: float = -38.5
    drv_base: float = 2.50
    drv_pcb: float = 1.60
    drv_component: float = 4.50
    drv_landing: float = 8.50
    fpc_length: float = 20
    fpc_width: float = 26
    fpc_t: float = 0.12
    # Once measured, the soldered end fixes the straight length, not vice versa.
    fpc_overlap: Optional[float] = None  # PCB lower edge to physical tip
    fpc_root_depth: Optional[float] = None  # screen face to flex centre
    fpc_min_inner: Optional[float] = None  # supplier's static inner bend limit
    fpc_min_lead: float = 2.00  # design assumption pending supplier data
    disc_d: float = 8
    disc_top_x: float = 12
    disc_bottom_x: float = 25.5
    disc_y: float = 40
    mag_t: float = 1
    mag_slack: float = 0.30
    mag_floor: float = 0.8
    mag_rim: float = 1.0
    mag_tape: float = 0.15
    mag_recess: float = 1.30

    @property
    def aa_z(self):
        return self.depth - self.lip - self.display_tape

    @property
    def glass_top(self):
        return self.active_y + self.active_h / 2 + self.active_top

    @property
    def glass_bottom(self):
        return self.glass_top - self.glass_h

    @property
    def jack_y(self):
        return self.mcu_y + self.jack_offset

    @property
    def port_z(self):
        return self.mcu_base + self.jack_z

    @property
    def fpc_start(self):
        depth = self.glass_t / 2 if self.fpc_root_depth is None else self.fpc_root_depth
        return self.aa_z - depth

    @property
    def fpc_end(self):
        return self.drv_base + self.drv_component - self.fpc_t / 2

    @property
    def bend(self):
        return (self.fpc_start - self.fpc_end) / 2

    @property
    def fpc_lead(self):
        if self.fpc_overlap is None:
            return self.fpc_min_lead
        return (self.fpc_length - pi*self.bend - self.drv_bottom +
                self.glass_bottom - self.fpc_overlap) / 2

    @property
    def fpc_tip(self):
        return self.glass_bottom + self.fpc_length - pi * self.bend - 2 * self.fpc_lead


def block(w, h, z0, z1, x=0, y=0, radius=0):
    body = cq.Workplane("XY").box(w, h, z1 - z0, centered=(True, True, False))
    if radius:
        body = body.edges("|Z").fillet(radius)
    return body.translate((x, y, z0))


def cylinder(x, y, d, low, high):
    return cq.Workplane("XY", origin=(x, y, low)).circle(d / 2).extrude(high - low)


def front(p):
    z0, seat = p.lid + p.seam, p.depth - p.lip
    w, h = p.width - 2*p.wall, p.height - 2*p.wall
    shell = block(p.width, p.height, z0, p.depth, radius=p.radius)
    shell = shell.faces(">Z").edges().fillet(0.45)
    shell = shell.cut(block(w, h, z0-1, seat, radius=p.radius-p.wall))
    shell = shell.cut(block(p.active_w+2*p.reveal, p.active_h+2*p.reveal,
                            seat-0.2, p.depth+1, 0, p.active_y, 0.7))
    # Chamfer only the viewing aperture, not the outside fillet.
    shell = shell.edges(cq.selectors.BoxSelector(
        (-p.width/2+2, -p.height/2+2, p.depth-0.01),
        (p.width/2-2, p.height/2-2, p.depth+0.01))).chamfer(0.25)
    port = cq.Workplane("YZ", origin=(-p.width/2-1, p.mcu_y, p.port_z))
    port = port.rect(p.port_w, p.port_h).extrude(p.wall+2).edges("|X").fillet(p.port_r)
    shell = shell.cut(port)
    # Short, interrupted registration lands leave the FPC and glass corners free.
    gl = p.glass_w/2 + p.glass_play
    for sign in (-1, 1):
        for y in (p.glass_top-11, p.glass_bottom+11):
            shell = shell.union(block(w/2-gl+0.1, 6, seat-1.30, seat,
                                      sign*(w/2+gl+0.1)/2, y))
        for outer, inner in ((h/2+0.1, p.glass_top+p.glass_play),
                             (-h/2-0.1, p.glass_bottom-p.glass_play)):
            shell = shell.union(block(5, abs(outer-inner), seat-1.30, seat,
                                      sign*21, (outer+inner)/2))
    return shell


def pads(p):
    for x in (p.mcu_left+7, p.mcu_left+p.mcu_w-17):
        for y in (p.mcu_y-7, p.mcu_y+7):
            yield x, y, 8, 6, p.mcu_base
    # Driver folds over with components toward the back. Land only on its
    # component-free side margins. Check these four sites against the actual PCB.
    for x in (-p.drv_size/2+2, p.drv_size/2-2):
        for y in (p.drv_bottom+5, p.drv_bottom+p.drv_size-4):
            yield x, y, 3, 4, p.drv_base+p.drv_component


def magnets(p):
    """Keep the upper pair inboard of the antenna and the lower pair clear of the flex."""
    for row, x, y in (("T", p.disc_top_x, p.disc_y), ("B", p.disc_bottom_x, -p.disc_y)):
        yield "disc_"+row+"L", -x, y
        yield "disc_"+row+"R", x, y


def stop_profiles(p):
    """L outlines and top Z, shared by the lid and its drawings."""
    gap, wall = p.stop_play, p.stop_wall

    def corner(x, y, sx, sy, reach_x, reach_y, end_wall):
        # Local +u and +v both point outwards from this PCB corner.
        outline = [(-reach_x, gap), (gap, gap), (gap, -reach_y),
                   (gap+end_wall, -reach_y), (gap+end_wall, gap+wall),
                   (-reach_x, gap+wall)]
        return [(x+sx*u, y+sy*v) for u, v in outline]

    for sx in (-1, 1):
        for sy in (-1, 1):
            x = p.mcu_left if sx < 0 else p.mcu_left+p.mcu_w
            y = p.mcu_y+sy*p.mcu_h/2
            end = p.usb_stop_wall if sx < 0 else wall
            yield corner(x, y, sx, sy, 4, 3.5, end), p.mcu_base+p.stop_engagement

            x = sx*p.drv_size/2
            y = p.drv_bottom if sy < 0 else p.drv_bottom+p.drv_size
            top = p.drv_base+p.drv_component+p.stop_engagement
            yield corner(x, y, sx, sy, 3.5, 7 if sy < 0 else 4.5, wall), top


def rib_profiles(p):
    """Outside face centre and outward run (x, y, dx, dy), crest Z."""
    offset = p.stop_play+p.stop_wall
    right = p.mcu_left+p.mcu_w
    low = p.mcu_base+p.stop_engagement-0.4
    high = p.drv_base+p.drv_component+p.stop_engagement-0.6
    for sign in (-1, 1):
        # The USB side has only 0.30 mm to the case wall. Brace its return
        # along Y, leaving the two sockets and the frame insertion path open.
        y = p.mcu_y+sign*p.mcu_h/2
        for x in (p.mcu_left+0.6, right):
            yield x, y+sign*offset, 0, sign*p.mcu_rib, low
        yield right+offset, y-sign*2, p.mcu_rib, 0, low

        # U1 and the ribbon occupy the middle of the driver. Back each corner
        # in both axes, keeping the lower side ribs above the magnet pockets.
        x = sign*p.drv_size/2
        y = p.drv_bottom+p.drv_size
        yield x, y+offset, 0, p.drv_rib-0.4, high
        yield x, p.drv_bottom-offset, 0, -(p.drv_rib-0.4), high
        for at in (y-2, p.drv_bottom+5):
            yield x+sign*offset, at, sign*p.drv_rib, 0, high


def rib(p, x, y, dx, dy, top):
    # The local XY section is in the outward / upward plane. Extruding it
    # about the centreline joins the stop and the lid along both flat legs.
    run = abs(dx)+abs(dy)
    plane = cq.Plane((x, y, 0), xDir=(dx, dy, 0), normal=(dy, -dx, 0))
    section = [(0, top), (run, p.lid), (0, p.lid)]
    return cq.Workplane(plane).polyline(section).close().extrude(p.rib_width/2, both=True)


def back(p):
    lid = block(p.width, p.height, 0, p.lid, radius=p.radius)
    lid = lid.faces("<Z").edges().fillet(0.4)
    rim_top = p.mag_floor+p.mag_recess
    d = p.disc_d + 2*p.mag_slack
    for _, x, y in magnets(p):
        lid = lid.union(cylinder(x, y, d+2*p.mag_rim, p.lid-0.1, rim_top))
        lid = lid.cut(cylinder(x, y, d, p.mag_floor, rim_top+1))
    for x, y, w, h, base in pads(p):
        lid = lid.union(block(w, h, p.lid-0.1, base-p.pcb_tape, x, y, 0.7))
    for points, top in stop_profiles(p):
        # No lip over the board. Bevel the entry edge to guide a straight drop.
        stop = (cq.Workplane("XY", origin=(0, 0, p.lid)).polyline(points).close()
                .extrude(top-p.lid).edges("|Z").fillet(0.25).edges(">Z").chamfer(0.15))
        lid = lid.union(stop)
    for profile in rib_profiles(p):
        lid = lid.union(rib(p, *profile))
    return lid


def ribbon(p):
    # Unrolled centre line: short straight, half circle, landing straight.
    # Use the full terminal width for the whole sweep as a lateral keep-out.
    y0 = p.glass_bottom
    y = y0 - p.fpc_lead
    z = (p.fpc_start + p.fpc_end) / 2
    ro, ri = p.bend + p.fpc_t/2, p.bend - p.fpc_t/2
    require(ri > 0 and p.fpc_t > 0, "Invalid FPC thickness or bend")
    require(p.fpc_min_inner is None or ri >= p.fpc_min_inner,
            "FPC inner radius is below the specified limit")
    require(0 < p.fpc_min_lead <= p.fpc_lead, "FPC bends too near the glass")
    require(p.aa_z-p.glass_t <= p.fpc_start <= p.aa_z, "Check FPC exit plane")
    return (cq.Workplane("YZ", origin=(-p.fpc_width/2, 0, 0))
            .moveTo(y0, z+ro).lineTo(y, z+ro)
            .threePointArc((y-ro, z), (y, z-ro))
            .lineTo(p.fpc_tip, z-ro).lineTo(p.fpc_tip, z-ri).lineTo(y, z-ri)
            .threePointArc((y-ri, z), (y, z+ri)).lineTo(y0, z+ri)
            .close().extrude(p.fpc_width))


def envelopes(p):
    z = p.aa_z
    yield "glass", block(p.glass_w, p.glass_h, z-p.glass_t, z, 0,
                         p.glass_top-p.glass_h/2)
    yield "FPC_route", ribbon(p)
    mcu = block(p.mcu_w, p.mcu_h, p.mcu_base, p.mcu_base+p.mcu_t,
                p.mcu_left+p.mcu_w/2, p.mcu_y)
    mcu = mcu.union(block(p.antenna, 18, p.mcu_base+1.6, p.mcu_base+2.8,
                          p.mcu_left+p.mcu_w+p.antenna/2, p.mcu_y))
    for offset in (p.jack_offset, -p.jack_offset):
        jack = block(p.jack_overhang, 9.2, p.port_z-1.6, p.port_z+1.6,
                     p.mcu_left-p.jack_overhang/2, p.mcu_y+offset)
        mcu = mcu.union(jack)
    yield "ESP32_S3", mcu
    plane = p.drv_base+p.drv_component
    driver = block(p.drv_size, p.drv_size, plane, plane+p.drv_pcb,
                   0, p.drv_bottom+p.drv_size/2)
    underside = block(p.drv_size, p.drv_size-p.drv_landing, p.drv_base, plane,
                      0, p.drv_bottom+(p.drv_size+p.drv_landing)/2)
    for x in (-p.drv_size/2+2, p.drv_size/2-2):
        underside = underside.cut(block(4, 5, p.drv_base-1, plane+1,
                                        x, p.drv_bottom+p.drv_size-4))
    driver = driver.union(underside)
    yield "driver", driver
    low = p.mag_floor+p.mag_tape
    for name, x, y in magnets(p):
        yield name, cylinder(x, y, p.disc_d, low, low+p.mag_t)


def require(valid, message):
    if not valid:
        raise ValueError(message)


def check_fit(p, shapes):
    """Verify the stops and the assembly path on the finished solid."""
    lid = shapes["back"].val()
    require(p.mcu_left-p.stop_play-p.usb_stop_wall >= -p.width/2+p.wall+0.2,
            "USB stop too close to the front wall")
    require(p.stop_play > 0 and 0.15 < p.stop_engagement < p.drv_pcb,
            "Check stop gap and engagement")
    require(p.drv_size/2-3.5 >= p.fpc_width/2+0.5, "Stop enters FPC margin")
    for name in ("REF_ESP32_S3", "REF_driver"):
        board = shapes[name]
        for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            # One-axis travel should end on two separate corner faces.
            for travel, contacts in ((p.stop_play, 0), (p.stop_play+0.05, 2)):
                moved = board.translate((dx*travel, dy*travel, 0))
                hits = lid.intersect(moved.val()).Solids()
                require(len(hits) == contacts, f"{name} stop at {dx,dy}, {travel:g} mm")

    # Insert all discs straight into the open back, including the tape zone.
    for name, x, y in magnets(p):
        path = cylinder(x, y, p.disc_d, p.mag_floor, p.depth)
        require(lid.intersect(path.val()).Volume() < 1e-5, name+" insertion")
    print(f"Both boards: paired stops at ±{p.stop_play:g} mm in X/Y, disc paths clear")

    # Front face down. Keep the glass, folded flex and driver together at
    # their final positions. Moving the glass alone could pull on the flex.
    stack = [shapes[name].val() for name in
             ("front", "REF_glass", "REF_FPC_route", "REF_driver")]
    offsets = [-i/4 for i in range(40, -1, -1)]
    module = cq.Compound.makeCompound(stack[1:])
    for z in offsets:
        require(module.translate((0, 0, z)).intersect(stack[0]).Volume() < 1e-5,
                f"Folded display insertion clash: Z offset {z:g} mm")
    fixed = cq.Compound.makeCompound(stack)
    mcu = shapes["REF_ESP32_S3"].val()
    # Tilt the antenna away from the glass, enter from the open back, slide
    # the USB sockets into the side window and level about their common axis.
    face = p.mcu_left-p.jack_overhang
    pivot, axis = (face, 0, p.port_z), (face, 1, p.port_z)
    poses = ([(15, 1.5, -i/4) for i in range(45, -1, -1)] +
             [(15, i/10, 0) for i in range(14, -1, -1)] +
             [(i/2, 0, 0) for i in range(29, -1, -1)])
    for angle, x, z in poses:
        part = mcu.rotate(pivot, axis, angle).translate((x, 0, z))
        require(part.intersect(fixed).Volume() < 1e-5,
                f"MCU insertion clash: {angle:g}°, offset ({x:g}, {z:g}) mm")

    # Hold both boards in registration while lowering the back with its
    # magnets. The wiring, temporary supports and adhesive need a dry fit.
    fixed = cq.Compound.makeCompound([*stack, mcu])
    rear = cq.Compound.makeCompound([lid, *(shapes["REF_"+name].val()
                                           for name, _, _ in magnets(p))])
    for z in offsets:
        part = rear.translate((0, 0, z))
        require(part.intersect(fixed).Volume() < 1e-5,
                f"Back closure clash: Z offset {z:g} mm")
    print(f"Display insertion: {len(offsets)} poses, MCU insertion: {len(poses)} poses, "
          f"back closure: {len(offsets)} poses, "
          "clear with folded flex in place")


def check_clearance(p, shapes):
    # Gauge for the cable overmould until it reaches the receptacle face.
    face = p.mcu_left-p.jack_overhang
    plug = (cq.Workplane("YZ", origin=(face-10, p.jack_y, p.port_z))
            .rect(13, 5.4).extrude(10).edges("|X").fillet(1.3))
    items = {**shapes, "plug_gauge": plug}
    # Only one plug at a time. Check its second seating position independently.
    other_plug = plug.translate((0, -2*p.jack_offset, 0))
    for name, obj in shapes.items():
        require(other_plug.val().intersect(obj.val()).Volume() < 1e-5, "Second port / "+name)
    require(p.mcu_left < -p.width/2+p.wall+2, "USB location out of range")
    require(p.mcu_left+p.mcu_w+p.antenna <= p.width/2-p.wall-0.3, "Antenna clearance")
    require(p.glass_bottom-p.fpc_lead-p.bend-p.fpc_t/2 >= -p.height/2+p.wall+0.3,
            "FPC approaches bottom wall")
    require(p.mag_t+p.mag_tape <= p.mag_recess, "Magnet stands proud of its recess")
    require(p.fpc_tip > p.drv_bottom+2, "FPC lands less than 2 mm on the PCB")
    require(p.fpc_tip < p.drv_bottom+p.drv_landing, "FPC exceeds its landing zone")
    require(p.port_z-p.port_h/2-p.lid-p.seam >= 0.8, "USB bridge below 0.8 mm")
    for name, shape in items.items():
        require(len(shape.solids().vals()) == 1 and shape.val().isValid(), name)
    for (a, first), (b, second) in combinations(items.items(), 2):
        overlap = first.val().intersect(second.val()).Volume()
        require(overlap < 1e-5, f"{a} / {b}: {overlap:.5f} mm^3 overlap")
    print(f"{len(items)} bodies including plug gauge: all intersections < 1e-5 mm^3")


def export(p, *, root=None, assembly_name="AirPaper_R1"):
    root = ROOT if root is None else Path(root)
    if None in (p.fpc_overlap, p.fpc_root_depth, p.fpc_min_inner):
        print("FIT STUDY ONLY: FPC attachment or bend limit unverified")
    print(f"FPC straight {p.fpc_lead:.3f}, inner R{p.bend-p.fpc_t/2:.3f}, "
          f"bottom gap {p.glass_bottom-p.fpc_lead-p.bend-p.fpc_t/2+p.height/2-p.wall:.3f} mm")
    parts = {"front": front(p), "back": back(p)}
    refs = {"REF_"+name: solid for name, solid in envelopes(p)}
    shapes = {**parts, **refs}
    check_clearance(p, shapes)
    check_fit(p, shapes)
    for ext in ("step", "stl"):
        (root/ext).mkdir(exist_ok=True)
    for name, obj in parts.items():
        step = root/"step"/f"{name}.step"
        stl = root/"stl"/f"{name}.stl"
        cq.exporters.export(obj, str(step))
        cq.exporters.export(obj, str(stl), tolerance=0.015, angularTolerance=0.10)
        body = cq.importers.importStep(str(step))
        require(body.val().isValid() and len(body.solids().vals()) == 1, name)
        volume = body.val().Volume()
        require(abs(obj.val().Volume()-volume) < 0.001, "STEP round trip")
        mesh = trimesh.load_mesh(stl)
        require(mesh.is_volume and mesh.body_count == 1, "STL is not one oriented closed solid")
        require(abs(mesh.volume/volume-1) < 0.001, "STL volume differs by more than 0.1%")
        print(f"{name}: STEP {volume:.2f} mm^3, STL {mesh.volume:.2f} mm^3, "
              f"{len(mesh.faces)} triangles, watertight")
    assembly = cq.Assembly(name=assembly_name)
    for name, obj in shapes.items():
        color = (0.96,0.93,0.86) if name in parts else (0.16,0.40,0.35)
        if name == "REF_glass":
            color = (0.69,0.73,0.72)
        if name == "REF_FPC_route":
            color = (0.86,0.50,0.10)
        if name.startswith("REF_disc_"):
            color = (0.35,0.37,0.42)
        assembly.add(obj, name=name, color=cq.Color(*color))
    path = root/"step"/"assembly.step"
    assembly.export(str(path))
    loaded = cq.importers.importStep(str(path))
    require(len(loaded.solids().vals()) == len(shapes) and loaded.val().isValid(), "assembly")
    print(f"Assembly: {len(shapes)} solids, FPC R{p.bend:.2f}, PCB overlap {p.fpc_tip-p.drv_bottom:.2f} mm")


if __name__ == "__main__":
    export(Card())
