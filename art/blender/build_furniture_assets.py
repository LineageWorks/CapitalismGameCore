# SPDX-License-Identifier: MPL-2.0

"""Generate the editable furniture blockout and the timber factory pilot."""

from pathlib import Path
import math

import bpy
from mathutils import Vector


REPO = Path(__file__).resolve().parents[2]
SOURCES = REPO / "art" / "blender"
MODELS = REPO / "godot" / "assets" / "models"
PREVIEWS = REPO / "art" / "previews"


def material(name, hex_color, roughness=0.72):
    """Convert display colors to Blender's scene-linear material colors."""
    channels = [int(hex_color[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    linear = [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
              for c in channels]
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*linear, 1)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = mat.diffuse_color
    shader.inputs["Roughness"].default_value = roughness
    return mat


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.length_unit = "METERS"
    return {
        "wall": material("Warm concrete", "DBCFB7"),
        "dark": material("Painted steel", "344A51"),
        "roof": material("Roof sheet", "59747C"),
        "roof_light": material("Roof glazing", "9ABBC0", 0.34),
        "glass": material("Store glass", "62928F", 0.36),
        "trim": material("Cream trim", "F5E5C8"),
        "amber": material("Timber ochre", "BB6E36"),
        "teal": material("Textile teal", "447F81"),
        "blue": material("Furniture blue", "527193"),
        "red": material("Store brick red", "B75A43"),
        "bark": material("Dark wood", "775641"),
        "wood": material("Cut pine", "D8A568"),
        "heartwood": material("Pine end grain", "B9824D"),
        "asphalt": material("Asphalt", "565F60"),
        "paving": material("Concrete paving", "B4AA95"),
        "earth": material("Plinth edge", "666D57"),
        "grass": material("Ground cover", "A2A77A"),
        "leaves": material("Tree canopy", "707E54"),
        "mark": material("Road markings", "EDE3BA"),
    }


def box(name, pos, dimensions, mat, parent=None, bevel=0.04):
    bpy.ops.mesh.primitive_cube_add()
    obj = bpy.context.object
    obj.name = name
    obj.parent = parent
    obj.location = pos
    obj.dimensions = dimensions
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(mat)
    if bevel:
        edges = obj.modifiers.new("Soft edges", "BEVEL")
        edges.width = bevel
        edges.segments = 2
        obj.modifiers.new("Face normals", "WEIGHTED_NORMAL")
    return obj


def cylinder(name, pos, radius, length, mat, parent=None, along_y=False):
    bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=radius, depth=length)
    obj = bpy.context.object
    obj.name = name
    obj.parent = parent
    obj.location = pos
    if along_y:
        obj.rotation_euler.x = math.pi / 2
    obj.data.materials.append(mat)
    return obj


def asset_root(name, pos, footprint):
    root = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(root)
    root.location = pos
    root.empty_display_size = 0.6
    root["footprint_m"] = footprint
    root["front"] = "-Y in Blender, +Z after glTF export"
    return root


def sign(text, x, y, z, width, color, palette, parent):
    prefix = text.title()
    box(f"{prefix} sign board", (x, y, z), (width, 0.19, 0.91), color, parent)
    letters = bpy.data.curves.new(f"{prefix} sign lettering", "FONT")
    letters.body = text
    letters.align_x = "CENTER"
    letters.align_y = "CENTER"
    letters.size = 0.62
    obj = bpy.data.objects.new(f"{prefix} sign lettering", letters)
    bpy.context.collection.objects.link(obj)
    obj.parent = parent
    obj.location = (x, y - 0.101, z)
    obj.rotation_euler.x = math.pi / 2
    letters.materials.append(palette["trim"])


def loading_bay(x, facade_y, palette, parent):
    box("Loading bay · frame", (x, facade_y - 0.10, 1.79),
        (3.43, 0.24, 3.58), palette["trim"], parent)
    box("Loading bay · shutter", (x, facade_y - 0.245, 1.67),
        (3.04, 0.12, 3.22), palette["dark"], parent)
    for i in range(8):
        box(f"Shutter slat {i + 1}", (x, facade_y - 0.32, 0.37 + i * 0.38),
            (2.96, 0.07, 0.045), palette["roof"], parent, bevel=0)
    box("Loading apron", (x, facade_y - 1.04, 0.12),
        (3.95, 1.92, 0.24), palette["paving"], parent)
    for offset in (-1.85, 1.85):
        cylinder("Safety bollard", (x + offset, facade_y - 1.48, 0.58),
                 0.11, 0.91, palette["amber"], parent)


def roof_bay(index, back, front, palette, parent):
    # Each roof bay is a closed wedge with a glazed vertical south face.
    end = 7.10
    vertices = [
        (-end, front, 4.68), (-end, back, 4.68), (-end, front, 6.04),
        (end, front, 4.68), (end, back, 4.68), (end, front, 6.04),
    ]
    faces = [(0, 2, 1), (3, 4, 5), (0, 1, 4, 3), (1, 2, 5, 4), (2, 0, 3, 5)]
    mesh = bpy.data.meshes.new(f"Sawtooth roof bay {index}")
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.parent = parent
    mesh.materials.append(palette["roof"])
    mesh.materials.append(palette["dark"])
    mesh.polygons[4].material_index = 1
    for x in (-4.5, 0, 4.5):
        box("Clerestory glazing", (x, front - 0.035, 5.43), (4.17, 0.08, 0.69),
            palette["roof_light"], parent)


def log_pile(palette, parent):
    box("Log rack base", (-4.68, -6.06, 0.12), (3.16, 2.0, 0.24),
        palette["bark"], parent)
    for index, (dx, z, radius) in enumerate([
        (-0.99, 0.54, 0.29), (-0.34, 0.56, 0.31), (0.31, 0.53, 0.28),
        (0.93, 0.57, 0.32), (-0.66, 1.07, 0.27), (-0.02, 1.09, 0.30),
        (0.60, 1.05, 0.26), (-0.29, 1.51, 0.25),
    ], 1):
        x = -4.68 + dx
        y = -6.06
        length = 2.12 + (index % 3) * 0.18
        cylinder(f"Log {index} · bark", (x, y, z), radius, length,
                 palette["bark"], parent, along_y=True)
        for side in (-1, 1):
            cap_y = y + side * (length / 2 + 0.012)
            cylinder(f"Log {index} · cut end", (x, cap_y, z), radius * 0.89,
                     0.024, palette["wood"], parent, along_y=True)
            cylinder(f"Log {index} · end grain", (x, cap_y + side * 0.014, z),
                     radius * 0.42, 0.006, palette["heartwood"], parent, along_y=True)


def timber_factory(pos, palette):
    factory = asset_root("TimberFactory", pos, [14.0, 10.0])
    box("Shell · foundation", (0, 0, 0.16), (14, 10, 0.32), palette["dark"], factory)
    box("Shell · walls", (0, 0, 2.46), (13.8, 9.8, 4.56), palette["wall"], factory)
    box("Shell · eave trim", (0, 0, 4.68), (14.2, 10.2, 0.25), palette["dark"], factory)
    for i in range(3):
        roof_bay(i + 1, -5.1 + (i + 1) * 3.4, -5.1 + i * 3.4, palette, factory)
    sign("TIMBER WORKS", -2.4, -5.02, 3.87, 7.2, palette["amber"], palette, factory)
    loading_bay(3.52, -4.90, palette, factory)
    box("Staff door", (-0.7, -5.00, 1.18), (0.94, 0.18, 2.28), palette["dark"], factory)
    for x in (-5.25, -3.37):
        box("Office window", (x, -4.99, 2.30), (1.48, 0.17, 1.10),
            palette["roof_light"], factory)
    for y in (-3, 0, 3):
        box("Side window", (6.94, y, 2.75), (0.14, 1.86, 0.95),
            palette["roof_light"], factory)
    log_pile(palette, factory)
    return factory


def factory_proxy(name, label, pos, accent, palette, textile=False):
    root = asset_root(name, pos, [14.0, 10.0])
    box("Factory shell", (0, 0, 2.02), (14, 10, 4.04), palette["wall"], root)
    box("Factory roof", (0, 0, 4.1), (14.3, 10.30, 0.35), palette["dark"], root)
    if textile:
        box("Raised monitor roof", (0, 0.9, 4.65), (10, 2.7, 1.1), accent, root)
        box("Monitor glazing", (0, -0.50, 4.8), (9.3, 0.14, 0.42),
            palette["roof_light"], root)
        for i in range(4):
            box(f"Cotton bale {i + 1}", (-5.0 + i % 2, -6.3, 0.46 + i // 2 * 0.9),
                (0.9, 1.35, 0.91), palette["trim"], root, bevel=0.10)
    else:
        box("Roof plant", (3.25, 0.4, 4.53), (3.5, 3.1, 0.7), accent, root)
        box("Pallet", (-4.65, -6.1, 0.12), (2.5, 1.65, 0.24), palette["bark"], root)
        for i in range(3):
            chair((-5.4 + 0.75 * i, -6.1, 0.24), palette, root)
    loading_bay(3.50, -5.0, palette, root)
    sign(label, -2.28, -5.07, 2.67, 7.4, accent, palette, root)
    return root


def chair(pos, palette, parent):
    x, y, z = pos
    wood = palette["wood"]
    box("Chair seat", (x, y, z + 0.46), (0.59, 0.57, 0.085), wood, parent)
    for dx in (-0.22, 0.22):
        for dy in (-0.22, 0.22):
            box("Chair leg", (x + dx, y + dy, z + 0.23),
                (0.065, 0.065, 0.46), wood, parent, bevel=0.01)
    box("Chair back", (x, y + 0.24, z + 0.73), (0.54, 0.074, 0.47), wood, parent)


def store_proxy(pos, palette):
    root = asset_root("FurnitureStore_Blockout", pos, [13.0, 8.0])
    box("Shop walls", (0, 0, 1.76), (13, 8, 3.52), palette["trim"], root)
    box("Shop parapet", (0, 0, 3.49), (13.35, 8.3, 0.56), palette["red"], root)
    for x in (-4.36, -2.27, 2.27, 4.36):
        box("Display window frame", (x, -4.04, 1.45), (2.05, 0.21, 2.15),
            palette["dark"], root)
        box("Display glass", (x, -4.17, 1.45), (1.83, 0.06, 1.91), palette["glass"], root)
    box("Recessed shop entry", (0, -4.1, 1.2), (1.65, 0.31, 2.42), palette["dark"], root)
    box("Shop door glass", (0, -4.27, 1.30), (1.33, 0.08, 1.87), palette["glass"], root)
    sign("FURNITURE", 0, -4.28, 3.48, 5.2, palette["red"], palette, root)
    box("Store canopy", (0, -4.68, 2.65), (12.4, 1.32, 0.17), palette["red"], root)
    for i in range(13):
        box("Canopy stripe", (-5.71 + i * 0.95, -4.68, 2.746), (0.34, 1.32, 0.023),
            palette["trim"], root, bevel=0)
    return root


def truck(pos, palette):
    root = asset_root("Truck_ScaleReference", pos, [6.5, 2.4])
    box("Truck chassis", (0, 0, 0.57), (6.5, 2.29, 0.27), palette["dark"], root)
    box("Cargo box", (-0.91, 0, 1.73), (4.49, 2.34, 2.26), palette["trim"], root)
    box("Truck cab", (2.36, 0, 1.33), (1.87, 2.23, 1.52), palette["teal"], root)
    box("Cab glazing", (2.38, 0, 1.86), (1.70, 2.25, 0.50), palette["roof_light"], root)
    for x in (-2.30, 2.3):
        for y in (-1.12, 1.12):
            cylinder("Truck wheel", (x, y, 0.44), 0.44, 0.40,
                     palette["dark"], root, along_y=True)


def tree(x, y, palette):
    cylinder("Tree trunk", (x, y, 0.95), 0.17, 1.9, palette["bark"])
    for dx, dy, z, radius in ((0, 0, 2.76, 1.32), (0.78, -0.14, 2.23, 0.87),
                              (-0.61, 0.28, 2.41, 0.83)):
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=radius,
                                              location=(x + dx, y + dy, z))
        obj = bpy.context.object
        obj.name = "Tree canopy"
        obj.data.materials.append(palette["leaves"])


def set_camera_and_light():
    scene = bpy.context.scene
    focus = Vector((0, -0.2, 0.0))
    bpy.ops.object.camera_add(location=(27, -52, 61))
    scene.camera = bpy.context.object
    scene.camera.name = "Blockout · play camera"
    scene.camera.rotation_euler = (focus - scene.camera.location).to_track_quat("-Z", "Y").to_euler()
    scene.camera.data.type = "ORTHO"
    scene.camera.data.ortho_scale = 72
    bpy.ops.object.light_add(type="SUN", location=(-25, -20, 35))
    sun = bpy.context.object
    sun.rotation_euler = (-sun.location).to_track_quat("-Z", "Y").to_euler()
    sun.data.energy = 2.1
    sun.data.angle = math.radians(9)
    world = bpy.data.worlds.new("Soft blue daylight")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes.get("Background").inputs[0].default_value = (0.65, 0.76, 0.9, 1)
    world.node_tree.nodes.get("Background").inputs[1].default_value = 0.47
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 24
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 1440
    scene.render.resolution_y = 1080
    scene.view_settings.view_transform = "AgX"
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == "VIEW_3D":
                area.spaces.active.region_3d.view_perspective = "CAMERA"


def build_blockout():
    palette = reset_scene()
    box("Industrial block · plinth", (0, 0, -0.69), (60, 53, 1.2),
        palette["earth"], bevel=0.45)
    box("Industrial block · ground", (0, 0, -0.13), (60, 53, 0.28),
        palette["grass"], bevel=0.38)
    for y in (-22, 0):
        box("Access road", (0, y, 0.025), (55, 5.25, 0.06), palette["asphalt"])
        for x in range(-24, 24, 4):
            box("Lane marking", (x, y, 0.061), (1.80, 0.12, 0.012),
                palette["mark"], bevel=0)
    box("Connecting road", (24, -11, 0.035), (5.25, 22, 0.07), palette["asphalt"])
    for y in (-17, -13, -9, -5):
        box("Lane marking", (24, y, 0.077), (0.12, 1.8, 0.012), palette["mark"], bevel=0)
    for x, y in ((-15, 11), (9, 11), (-15, -11), (9, -11)):
        box("Parcel paving", (x, y - 1.9, 0.04), (18.5, 15.2, 0.09), palette["paving"])
    timber_factory((-15, 11, 0.09), palette)
    factory_proxy("TextileFactory_Blockout", "TEXTILE MILL", (9, 11, 0.09),
                  palette["teal"], palette, textile=True)
    factory_proxy("ChairFactory_Blockout", "CHAIR WORKS", (-15, -11, 0.09),
                  palette["blue"], palette)
    store_proxy((9, -11, 0.09), palette)
    truck((-4.3, -0.96, 0.06), palette)
    for x, y in ((-26, 21), (-22, 22), (-7, 22), (15, 22), (24, 18),
                 (-26, -15), (-26, -9), (-2.7, -17), (19, -18), (22, -25)):
        tree(x, y, palette)
    set_camera_and_light()


def export_pilot():
    palette = reset_scene()
    factory = timber_factory((0, 0, 0), palette)
    # Keep text editable in the saved source, but convert it for glTF export.
    bpy.ops.object.select_all(action="DESELECT")
    factory.select_set(True)
    bpy.context.view_layer.objects.active = factory
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == "VIEW_3D":
                view = area.spaces.active.region_3d
                view.view_location = (0, -0.9, 2.6)
                view.view_distance = 24
                view.view_rotation = Vector((-11, 18, -14)).to_track_quat("-Z", "Y")
    bpy.ops.wm.save_as_mainfile(filepath=str(SOURCES / "timber_factory.blend"))
    for obj in tuple(factory.children):
        if obj.type == "FONT":
            bpy.ops.object.select_all(action="DESELECT")
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
            bpy.ops.object.convert(target="MESH")
    bpy.ops.export_scene.gltf(
        filepath=str(MODELS / "timber_factory.glb"),
        export_format="GLB",
        export_apply=True,
        export_yup=True,
        export_cameras=False,
        export_lights=False,
        export_animations=False,
    )


def main():
    for directory in (SOURCES, MODELS, PREVIEWS):
        directory.mkdir(parents=True, exist_ok=True)
    export_pilot()
    build_blockout()
    bpy.context.scene.render.filepath = "//../previews/furniture_blockout.png"
    bpy.ops.wm.save_as_mainfile(filepath=str(SOURCES / "furniture_blockout.blend"))
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    main()
