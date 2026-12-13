"""blender -b --factory-startup -t 8 -P build.py -- [--quick 预览目录] [--only campus|library] [--no-render]"""
from pathlib import Path
from math import sin, cos, radians
import argparse
import struct
import sys

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.dont_write_bytecode = True
import site_model
import indoor

ROOT = HERE.parents[1]
MODEL = ROOT / 'assets/models'
PREVIEW = ROOT / 'docs/images'
SOURCES = ROOT / 'assets/maps'
MAT = {}


def material(code):
    if code not in MAT:
        m = bpy.data.materials.new('色板 ' + code)
        srgb = [c/255 for c in bytes.fromhex(code)]
        color = [c/12.92 if c <= .04045 else ((c+.055)/1.055)**2.4 for c in srgb] + [1]
        m.diffuse_color = color
        m.roughness = .8
        if not m.node_tree:
            m.use_nodes = True
        shader = m.node_tree.nodes.get('Principled BSDF')
        shader.inputs['Base Color'].default_value = color
        shader.inputs['Roughness'].default_value = .82
        shader.inputs['Specular IOR Level'].default_value = .18
        MAT[code] = m
    return MAT[code]


def object_from(mesh, origin, offset, collections):
    """几何按选区归并。原点在各物体下部，编辑单栋或楼层时保持稳定。"""
    if mesh.group not in collections:
        col = bpy.data.collections.new(mesh.group)
        bpy.context.scene.collection.children.link(col)
        collections[mesh.group] = col
    data = bpy.data.meshes.new(mesh.name)
    obj = bpy.data.objects.new(mesh.name, data)
    collections[mesh.group].objects.link(obj)
    ox, oy = origin
    cx = (min(t[0] for t in mesh.verts)+max(t[0] for t in mesh.verts))*.5
    cy = (min(t[1] for t in mesh.verts)+max(t[1] for t in mesh.verts))*.5
    obj.location = (cx-ox, oy-cy, offset)
    data.from_pydata([(x-cx, cy-y, z) for x, y, z in mesh.verts], [], mesh.faces)
    colors = list(dict.fromkeys(mesh.colors))
    ids = {color: i for i, color in enumerate(colors)}
    for color in colors:
        data.materials.append(material(color))
    data.polygons.foreach_set('material_index', [ids[color] for color in mesh.colors])
    if data.validate():
        raise ValueError('发现无效几何 ' + mesh.name)
    data.update()
    for key, val in mesh.tags.items():
        obj[key] = val
    return obj


def export_triangles(stream, mesh, obj):
    # 运行时保留局部图坐标；Blender 的分层偏移和材质不写成新的地理坐标。
    data = obj.data
    data.calc_loop_triangles()
    name = mesh.tags.get('place_id', mesh.tags.get('zone_id', '')).encode('ascii')
    stream.write(struct.pack('<BBI', len(name), mesh.tags.get('level', 0), len(data.loop_triangles)))
    stream.write(name)
    coords = [struct.pack('<HHh', round((x+8)*32), round((y+8)*32), round(z*256)) for x, y, z in mesh.verts]
    for tri in data.loop_triangles:
        stream.write(bytes.fromhex(mesh.colors[tri.polygon_index]))
        for k in tri.vertices:
            stream.write(coords[k])


def camera(scene, label, target, yaw, elevation, span, size):
    cam = bpy.data.cameras.new(label)
    cam.type, cam.ortho_scale = 'ORTHO', span
    cam.clip_start, cam.clip_end = .25, 16000
    obj = bpy.data.objects.new(label, cam)
    scene.collection.objects.link(obj)
    a, e = radians(yaw), radians(elevation)
    v = Vector((sin(a)*cos(e), -cos(a)*cos(e), sin(e)))
    obj.location = Vector(target) + v * 3800
    obj.rotation_euler = (radians(90)-e, 0, a)
    scene.camera = obj
    scene.render.resolution_x, scene.render.resolution_y = size
    return obj


def lighting(scene, floor_height, indoor_scene):
    scene.world = bpy.data.worlds.new('散射天光')
    if not scene.world.node_tree:
        scene.world.use_nodes = True
    sky = scene.world.node_tree.nodes.get('Background')
    sky.inputs[0].default_value = (.84, .93, 1.0, 1)
    sky.inputs[1].default_value = .72
    data = bpy.data.lights.new('下午的阳光', 'SUN')
    data.energy, data.angle = 3.25, radians(6.6)
    data.color = (1, .918, .79)
    sun = bpy.data.objects.new(data.name, data)
    scene.collection.objects.link(sun)
    sun.location = (-1000, -780, 1900)
    sun.rotation_euler = Vector((.68, .27, -1)).to_track_quat('-Z', 'Y').to_euler()
    # 台面只用于效果图，不进入 GLB 或原型。
    mesh = bpy.data.meshes.new('柔光台')
    mesh.from_pydata([(-6000, -6000, floor_height), (6000, -6000, floor_height),
                      (6000, 6000, floor_height), (-6000, 6000, floor_height)], [], [(0, 1, 2, 3)])
    mesh.materials.append(material('D5E8EE' if not indoor_scene else 'D8E9EA'))
    floor = bpy.data.objects.new('展示台 · 可隐藏', mesh)
    floor.hide_select = True
    scene.collection.objects.link(floor)
    scene.render.engine = 'CYCLES'
    scene.cycles.use_denoising = True
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = .055
    scene.cycles.max_bounces = 3
    scene.cycles.diffuse_bounces = 2
    scene.cycles.samples = 24
    scene.render.image_settings.file_format = 'PNG'
    scene.render.resolution_percentage = 100
    scene.render.use_file_extension = True
    scene.view_settings.view_transform = 'AgX'
    scene.view_settings.look = 'AgX - Medium High Contrast'
    scene.view_settings.exposure = .10


def snapshot(scene, dest, name, args, camera_settings):
    obj = camera(scene, name, *camera_settings)
    scene.render.filepath = str(dest / (name + '.png'))
    if not args.no_render:
        if args.quick:
            scene.render.resolution_percentage = 51
            scene.cycles.samples = 5
        print('RENDER', name, flush=True)
        bpy.ops.render.render(write_still=True)
    return obj


def view_settings(scene, cam, scale):
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == 'VIEW_3D':
                s = area.spaces.active
                s.clip_end = 20000
                s.clip_start = .5
                s.overlay.show_overlays = False
                s.shading.color_type = 'MATERIAL'
                s.shading.light = 'STUDIO'
                s.shading.show_cavity = True
                s.shading.cavity_type = 'WORLD'
                s.region_3d.view_distance = scale
                s.region_3d.view_location = (0, 0, 4)
                s.region_3d.view_rotation = cam.rotation_euler.to_quaternion()
                s.region_3d.view_perspective = 'CAMERA'
                s.region_3d.view_camera_zoom = 12


def generate(args, library):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    MAT.clear()
    name = 'Library' if library else 'Pingleyuan'
    scene = bpy.context.scene
    scene.name = '逸夫馆 · 功能区分层' if library else '拾迹 · 平乐园校区'
    scene.unit_settings.system = 'NONE'
    origin = (50, 85) if library else (925, 710)
    groups = list(indoor.models() if library else site_model.models())
    dest = Path(args.quick) if args.quick else PREVIEW
    dest.mkdir(parents=True, exist_ok=True)
    assets = dest if args.quick else SOURCES
    collections = {}
    with (assets / (name + '.mesh')).open('wb') as stream:
        stream.write(struct.pack('<4sI', b'TRC1', len(groups)))
        for mesh in groups:
            offset = (mesh.tags['level']-1)*67 if library else 0
            obj = object_from(mesh, origin, offset, collections)
            export_triangles(stream, mesh, obj)
    print(name, len(groups), 'objects', sum(len(o.data.loop_triangles) for o in scene.objects),
          'triangles', flush=True)
    if not args.quick:
        result = bpy.ops.export_scene.gltf(filepath=str(MODEL / (name + '.glb')), export_extras=True,
            export_format='GLB', export_cameras=False, export_lights=False, export_normals=True)
        if 'FINISHED' not in result:
            raise RuntimeError('GLB 导出失败')
    lighting(scene, -13 if library else -20.1, library)
    if library:
        views = [('indoor', ((0, 0, 99), -33, 26, 328, (2050, 2640)))]
    else:
        views = [('campus', ((-140, -37, 3), -27, 47, 2070, (3200, 1850))),
                 ('north', ((7, -4, 1), 0, 90, 1835, (3000, 2210))),
                 ('library', ((-298, -99, 16), 21, 26, 307, (2000, 1250))),
                 ('stadium', ((225, -490, 12), -22, 31, 403, (2000, 1250))),
                 ('avenue', ((-124, 95, 10), -59, 31, 580, (2000, 1250)))]
    cameras = []
    for label, settings in views:
        cameras.append(snapshot(scene, dest, label, args, settings))
    scene.camera = cameras[0]
    scene.render.resolution_x, scene.render.resolution_y = views[0][1][-1]
    scene.render.filepath = '//'+views[0][0]+'.png'
    view_settings(scene, cameras[0], 260 if library else 1550)
    if not args.quick:
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(filepath=str(MODEL / (name + '.blend')), compress=True)


if __name__ == '__main__':
    cli = argparse.ArgumentParser()
    cli.add_argument('--quick', metavar='DIR')
    cli.add_argument('--no-render', action='store_true')
    cli.add_argument('--only', choices=['campus', 'library'])
    args = cli.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
    if args.only != 'library':
        generate(args, False)
    if args.only != 'campus':
        generate(args, True)
