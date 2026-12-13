"""在无界面的 Blender 内逐一重开工程并重新导入 GLB，检查标识、相机、外部依赖和檐口。"""
from pathlib import Path
import sys

import bpy

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / 'tools/modeling'))
from campus import PLACES
from floors import ZONES


def check_scene(name, glb):
    scene = bpy.context.scene
    meshes = [o for o in scene.objects if o.type == 'MESH']
    if not glb:
        if name == 'Yifu':
            assert not any(o.type == 'CAMERA' and o.name == '顶部轮廓' for o in scene.objects), '删除独立屋盖展示相机'
        assert scene.camera and scene.camera.type == 'CAMERA', name + ' 无默认相机'
        assert not [o for o in scene.objects if o.type == 'FONT'], '字体应先转成网格'
        assert not [font.filepath for font in bpy.data.fonts
                    if font.filepath != '<builtin>' and not font.packed_file and font.users], '依赖外部字体'
        assert not bpy.data.libraries[:], '不应依赖链接库'
    assert meshes and all(o.data.polygons and o.material_slots for o in meshes), '网格缺少几何或材质'
    if name == 'Library':
        assert {o.get('level') for o in meshes if 'level' in o} == {1, 2, 3, 4}
        assert {o.get('zone_id') for o in meshes if 'zone_id' in o} == {z.key for z in ZONES}
    else:
        if name == 'Pingleyuan':
            assert {o.get('place_id') for o in meshes if 'place_id' in o} == {p.key for p in PLACES}
        yifu = [o for o in meshes if o.get('place_id') == 'library']
        assert len(yifu) == 9, '缺少立面构件'
        cap, = [o for o in yifu if o.get('component') == 'cap']
        glass, = [o for o in yifu if o.get('component') == 'glazing']
        # BLEND 和重新导入的 GLB 都应在相同的 Blender 世界坐标中。
        center = (-298, -68) if name == 'Pingleyuan' else (0, 0)
        corners = {(center[0]+dx, center[1]+dy, z)
                   for dx in (-57, 57) for dy in (-98, 98) for z in (36.6, 37.6)}
        vertices = {tuple(round(c, 2) for c in (cap.matrix_world @ v.co)) for v in cap.data.vertices}
        assert corners <= vertices, '平屋盖角点不匹配'
        front = center[1]-98
        assert min((glass.matrix_world @ v.co).y for v in glass.data.vertices) > front+3, '幕墙没有退进'
    print('PASS ', name + ('.glb' if glb else '.blend'), len(meshes), 'meshes', flush=True)


for model in ('Pingleyuan', 'Library', 'Yifu'):
    base = ROOT / 'assets/models' / model
    bpy.ops.wm.open_mainfile(filepath=str(base.with_suffix('.blend')), load_ui=False)
    check_scene(model, False)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    result = bpy.ops.import_scene.gltf(filepath=str(base.with_suffix('.glb')))
    if 'FINISHED' not in result:
        raise RuntimeError('GLB 导入失败 ' + model)
    check_scene(model, True)
