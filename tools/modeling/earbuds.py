"""生成演示库的无品牌耳机插图。用 Blender --background --factory-startup --python 执行。"""
from pathlib import Path
from math import radians

import bpy
from mathutils import Vector

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 32
scene.cycles.max_bounces = 6
scene.cycles.use_denoising = True
scene.render.resolution_percentage = 100
scene.render.resolution_x = 960
scene.render.resolution_y = 640
scene.render.image_settings.file_format = 'JPEG'
scene.render.image_settings.quality = 91
scene.world = bpy.data.worlds.new("Daylight")
scene.world.color = (0.54, 0.65, 0.74)
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'


def material(name, rgb, rough=0.4, metal=0.0):
    m = bpy.data.materials.new(name)
    if not m.node_tree:
        m.use_nodes = True
    p = m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value = (*rgb, 1)
    p.inputs['Roughness'].default_value = rough
    p.inputs['Metallic'].default_value = metal
    return m


porcelain = material('Porcelain', (.96, .95, .92), .21)
grey = material('Soft touch', (.76, .80, .79))
chrome = material('Trim', (.64, .67, .7), .19, .97)
hole = material('Acoustic mesh', (.019, .028, .035), .56)
leather = material('Teal notebook', (.042, .21, .20), .84)
paper = material('Ivory paper', (.83, .76, .60), .82)
yellow = material('Textile tape', (.94, .47, .09), .75)
oak = material('Desk', (.6, .41, .24), .72)
nodes = oak.node_tree.nodes
links = oak.node_tree.links
tex = nodes.new("ShaderNodeTexNoise")
tex.inputs["Scale"].default_value = 2
coords = nodes.new("ShaderNodeTexCoord")
mapping = nodes.new("ShaderNodeMapping")
mapping.inputs['Scale'].default_value = (.12, 2.1, 2.1)
links.new(coords.outputs['Object'], mapping.inputs['Vector'])
links.new(mapping.outputs[0], tex.inputs[0])
ramp = nodes.new("ShaderNodeValToRGB")
ramp.color_ramp.elements[0].color = (.43, .255, .115, 1)
ramp.color_ramp.elements[1].color = (.76, .59, .37, 1)
links.new(tex.outputs["Fac"], ramp.inputs["Fac"])
links.new(ramp.outputs[0], nodes['Principled BSDF'].inputs['Base Color'])


def part(name, parent, pos, dims, mat, r=0.0, oval=False):
    if oval:
        bpy.ops.mesh.primitive_uv_sphere_add(segments=56, ring_count=32, radius=.5)
    else:
        bpy.ops.mesh.primitive_cube_add(size=1)
    obj = bpy.context.object
    obj.name = name
    obj.parent = parent
    obj.location = pos
    obj.scale = dims
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if r:
        bevel = obj.modifiers.new('Radius', 'BEVEL')
        bevel.width = r
        bevel.segments = 16
        bevel.harden_normals = True
        obj.modifiers.new('Normals', 'WEIGHTED_NORMAL')
    obj.data.materials.append(mat)
    for face in obj.data.polygons:
        face.use_smooth = bool(oval or r)
    return obj


def group(name, x, y, z, angle):
    obj = bpy.data.objects.new(name, None)
    scene.collection.objects.link(obj)
    obj.location = (x, y, z)
    obj.rotation_euler.z = radians(angle)
    return obj


part('Desk', None, (0, 0, -.5), (52, 52, 1), oak)
book = group('Notebook', 3.0, 2.9, 0, -16)
part('Cover', book, (0, 0, .065), (11, 15, .13), leather, .06)
part('Pages', book, (0, 0, .44), (10.86, 14.84, .68), paper, .09)
part('Ribbon', book, (1.5, -7.5, .35), (.6, 2.4, .04), yellow, .02)
part('Front', book, (0, 0, .845), (11, 15, .13), leather, .06)
part('Spine', book, (-5.41, 0, .455), (.27, 15, .91), leather, .13)
part('Band', book, (4.8, 0, .94), (.32, 15.02, .08), leather, .04)
case = group('Case', -6.05, 1.78, 0, 19)
part('Body', case, (0, 0, .81), (5.05, 3.64, 1.62), porcelain, .80)
part('Seam', case, (0, .7, 1.618), (3.92, .039, .011), hole, .005)
part('Catch', case, (0, .7, 1.618), (1.05, .09, .012), grey, .006)
part('LED', case, (0, -.48, 1.62), (.117, .117, .017), chrome, oval=True)
for s in (-1, 1):
    bud = group('Earbud', 1.53 + s * 1.42, .67, .91, -16 + s * 25)
    part('Body', bud, (0, 0, .83), (1.71, 1.64, 1.66), porcelain, oval=True)
    part('Stem', bud, (s * .32, -1.18, .43), (.70, 2.46, .86), porcelain, .346)
    part('Metal inlay', bud, (s * .32, -2.025, .43), (.713, .111, .878), chrome, oval=True)
    part('Mic', bud, (s * .32, -1.86, .858), (.09, .149, .019), hole, oval=True)
    tip = part('Tip', bud, (-s * .48, -.055, 1.41), (1.04, 1.10, .78), grey, oval=True)
    tip.rotation_euler.y = radians(-s * 38)
    driver = part('Driver', bud, (-s * .63, -.065, 1.719), (.6, .65, .105), hole, oval=True)
    driver.rotation_euler.y = radians(-s * 25)
    vent = part('Vent', bud, (s * .47, .07, 1.523), (.16, .48, .064), hole, oval=True)
    vent.rotation_euler.y = radians(s * 32)

bpy.ops.object.camera_add(location=(0, -8, 18))
camera = bpy.context.object
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 14.5
camera.rotation_euler = (Vector((-1.7, .2, 1)) - camera.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera = camera
for pos, power, size in [((-8, 4, 11), 2550, 6.2), ((6, -3, 9), 440, 5.0)]:
    bpy.ops.object.light_add(type='AREA', location=pos)
    light = bpy.context.object
    light.data.energy = power
    light.data.size = size
    light.rotation_euler = (Vector((0, 0, 0)) - Vector(pos)).to_track_quat('-Z', 'Y').to_euler()

dest = Path(__file__).resolve().parents[2] / 'assets/demo/earbuds.jpg'
dest.parent.mkdir(exist_ok=True, parents=True)
scene.render.filepath = str(dest)
bpy.ops.render.render(write_still=True)
