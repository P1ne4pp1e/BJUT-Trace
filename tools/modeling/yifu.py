"""逸夫馆独立地标。观察约束是实拍正面连通的直线大屋盖和下部凹入的玻璃门厅。
局部原点在西南檐角下，+x 向东，+y 向南，南立面屋盖边线 y=0。尺寸为示意图单位。
"""
from math import cos, sin, pi
from shape import Mesh, rounded

STONE = 'E5E2DA'
STONE2 = 'F3F0E7'
SEAM = 'D4D2CA'
DARK = '344859'
FRAME = '35485A'
GLAZING = ('35506A', '47667D', '324B64', '3C607B', '55758B')
SOFFIT = '717B85'
LED = 'FFF3CC'
WIDTH, DEPTH = 114, 196
GLASS_LINE = -21.8
def east_return(x):
    return .285*max(0., x-54)


PODIUM = 10.8
SOFFIT_Z = 36.6
ROOF_Z = 37.6


def part(key, name):
    return Mesh('逸夫馆 · '+name, '02a  逸夫图书馆', place_id='library', component=key)


def roof():
    m = part('cap', '01 整体平屋盖')
    # 单块平板同时封住两个凹口。完整水平前缘与室内板边界相互独立。
    m.box(0, -DEPTH, SOFFIT_Z, WIDTH, DEPTH, ROOF_Z-SOFFIT_Z, '4C5967', 'D8D9D7')
    m.quad((0, -DEPTH, SOFFIT_Z), (WIDTH, -DEPTH, SOFFIT_Z),
           (WIDTH, 0, SOFFIT_Z), (0, 0, SOFFIT_Z), SOFFIT)
    m.box(-.16, -.10, ROOF_Z-.24, WIDTH+.32, .29, .31, '303D4A')
    m.box(-.16, -196.16, ROOF_Z-.24, WIDTH+.32, .29, .31, '303D4A')
    m.trim(.4, -195.6, 113.2, 195.2, 37.66, .76, 'F1F0EA')
    # 沿照片中檐底的直线灯带延伸到门厅玻璃，灯带向下有发光面。
    for i in range(1, 42):
        x = .25+i*2.68
        depth = min(21.69-east_return(x), max(1., (x-5)*.76), (113.2-x)*3.1)
        if depth <= 0:
            continue
        m.box(x-.16, -depth, 36.40, .32, depth-.24, .16, '88929B')
        m.quad((x-.115, -depth, 36.385), (x+.115, -depth, 36.385),
               (x+.115, -.38, 36.385), (x-.115, -.38, 36.385), LED)
    return m


def skylight():
    m = part('rooflights', '02 屋顶采光与机房')
    # 围绕中心天窗布置，周边轮廓和檐口保持齐平。
    for x, y, w, d in [(34, -104, 46, 50), (32, -160, 50, 25), (34, -124, 16, 14)]:
        m.box(x-1, y-1, 37.62, w+2, d+2, 1.8, '9DA8AF', 'CED6D5')
        m.box(x, y, 39.43, w, d, .22, '9CB8C5', '87A7BB')
        m.trim(x, y, w, d, 39.69, .41, STONE2)
        n = round(w/3)
        for i in range(1, n):
            m.box(x+w*i/n, y, 39.70, .17, d, 0, 'D9E4E6')
        for i in range(1, max(2, round(d/4))):
            m.box(x, y+4*i, 39.72, w, .18, 0, 'D9E4E6')
    for y in [-47, -94, -146]:
        for x in [17, 86]:
            m.box(x, y, 37.61, 11, 12, 2.85, 'CBCBC4', STONE2)
            m.box(x+.85, y+.85, 40.48, 9.3, 10.3, .08, 'BFC2BC')
    for y in (-185, -174, -169, -32, -25, -18, -11, -5):
        m.box(1.5, y, 37.63, 111, .12, 0, 'B5C1C1')
    for i in range(1, 18):
        m.box(1.1+i*6.2, -30, 37.66, .13, 28.5, 0, 'BCC4C3')
    return m


def mass():
    m = part('wings', '03 下凹楼身与侧墙')
    # 北、南端分别退进。南端西墙为斜向回折面，标志与百叶嵌在回折面上。
    sides = [(0, 0), (4.6, 0), (32.8, GLASS_LINE), (54, GLASS_LINE), (106.9, GLASS_LINE+east_return(106.9)),
             (107.1, -.2), (114, 0), (109, -46), (110, -96), (108.8, -143),
             (114, -196), (110, -196), (83, -178), (12, -178), (7, -196), (0, -196),
             (5.6, -141), (4.1, -91), (5.7, -45)]
    m.poly(sides, .36, STONE, 36.15)
    # 近侧石材边框
    for i in range(1, 4):
        m.box(i*1.16, .008, .55, .035, .03, 35.8, SEAM)
    for i in range(1, 6):
        m.box(107.2+i*1.12, .005, 10.85, .032, .026, 25.5, SEAM)
    # 长边内凹，窗与肋保持在屋面边界以内。
    for x, direction in [(4.08, -1), (109.92, 1)]:
        xx = x-.08 if direction == 1 else x-1.42
        m.box(xx, -164, 9.3, 1.5, 132, 26.1, '587487')
        for j in range(42):
            m.box(xx-.68, -163+j*3.14, 9.3, 2.75, .67, 26.8, STONE2)
        for k in range(5):
            m.box(xx-.1, -154, 3.7+.84*k, 1.68, 116, .29, FRAME)
    # 侧向百叶带
    for i in range(32):
        m.box(111.22, -17, 2.9+i*.99, 1.9, 9, .48, '7D8B96')
    for y in (-172, -26):
        m.box(108.8, y, .4, 3.3, 6.8, 36, STONE)
    m.box(13, -180, 1.5, 70, 2.2, 34.5, '536C7B')
    for k in range(24):
        m.box(14+k*2.9, -184.5, 2, .62, 4.7, 34.3, STONE)
    m.stair(33, -195, 33, 15, .5, 1.7, 6, STONE, False)
    return m


def left_y(x):
    return -(x-4.6)*21.8/28.2


def west_wall():
    m = part('west', '04 馆名墙与竖向百叶区')
    # 左墙与南向墙的夹角在俯视时尤其明显。
    def panel(a, b, z, h, offset, color):
        m.quad((a, left_y(a)+offset, z), (b, left_y(b)+offset, z),
               (b, left_y(b)+offset, z+h), (a, left_y(a)+offset, z+h), color)
    panel(4.6, 32.8, .7, 35.8, .05, STONE2)
    panel(13.3, 22.4, 1.4, 34.6, .11, DARK)
    for i in range(50):
        panel(13.3, 22.4, 1.65+i*.687, .39, .27, STONE)
    for a, b in [(4.6, 13.3), (22.4, 32.8)]:
        for i in range(1, 14):
            panel(a, b, .66+i*2.63, .031, .07, SEAM)
        for i in range(1, 6):
            panel(a+i*1.52, a+i*1.52+.02, .8, 35.5, .07, SEAM)
    return m


def glass():
    m = part('glazing', '05 退进玻璃入口')
    x0, x1 = 32.8, 107
    line = GLASS_LINE+.12
    m.box(x0, line, PODIUM, 54-x0, .36, 25.7, '203747')
    m.box(54, line, PODIUM, x1-54, .36, 25.7, '203747')
    # 入口左段连续通高幕墙；右段幕墙前另设独立竖向遮阳片。
    for x, w, columns in [(x0, 21.2, 12), (54, 52.9, 27)]:
        pitch = w/columns
        for i in range(columns):
            xx = x+i*pitch
            for j, (low, high) in enumerate([(10.91, 14.7), (14.86, 18.4), (18.57, 21.05),
                                              (21.17, 24.65), (24.78, 28.3), (28.45, 30.45),
                                              (30.58, 33.63), (33.79, 36.28)]):
                color = GLAZING[(i//3+j+int(x))%len(GLAZING)] if j not in (2, 5) else '283F55'
                m.box(xx+.08, line+.37, low, pitch-.115, .07, high-low, color)
        for i in range(columns+1):
            m.box(x+i*pitch-.055, line+.45, 10.84, .11, .19, 25.62, '223747')
    for z in (14.77, 18.49, 21.1, 24.71, 28.37, 30.53, 33.71):
        m.box(x0, line+.45, z, 54-x0, .19, .14, '223747')
        m.box(54, line+.45, z, x1-54, .19, .14, '223747')
    for i in range(5):
        m.box(36.2+i*2.89, line+.65, 10.91, 2.77, .23, 3.69, '263842', '2B3A49')
        m.box(36.36+i*2.89, line+.89, 11.12, 2.43, .07, 3.21, '62808A')
    m.verts = [(x, y+east_return(x), z) for x, y, z in m.verts]
    return m


def blades():
    m = part('fins', '06 东侧遮阳肋')
    for i in range(27):
        x = 54.5+i*1.96
        # 窗前薄片，竖向连续。主体向内收，肋板不接触檐边。
        m.box(x, -21.04, PODIUM, .42, 1.51, 25.65, 'B5BAC0')
        m.box(x-.025, -19.54, PODIUM, .47, .12, 25.63, 'E6E5DF')
        for z in (18.7, 27.9):
            m.box(x-.035, -19.46, z, .5, .10, .135, '98A7A5')
    m.verts = [(x, y+east_return(x), z) for x, y, z in m.verts]
    return m


def podium():
    m = part('plinth', '07 圆角台基与横向窗带')
    m.box(31, -21.8, .52, 76, 5.6, 10.26, 'DADAD1', STONE2)
    # 先内退一小段，再以圆弧转向东端实墙。
    m.box(66.6, -18, .4, 12.2, 8, 10.42, STONE)
    m.poly([(54, -20), (107, -20), (107, -3), (79, -10), (66.5, -12)], .5, STONE, 10.27, STONE2)
    m.box(67, -10, 1.04, 11.4, .21, 6.6, DARK)
    for k in range(7):
        m.box(67.2+1.8*k, -9.75, 1.2, .13, .24, 6.3, '71898E')
    outline = [(77.5, -21.73), (113.84, -21.73), (113.84, .01)]
    outline.extend((85+7.5*cos(pi/2+i*pi/24), -7.5+7.5*sin(pi/2+i*pi/24)) for i in range(13))
    m.poly(outline, .37, STONE, 10.52, STONE2)
    for i in range(5):
        bend = [(113.84, .13)]+[(85+7.61*cos(pi/2+j*pi/24), -7.5+7.61*sin(pi/2+j*pi/24))
                                 for j in range(13)]
        m.line(bend, .13, 6.19+i*.77, '303F4D', .32)
    m.box(30.5, -16.26, .5, 36.23, 3.86, 10.3, STONE, STONE2)
    return m


def rail(m, a, b, w, z0, z1):
    # 两侧栏板上边缘跟随楼梯坡度。
    for dx in (0, w):
        m.quad((a[0]+dx, a[1], .48), (b[0]+dx, b[1], .48),
               (b[0]+dx, b[1], z1), (a[0]+dx, a[1], z0), STONE)
    m.quad((*a, z0), (a[0]+w, a[1], z0), (b[0]+w, b[1], z1), (*b, z1), STONE2)
    m.quad((*b, .48), (b[0]+w, b[1], .48), (b[0]+w, b[1], z1), (*b, z1), STONE)
    m.quad((a[0]-.025, a[1], z0-.47), (b[0]-.025, b[1], z1-.47),
           (b[0]-.025, b[1], z1-.22), (a[0]-.025, a[1], z0-.22), LED)


def steps():
    m = part('stair', '08 分段大台阶与斜向栏板')
    for j in range(3):
        y0 = -12.4+j*10.5
        end = 66.5 if j < 2 else 91
        for i in range(8):
            t = (j*8+i+1)/24
            right = 66.5+max(0., (t-.57))*60
            y = y0+i*.98
            z = PODIUM-(3*j+(i+1)*.375)
            m.box(30-t*4, y, .46, right-30+t*4, .98, z-.46, 'C1C3C0', STONE2)
            m.box(53.08, y+.03, z+.015, (right-54)*.67, .87, 0, 'DADAD1')
        z = PODIUM-3*(j+1)
        m.box(30-(j+1)*1.34, y0+7.84, .46, end-30+(j+1)*1.34, 2.66, z-.46, STONE, STONE2)
        for x in (40, 48.5):
            m.box(x-1.1, y0+7.88, z+.02, 2.2, 2.08, .45, '8C9588', '758F66')
            m.tree(x, y0+8.94, z+.45, 3.4, '8EA57C', .84)
        m.box(30.1-j, y0+8.01, z, 7.5, 2, .46, 'E5E3D8', '7C9F75')
    rail(m, (29, -16), (24.4, 20), 1.18, 12.2, 3)
    rail(m, (66, -16), (66.3, 4.8), 1.27, 12.25, 7.13)
    rail(m, (66.3, 4.8), (101, 22.5), 1.27, 7.13, 2.23)
    m.poly([(11, 18.8), (100, 18.8), (104, 24), (75, 30), (22, 29)], .28, STONE, 1.52, STONE2)
    m.stair(72, 29, 24, 6, .34, 1.46, 6, STONE)
    m.stair(21, 28.9, 51, 6, .34, 1.46, 6, STONE)
    for x, y in [(15, 20), (39, 25), (70, 23), (97, 22)]:
        m.disk(x, y, .42, .17, .17, '425864', 7, 8)
        m.box(x-.25, y-.25, 7.44, .5, .5, 1.2, '425864')
    return m


def components():
    return [roof(), skylight(), mass(), west_wall(), glass(), blades(), podium(), steps()]


def lettering():
    """将系统字体轮廓转为小尺寸标识几何，保存后无需依赖字体文件。"""
    import bpy
    m = part('sign', '09 立面馆名')
    font = bpy.data.fonts.load('C:/Windows/Fonts/msyhbd.ttc', check_existing=True)
    for j, letter in enumerate('逸夫图书馆YIFU LIBRARY'):
        if letter == ' ':
            continue
        text = bpy.data.curves.new('馆名', 'FONT')
        text.font = font
        text.body = letter
        text.resolution_u = 3
        text.extrude = .04
        ob = bpy.data.objects.new('标识', text)
        bpy.context.scene.collection.objects.link(ob)
        dg = bpy.context.evaluated_depsgraph_get()
        obj = ob.evaluated_get(dg)
        data = obj.to_mesh()
        data.calc_loop_triangles()
        vertices = [tuple(v.co) for v in data.vertices]
        if not vertices:
            raise RuntimeError('字体缺少字形 '+letter)
        lowx, highx = min(v[0] for v in vertices), max(v[0] for v in vertices)
        lowy, highy = min(v[1] for v in vertices), max(v[1] for v in vertices)
        offset = len(m.verts)
        for x, y, q in vertices:
            s = (x-lowx)/(highx-lowx)-.5
            t = (y-lowy)/(highy-lowy)-.5
            if j < 5:
                a, h = 10.18+s*1.84, 33.5-j*2.65+t*2.09
            else:
                a, h = 7.78+t*.83, 34.1-(j-5)*1.03-s*.72
            m.verts.append((a, left_y(a)+.42+q*3.65, h))
        for tri in data.loop_triangles:
            m.face(tuple(v+offset for v in tri.vertices), '23333B')
        obj.to_mesh_clear()
        bpy.data.objects.remove(ob, do_unlink=True)
        bpy.data.curves.remove(text)
    if not font.users:
        bpy.data.fonts.remove(font)
    return m


def models():
    import sys
    parts = components()
    if 'bpy' in sys.modules:
        parts.append(lettering())
    for mesh in parts:
        mesh.verts = [(x+570, y+876, z) for x, y, z in mesh.verts]
        yield mesh
