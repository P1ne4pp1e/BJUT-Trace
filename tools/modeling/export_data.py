"""生成 C++ 只读数据。修改 campus.py 和 floors.py 后从此脚本重建。"""
from pathlib import Path
import json
import sys
sys.dont_write_bytecode = True
from campus import PLACES, MAIN, WEST, edges
from floors import ZONES

ROOT = Path(__file__).resolve().parents[2]


def quote(s, wide=True):
    return ('L' if wide else '') + json.dumps(s, ensure_ascii=False)


def array(items):
    return '{' + ', '.join(items) + '}'


def point(xy):
    return array(map(str, xy))


def group(p):
    if p.key in ('library', 't1', 't2', 't3', 't4', 'art', 'zhixin', 'hall'):
        return '学习与文化'
    if p.key.startswith('gate_'):
        return '校门'
    if p.style in ('court', 'track', 'pool', 'stadium') or p.key == 'training':
        return '运动场馆'
    if p.style in ('lake', 'plaza', 'avenue'):
        return '道路与广场' if p.style != 'lake' else '校园景观'
    if p.key == 'intl_dorm' or (p.key[0] == 'd' and p.key[1:].isdigit()):
        return '学生公寓'
    if p.key in ('gourmet', 'olympic_dining', 'service'):
        return '餐饮与服务'
    if p.key in ('hospital', 'bath', 'print', 'transport', 'alumni', 'exchange'):
        return '生活与服务'
    return '教学科研'


def build():
    vertices = list(dict.fromkeys(a for e in edges() for a in e))
    result = ['// 自动生成。维护建模目录中的坐标源。', 'const vector<Place> places = {']
    for p in PLACES:
        aliases = p.aliases
        if p.key == 'library':
            aliases += ' 图书馆南门 图书馆北门 还书机'
        parts = [quote(p.key, False), quote(p.name), point(p.center), str(p.height), str(p.rank),
                 quote(group(p)), quote(aliases), array(str(vertices.index(a)) for a in p.access)]
        result.append('    '+array(parts)+',')
    result += ['};', 'const vector<Zone> zones = {']
    for z in ZONES:
        result.append('    '+array([quote(z.key, False), str(z.floor), quote(z.name), point(z.anchor)])+',')
    result += ['};', 'const vector<Point> nodes = {']
    for i in range(0, len(vertices), 8):
        result.append('    '+', '.join(point(n) for n in vertices[i:i+8])+',')
    result += ['};', 'const vector<pair<int, int>> links = {']
    for a, b in edges():
        result.append('    '+point((vertices.index(a), vertices.index(b)))+',')
    result.append('};')
    for name, pts in [('mainArea', MAIN), ('westArea', WEST)]:
        result.append('const vector<Point> '+name+' = '+array(map(point, pts))+';')
    return '\n'.join(result)+'\n'


if __name__ == '__main__':
    (ROOT / 'src/core/campus/data.inc').write_text(build(), encoding='utf-8')
