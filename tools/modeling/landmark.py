"""单体建筑的南立面、檐下和屋盖轮廓核对。与校园使用相同网格和材料。"""
from pathlib import Path
import argparse
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.dont_write_bytecode = True

import bpy
from mathutils import Vector
import yifu
from build import ROOT, MODEL, PREVIEW, MAT, lighting, object_from, camera, view_settings, material
from shape import Mesh


def lens(scene, name, eye, at, length):
    cam = bpy.data.cameras.new(name)
    cam.lens = length
    cam.clip_start = .2
    cam.clip_end = 12000
    obj = bpy.data.objects.new(name, cam)
    scene.collection.objects.link(obj)
    obj.location = (eye[0]-57, -eye[1]-98, eye[2])
    direction = Vector((at[0]-eye[0], eye[1]-at[1], at[2]-eye[2]))
    obj.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
    return obj


def render(scene, cam, name, folder, size, draft):
    scene.camera = cam
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.resolution_percentage = 48 if draft else 100
    scene.cycles.samples = 6 if draft else 26
    scene.render.filepath = str(folder / (name+'.png'))
    bpy.ops.render.render(write_still=True)


def night(scene):
    sky = scene.world.node_tree.nodes.get('Background')
    sky.inputs[0].default_value = (.055, .085, .22, 1)
    sky.inputs[1].default_value = .27
    for obj in scene.objects:
        if obj.type == 'LIGHT':
            obj.data.energy = .17
            obj.data.color = (.4, .52, 1)
    for code in yifu.GLAZING + (yifu.LED, '62808A'):
        if code not in MAT:
            continue
        shader = MAT[code].node_tree.nodes.get('Principled BSDF')
        shader.inputs['Emission Color'].default_value = (1., .76, .48, 1.)
        shader.inputs['Emission Strength'].default_value = 15 if code == yifu.LED else (
            .78 if code in (yifu.GLAZING[0], yifu.GLAZING[2]) else 1.65)
    def area(x, y, z, aim, energy, size):
        data = bpy.data.lights.new('檐下暖光', 'AREA')
        data.energy, data.color, data.shape, data.size = energy, (1, .71, .49), 'DISK', size
        obj = bpy.data.objects.new('檐下暖光', data)
        scene.collection.objects.link(obj)
        obj.location = (x-57, -y-98, z)
        obj.rotation_euler = Vector(aim).to_track_quat('-Z', 'Y').to_euler()
    area(12, 2, 3, (0, 1, 2), 4900, 9)
    area(103, 5, 4, (0, 1, 1), 4600, 8)
    area(28, -9, 34, (0, .4, -1), 6000, 12)
    area(83, -7, 36, (0, .5, -1), 7600, 14)
    area(58, 18, 16, (0, .2, -1), 3000, 20)


def context(groups):
    m = Mesh('前庭 · 场景参照', '单体渲染配景')
    m.poly([(-112, 44), (50, 38), (79, 41), (89, 47), (102, 62),
            (80, 103), (-112, 103)], .38, '8CB17A', .44)
    m.poly([(110, 23), (135, 14), (135, -84), (114, -130)], .38, 'A2BD80', .28)
    m.poly([(19, 31), (20, 22), (30, 25), (44, 30)], .38, '8FAA63', .32)
    m.line([(-25, 43), (49, 37), (79, 40), (90, 46), (102, 62)], .63, .4, 'BFBFB2', .43)
    for i in range(9):
        m.tree(134+i%2*4, 8-12*i, .52, 17+i%3, '769E74', 1.3)
    for i in range(13):
        m.tree(-26, 31-13*i, .52, 14+i%4, '76A77B', 1.3)
    obj = object_from(m, (57, -98), 0, groups)
    return obj


def run(args):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.name = '逸夫图书馆 · 屋盖与退台'
    scene.unit_settings.system = 'NONE'
    folder = Path(args.quick) if args.quick else PREVIEW
    folder.mkdir(parents=True, exist_ok=True)
    groups = {}
    for mesh in yifu.models():
        object_from(mesh, (627, 778), 0, groups)
    if not args.quick:
        status = bpy.ops.export_scene.gltf(filepath=str(MODEL / 'Yifu.glb'), export_format='GLB',
                                         export_extras=True, export_cameras=False, export_lights=False)
        if 'FINISHED' not in status:
            raise RuntimeError('无法导出图书馆模型')
    lighting(scene, .31, False)
    plane = bpy.data.objects.get('展示台 · 可隐藏')
    plane.data.materials[0] = material('D3D8CE')
    sky = scene.world.node_tree.nodes.get('Background')
    sky.inputs[0].default_value = (.56, .735, 1.0, 1)
    sky.inputs[1].default_value = .82
    sun = bpy.data.objects.get('下午的阳光')
    sun.rotation_euler = Vector((-.22, .81, -1)).to_track_quat('-Z', 'Y').to_euler()
    sun.data.energy = 3.7
    scene.view_settings.exposure = -.025
    cam = lens(scene, '东南侧 · 仰视', (118, 69, 4.6), (57, -38, 28.8), 26.9)
    front = lens(scene, '南立面', (57, 206, 73), (57, -14, 20), 51.5)
    plan = camera(scene, '顶部轮廓', (0, -17, 20), 0, 90, 280, (2400, 2180))
    if args.quick:
        print('components', [(x.name,len(x.data.polygons)) for x in scene.objects if x.type == 'MESH'], flush=True)
    garden = context(groups)
    render(scene, cam, 'entrance', folder, (2400, 1410), args.quick)
    render(scene, front, 'front', folder, (2400, 1300), args.quick)
    garden.hide_render = True
    render(scene, plan, 'roof', folder, (2260, 2190), args.quick)
    garden.hide_render = False
    scene.camera = cam
    scene.render.resolution_x, scene.render.resolution_y = (2400, 1410)
    scene.render.filepath = '//entrance.png'
    view_settings(scene, cam, 205)
    if not args.quick:
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(filepath=str(MODEL / 'Yifu.blend'), compress=True)
    night(scene)
    render(scene, cam, 'night', folder, (2400, 1410), args.quick)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--quick')
    run(parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []))
