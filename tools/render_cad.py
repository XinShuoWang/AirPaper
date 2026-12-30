"""Reproducible orthographic views of the R1 case. See docs/assets/renders/."""
import argparse
import json
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
model = root / "hardware/enclosure"
cache = root / "build/cad-preview"


def extract():
    # Keep Blender and the CAD kernel in separate interpreters.
    sys.path.insert(0, str(model / "source"))
    from model import Card, envelopes
    import cadquery as cq

    cache.mkdir(exist_ok=True, parents=True)
    c = Card()
    parts = dict(envelopes(c))
    for name, body in parts.items():
        cq.exporters.export(body, str(cache / f"{name}.stl"), tolerance=0.02)
    (cache / "layout.json").write_text(json.dumps({
        "parts": list(parts), "depth": c.depth,
        "ports": [c.mcu_left - c.jack_overhang, c.mcu_y, c.port_z, c.jack_offset],
        "aa": [c.active_w, c.active_h, c.active_y, c.aa_z],
    }, indent=2))


def render(draft, views=None):
    import bpy
    from math import pi, cos, sin
    from mathutils import Matrix, Vector

    layout = json.loads((cache / "layout.json").read_text())
    depth = layout["depth"]
    w, h, y, z = layout["aa"]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 4 if draft else 32
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 5
    scene.render.resolution_percentage = 44 if draft else 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.world = bpy.data.worlds.new("Studio")
    scene.world.color = (0.45, 0.46, 0.5)
    camera = bpy.data.cameras.new("Orthographic camera")
    camera.type = "ORTHO"
    scene.camera = bpy.data.objects.new("Camera", camera)
    scene.collection.objects.link(scene.camera)

    def material(label, rgb, metal=0):
        mat = bpy.data.materials.new(label)
        mat.use_nodes = True
        bsdf = mat.node_tree.nodes.get("Principled BSDF")
        bsdf.inputs["Base Color"].default_value = (*rgb, 1)
        bsdf.inputs["Metallic"].default_value = metal
        bsdf.inputs["Roughness"].default_value = 0.48
        return mat

    case = material("Resin", (0.88, 0.83, 0.72))
    glass = material("Paper", (0.74, 0.72, 0.65))
    board = material("PCB envelope", (0.023, 0.17, 0.139))
    foil = material("Flex", (0.83, 0.31, 0.035), 0.25)
    magnet = material("Magnet", (0.34, 0.37, 0.38), 0.75)
    parts = {}
    for name in ["front", "back", *layout["parts"]]:
        path = model / "stl" if name in ("front", "back") else cache
        bpy.ops.wm.stl_import(filepath=str(path / f"{name}.stl"))
        obj = bpy.context.object
        obj.name = name
        if name in ("front", "back"):
            mat = case
        elif name.startswith("disc_"):
            mat = magnet
        else:
            mat = {"glass": glass, "FPC_route": foil}.get(name, board)
        obj.data.materials.append(mat)
        parts[name] = obj

    # An illustrative dark recess on each of the two connector envelopes.
    port = material("Socket", (0.011, 0.015, 0.018))
    x, mid, level, offset = layout["ports"]
    for i, pos in enumerate((mid + offset, mid - offset)):
        for label, dist, length, height, mat in [
                ("rim", 0.02, 9.2, 3.2, magnet), ("socket", 0.04, 8.5, 2.6, port),
                ("tongue", 0.06, 6.2, 0.52, magnet)]:
            curve = bpy.data.meshes.new(label)
            radius = height / 2
            points = []
            for sign in (1, -1):
                for k in range(17):
                    angle = pi * (k / 16 - 0.5)
                    points.append((0, sign * (length / 2 - radius + radius * cos(angle)),
                                   sign * radius * sin(angle)))
            curve.from_pydata(points, [], [list(reversed(range(len(points))))])
            part = parts[f"{label}{i}"] = bpy.data.objects.new(label, curve)
            scene.collection.objects.link(part)
            part.location = (x - dist, pos, level)
            part.data.materials.append(mat)

    bpy.ops.mesh.primitive_plane_add(size=2, location=(0, y, z + 0.01))
    screen = parts["screen"] = bpy.context.object
    screen.scale = (w / 2, h / 2, 1)
    ink = material("Artwork", (1, 1, 1))
    tex = ink.node_tree.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(str(root / "docs/assets/examples/golden-retriever.png"))
    bsdf = ink.node_tree.nodes.get("Principled BSDF")
    ink.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.91
    screen.data.materials.append(ink)

    bpy.ops.mesh.primitive_plane_add(size=2000)
    backdrop = bpy.context.object
    backdrop.data.materials.append(material("Stone", (0.31, 0.36, 0.36)))
    lights = []
    for energy, size in [(610000, 145), (200000, 108)]:
        bpy.ops.object.light_add(type="AREA")
        light = bpy.context.object
        light.data.energy = energy
        light.data.shape = "DISK"
        light.data.size = size
        lights.append(light)

    def view(name, eye, up, width, height, span, gap):
        if views and name not in views:
            return
        direction = Vector(eye).normalized()
        right = Vector(up).cross(direction).normalized()
        top = direction.cross(right)
        center = Vector((0, 0, depth / 2))
        camera.ortho_scale = span
        scene.camera.location = center + 460 * direction
        scene.camera.rotation_euler = Matrix([right, top, direction]).transposed().to_euler()
        normal = Vector((0, 0, 1)) if name == "inside" else direction
        backdrop.rotation_euler = normal.to_track_quat("Z", "Y").to_euler()
        backdrop.location = center - gap * normal
        for light, dx, dy, dz in zip(lights, (-95, 100), (110, 25), (145, 100)):
            ray = right * dx + top * dy + direction * dz
            light.location = center + ray
            light.rotation_euler = (-ray).to_track_quat("-Z", "Y").to_euler()
        scene.render.resolution_x = width
        scene.render.resolution_y = height
        path = cache if draft else root / "docs/assets/renders"
        scene.render.filepath = str(path / f"{name}.png")
        bpy.ops.render.render(write_still=True)

    view("front", (0, 0, 1), (0, 1, 0), 960, 1200, 114, depth / 2 + 0.3)
    view("back", (-0.23, -0.14, -1), (0, 1, 0), 960, 1200, 125, 20)
    view("side", (-1, 0, 0.045), (0, 0, 1), 1440, 480, 115, 40)
    # Separate real shells, display with flex, PCB envelopes, and magnets.
    for name, obj in parts.items():
        if name == "front":
            obj.location.z += 52
        elif name in ("screen", "glass", "FPC_route"):
            obj.location.z += 22
        elif name == "back":
            obj.location.z -= 66
        elif name.startswith("disc_"):
            obj.location.z -= 40
        else:
            obj.location.z -= 9
    view("exploded", (-1.25, -0.57, 0.73), (0, 0, 1), 1300, 1560, 198, 110)

    # Raking light separates the low PCB lands from the taller locating ribs.
    for name, obj in parts.items():
        obj.hide_render = name != "back"
    parts["back"].location.z = 0
    scene.world.color = (0.16, 0.18, 0.22)
    lights[0].data.size = 58
    lights[0].data.energy = 660000
    lights[1].data.energy = 72000
    view("inside", (0.13, 0.50, 1), (0, 1, 0), 1200, 1400, 104, depth / 2 + 0.02)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("step", choices=["extract", "draft", "render"])
    parser.add_argument("--views", nargs="+", choices=["front", "back", "side", "exploded", "inside"])
    args = parser.parse_args()
    if args.step == "extract":
        extract()
    else:
        render(args.step == "draft", args.views)
