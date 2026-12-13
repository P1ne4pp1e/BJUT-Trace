"""在项目根目录运行 python tests/assets/check_map.py。"""
from collections import Counter
from pathlib import Path
import json
import math
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/modeling"))
import campus as c
from floors import ZONES, boundary, contains


class CampusTests(unittest.TestCase):
    def test_unique_place_ids(self):
        self.assertEqual(len({p.key for p in c.PLACES}), len(c.PLACES))

    def test_sites_and_layout(self):
        points = {p.key: p.center for p in c.PLACES}
        self.assertLess(points['field_n'][1], points['field_s'][1])
        self.assertLess(points['info'][0], points['library'][0])
        self.assertLess(points['library'][0], points['t3'][0])
        self.assertLess(points['gym'][0], points['gate_se'][0])
        self.assertLess(points['west'][0], points['gate_w'][0])
        self.assertLess(points['field_s'][0], points['moon'][0])
        self.assertLess(points['moon'][1], points['software'][1])

    def test_gate_and_dorm_inventory(self):
        self.assertEqual(len([p for p in c.PLACES if p.key.startswith('gate_')]), 6)
        self.assertTrue({f'd{i:02}' for i in range(1, 15)} <= {p.key for p in c.PLACES})

    def test_all_road_nodes_have_nonzero_edges(self):
        for a, b in c.edges():
            self.assertGreater(math.dist(a, b), 0)

    def test_walk_network_covers_access_points_without_crossing_city_road(self):
        links = {}
        for a, b in c.edges():
            links.setdefault(a, set()).add(b)
            links.setdefault(b, set()).add(a)
        for west in (False, True):
            side = [p for p in c.PLACES if (p.center[0] < 334) == west]
            visited, stack = set(), [side[0].access[0]]
            while stack:
                point = stack.pop()
                if point not in visited:
                    visited.add(point)
                    stack.extend(links[point])
            for p in side:
                self.assertTrue(p.access and all(a in visited for a in p.access), p.key)
            self.assertTrue(all((x < 334) == west for x, y in visited))

    def test_network_keeps_to_outdoor_paths(self):
        for a, b in c.edges():
            for p in c.PLACES:
                for x, y, w, d in p.blocks:
                    for step in range(1, 11):
                        u = step / 10
                        if x + 0.5 < a[0]*(1-u)+b[0]*u < x+w-0.5 and y+0.5 < a[1]*(1-u)+b[1]*u < y+d-0.5:
                            self.fail(f'{a} -> {b} passes through {p.key}')

    def test_library_has_one_continuous_rectangular_cap(self):
        import yifu
        roof = yifu.roof()
        v = roof.verts
        # 同一片水平檐口跨过内凹门厅的两个端点。
        for top in (36.6, 37.6):
            corners = {(0, 0), (114, 0), (114, -196), (0, -196)}
            self.assertTrue(any(len(face) == 4 and {(v[i][0], v[i][1]) for i in face} == corners and
                                all(abs(v[i][2]-top) < .01 for i in face) for face in roof.faces))
        self.assertLess(max(y for x, y, z in yifu.glass().verts if 32 < x < 55), -17)
        self.assertLess(max(y for x, y, z in yifu.blades().verts if 55 < x < 74), -11)
        self.assertLess(max(y for x, y, z in yifu.blades().verts), -1)

    def test_floor_features(self):
        levels = Counter(z.floor for z in ZONES)
        self.assertEqual(set(levels), {1, 2, 3, 4})
        for f, label in [(1, '报告厅'), (2, '总服务台'), (3, '期刊阅览区'), (4, '研讨区')]:
            self.assertIn((f, label), [(z.floor, z.name) for z in ZONES])

    def test_floor_zones_and_interiors(self):
        self.assertEqual(len({z.key for z in ZONES}), len(ZONES))
        for z in ZONES:
            self.assertTrue(contains(boundary, *z.anchor), z.name)
            self.assertTrue(any(contains(p, *z.anchor) for p in z.parts), z.name)
            self.assertFalse(any(contains(p, *z.anchor) for w in ZONES if w != z and w.floor == z.floor
                                 for p in w.parts), z.name)

    def test_export_if_requested(self):
        if '--assets' not in sys.argv:
            return
        path = ROOT / "assets/models"
        for scene in ['Pingleyuan', 'Library', 'Yifu']:
            self.assertGreater((path / (scene + '.blend')).stat().st_size, 20000)
            data = (path / (scene + '.glb')).read_bytes()
            tag, version, length, size, kind = struct.unpack_from('<4s4I', data)
            self.assertEqual((tag, version, length), (b'glTF', 2, len(data)))
            doc = json.loads(data[20:20+size])
            self.assertGreater(len(doc['meshes']), 5)
            if scene == 'Pingleyuan':
                ids = {n.get('extras', {}).get('place_id') for n in doc['nodes']}
                self.assertTrue({p.key for p in c.PLACES} <= ids)
            elif scene == 'Library':
                ids = {n.get('extras', {}).get('zone_id') for n in doc['nodes']}
                self.assertTrue({z.key for z in ZONES} <= ids)
            if scene != 'Library':
                parts = [n['extras'].get('component') for n in doc['nodes']
                         if n.get('extras', {}).get('place_id') == 'library']
                self.assertCountEqual(parts, ['cap', 'rooflights', 'wings', 'west', 'glazing',
                                               'fins', 'plinth', 'stair', 'sign'])

    def test_campus_mesh_keeps_both_faces_of_roof(self):
        if '--assets' not in sys.argv:
            self.skipTest('需使用 --assets 检查原型网格')
        raw = (ROOT / 'assets/maps' / 'Pingleyuan.mesh').read_bytes()
        tag, count = struct.unpack_from('<4sI', raw)
        self.assertEqual(tag, b'TRC1')
        offset, corners = 8, set()
        cap = {(x, y) for x in [570, 684] for y in [680, 876]}
        for _ in range(count):
            size, level, triangles = struct.unpack_from('<BBI', raw, offset)
            offset += 6
            key = raw[offset:offset+size].decode('ascii')
            offset += size
            if key == 'library':
                for j in range(triangles):
                    pts = [struct.unpack_from('<HHh', raw, offset+j*21+3+k*6) for k in range(3)]
                    if all((x/32-8, y/32-8) in cap for x, y, z in pts) and len({z for _, _, z in pts}) == 1:
                        for x, y, z in pts:
                            corners.add((x/32-8, y/32-8, round(z/256, 1)))
            offset += triangles*21
        self.assertEqual(offset, len(raw))
        self.assertTrue({(x, y, z) for x, y in cap for z in [36.6, 37.6]} <= corners)


if __name__ == '__main__':
    unittest.main(argv=sys.argv[:1], verbosity=2)
