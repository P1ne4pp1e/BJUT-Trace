"""建筑按楼栋分组，主地标参考校方外观照片，层高、立面节奏与屋面细节为设计表达。"""
from math import pi, tau, cos, sin
from shape import Mesh, ellipse, rounded, scaled

CLOUD, PEARL, STEEL, GLASS = 'FAF8ED', 'E9E5DC', '688A9C', '587883'
TRIM, COPPER, SAND = 'F9F6EC', 'B96349', 'F0D7AF'
PAVING = 'EBE5D9'
PALETTES = {
    'cream': ('F2DDAD', '72949A', 'F0E5CC'),
    'ivory': ('E6DDC9', '7295A1', 'F1EDE6'),
    'ice': ('DFEAE9', '76A9B7', 'DCE6E4'),
    'sand': ('EDD5AD', '809E9C', 'E7D7BC'),
    'brick': ('C97B57', '68848B', 'E8C7AC'),
    'slate': ('98AAA9', '506F7B', 'D6DBD3'),
    'concrete': ('D8D9CA', '729493', 'DEE1D9'),
    'service': ('C46A4B', '6D9096', 'FAEFE0'),
    'dining': ('D48A69', '659EA9', 'F2DFC8'),
    'hospital': ('FFF6EA', '80B4BF', 'F7F8F0')
}


def wing(m, rect, h, style, detail=True):
    x, y, w, d = rect
    body, glass, roof = PALETTES[style]
    m.box(x-.9, y-.9, .28, w+1.8, d+1.8, 1.6, 'BBBEB6')
    m.box(x, y, 1.62, w, d, h-2.6, body)
    # 按长度分窗带并留出承重墙，避免给每一扇窗添加独立网格。
    rows = max(1, int(round((h-2)/6.3)))
    step = (h-2.6)/rows
    for side in range(4):
        length = w if side < 2 else d
        if length < 10:
            continue
        inset = 2.1 if length > 16 else 1.25
        panes = max(1, int(length/7.6))
        pw = (length-2*inset)/panes
        for j in range(rows):
            bottom = 2.25+j*step+.16*step
            top = bottom+step*(.52 if style != 'slate' else .68)
            for i in range(panes):
                shade = glass if (i+j*7)%9 else '91B3B8'
                s = inset+i*pw
                e = s+pw*(.75 if style in ('sand', 'brick') else .86)
                if side < 2:
                    f = y-.11 if side == 0 else y+d+.11
                    a, b = (x+s, f), (x+e, f)
                else:
                    f = x-.11 if side == 2 else x+w+.11
                    a, b = (f, y+s), (f, y+e)
                if side in (1, 2):
                    a, b = b, a
                m.quad((*a, top), (*b, top), (*b, bottom), (*a, bottom), shade)
    m.box(x-.62, y-.62, h-1, w+1.24, d+1.24, 1.1, TRIM, roof)
    m.trim(x-.38, y-.38, w+.76, d+.76, h+.18, 1.1, CLOUD)
    if detail and min(w, d) > 12 and max(w, d) > 32:
        # 屋顶机房与条形天窗
        if w >= d:
            m.box(x+w*.13, y+d*.32, h+.1, min(12, .18*w), min(7, d*.41), 2.4, 'C6C9C0', PEARL)
            if w > 53:
                m.box(x+w*.69, y+d*.37, h+.1, min(15, w*.18), d*.23, 1.6, 'B4C4C3', 'AEC6C8')
        else:
            m.box(x+w*.32, y+d*.15, h+.1, w*.39, min(12, d*.18), 2.6, 'C4CAC4', PEARL)


def standard(p, m):
    for i, rect in enumerate(p.blocks):
        wing(m, rect, p.height, p.style, i < 2)
    x, y, w, d = max(p.blocks, key=lambda r: r[2]*r[3])
    if w >= 44 and d >= 16:
        cx = x+w*.5
        m.box(cx-5, y+d+.13, .6, 10, .6, 5.2, GLASS)
        m.box(cx-6, y+d+.2, 5.6, 12, 3, .91, CLOUD)
    if p.key == 'hospital':
        m.box(931, 124, p.height+.25, 4, 13, .55, 'DD644F')
        m.box(926.5, 128.5, p.height+.25, 13, 4, .56, 'DD644F')
    if p.key == 'service':
        m.box(649, 195, 6.1, 98, 15, 1.3, CLOUD)
        m.box(658, 132, p.height+.12, 80, 54, 2.8, 'C9BAA1', 'F6EFDC')
        m.box(679, 144, p.height+2.95, 39, 28, 1.2, 'B7C9C9', '9ABDC6')
    if p.key == 't4':
        m.strip((1199, 705), (1229, 771), 13, .3, 'C96E50', 30)
        m.strip((1199, 705), (1229, 771), 13.6, 30, 'F6E6D5', 1)
        m.box(1332, 697, 12, 23, 8, 9, 'C97158', 'F3D1AE')
    if p.key == 't1':
        m.box(439, 345, 9, 8, 30, 7, 'E8C899', 'FEF0CC')
    if p.key == 't2':
        m.box(439, 465, 9, 8, 33, 7, 'E8C899', 'FEF0CC')
    if p.style == 'dining':
        m.box(805, 975, 6, 103, 11, 1.3, CLOUD)


def stadium(m):
    # 主馆、训练馆比例约 25.9:15.5。细分穹顶的双环与外挑屋檐。
    for cx, cy, a, b, height in [(1118, 1205, 87, 68, 33), (1253, 1147, 37, 32, 19.8)]:
        n = 64
        rim = ellipse(cx, cy, a, b, n)
        for i in range(4):
            m.poly(scaled(rim, cx, cy, 1.09-i*.032), .4+i*.93, 'D6D7CE', .94, 'F9F7ED')
        m.poly(scaled(rim, cx, cy, .943), 4.15, '496F7C', height*.64-4)
        for i in range(n):
            angle = tau*i/n
            x1, y1 = cx+a*.941*cos(angle), cy+b*.941*sin(angle)
            x2, y2 = cx+a*.984*cos(angle), cy+b*.984*sin(angle)
            m.strip((x1, y1), (x2, y2), .88, 4.13, '8EABB3' if i%3 else CLOUD, height*.65-4)
        m.band(scaled(rim, cx, cy, .912), scaled(rim, cx, cy, 1.036), height*.61, height*.67, '9CB3B7')
        m.band(scaled(rim, cx, cy, 1.036), scaled(rim, cx, cy, 1.036), height*.67, height*.705, 'E5E8DF')
        for r, s, h, j, col in [(1.036, .96, .705, .76, 'F7F8F4'), (.96, .87, .76, .77, 'BECFD3'),
                                  (.87, .7, .77, .88, 'F3F5F3'), (.7, .46, .88, .967, 'F2F5F2'),
                                  (.46, .19, .967, 1, 'F6F7F1')]:
            m.band(scaled(rim, cx, cy, r), scaled(rim, cx, cy, s), height*h, height*j, col)
        m.poly(scaled(rim, cx, cy, .19), height, 'F0F3F1')
        for i in range(0, n, 2):
            angle = tau*i/n
            v = cos(angle), sin(angle)
            m.strip((cx+.952*a*v[0], cy+.952*b*v[1]), (cx+1.038*a*v[0], cy+1.038*b*v[1]),
                    .6, height*.768, 'F7FAF9')
    for j in range(7):
        x = 1082+j*12
        m.strip((1118+(x-1118)*.99, 1267-((x-1118)**2)*.005),
                (1118+(x-1118)*1.16, 1283-((x-1118)**2)*.005), 3.5, .4, 'E6DEC9', 1)


def science(m):
    wing(m, (585, 1016, 77, 51), 43, 'brick')
    m.box(599, 1067, .35, 50, 19, 30, 'D28967', 'DECCBD')
    for x in (568, 655):
        wing(m, (x, 1086, 24, 30), 68, 'brick')
    m.box(591, 1086, .4, 65, 29, 75, '557888', 'DEBEA8')
    m.box(597, 1084, 73, 53, 26, 5, 'B46752', 'E9CCAE')
    # 玻璃弧面与顶层挑棚
    def facade(t, k=0):
        return 590+t*67, 1115+8*sin(pi*t)+k
    for j in range(14):
        a, b = facade(j/14), facade((j+1)/14)
        m.strip(a, b, 2, .5, '4F6B7B', 74.3)
        m.box(a[0]-.6, a[1]+.68, 1, 1.16, 1, 74, 'A56750')
        m.strip((a[0], 1082), facade(j/14, 4), .94, 78.5, '86A3A8', .8)
        for i in range(1, 11):
            m.strip(facade(j/14, 1.14), facade((j+1)/14, 1.14), .41, i*6.5, '91ABB2', .66)
    m.poly([(589, 1082), (658, 1082)]+[facade(j/14, 4.7) for j in range(14, -1, -1)],
           77.2, '809097', 1.3, 'D4DFDB')
    m.stair(595, 1122, 58, 6, .3, 3, 5, CLOUD)


def special(p, m):
    if p.style == 'humanities':
        wing(m, (755, 1200, 143, 70), 48, 'brick')
        m.box(755, 1236, 1, 143, 35, 7, 'BB6852', 'D78160')
        m.box(782, 1256, 1, 89, 15.4, 45, GLASS)
        m.box(795, 1269, 11, 64, 5, 33, 'E1DACE')
        for k in range(9):
            m.box(798+k*7, 1274.2, 16, 2, .2, 24, '5F8897')
        m.box(772, 1228, 48.3, 108, 46, 6.2, 'BD583F', 'D58A66')
        for x in (772, 870):
            m.box(x, 1267, .6, 10, 8, 53.4, 'C76146')
        for x in (791, 861):
            m.box(x, 1272, 1, 2, 2, 45, 'F6EBE2')
    elif p.style == 'art':
        wing(m, (1250, 785, 72, 64), 20, 'brick')
        m.box(1259, 793, 20, 57, 44, 16, 'FAFAEE', 'F1F2E8')
        m.box(1248, 823, 9, 49, 28, 19, '566877', '718690')
        m.stair(1299, 849, 15, 17, .5, 8, 7, 'E5D7CA')
    elif p.style == 'exchange':
        wing(m, (419, 1188, 81, 53), 21, 'brick')
        wing(m, (423, 1193, 73, 26), 70, 'brick')
        m.box(464, 1164, .4, 36, 29, 53, 'C67556', 'E8D1B7')
        m.box(440, 1191, 4, 40, 30, 68, '6F93A1', 'D8E1D8')
        for i in range(9):
            m.box(443+i*4, 1221, 6, .88, 1, 66, PEARL)
    elif p.style == 'pool':
        m.box(830, 483, .4, 80, 49, 15, '93BAC5')
        for i in range(13):
            m.box(831+i*6.38, 531, .6, 1.15, 2, 15, CLOUD)
        for j in range(10):
            y1, y2 = 480+j*5.5, 480+(j+1)*5.5
            h1, h2 = 16+8*sin(j*pi/10), 16+8*sin((j+1)*pi/10)
            m.quad((827, y1, h1), (827, y2, h2), (913, y2, h2), (913, y1, h1), 'D8EBEA')
            for x in (830, 910):
                m.quad((x, y1, 15), (x, y2, 15), (x, y2, h2), (x, y1, h1), 'BFD6DB')
    elif p.style == 'auditorium':
        m.box(764, 385, .5, 73, 58, 23, 'DEDAD0', 'EAE6DB')
        m.box(773, 391, 23.5, 57, 46, 2.4, 'C4CBC9', 'F3EFE4')
        m.box(763, 391, 1, 2, 46, 20, '5E8697')
        for j in range(7):
            m.box(757, 392+j*7.4, 1, 1.7, 1.7, 19, 'F7F4E9')
        m.box(756, 389, 19.5, 10, 50, 2, PEARL)
        for j in range(4):
            m.box(750+2*j, 391, .4, 2, 46, .55*(j+1), CLOUD)


def gate(p, m):
    x, y = p.center
    side = p.key in ('gate_west_e', 'gate_e', 'gate_w')
    extent = 20 if p.key == 'gate_s' else 14
    def rect(u, v, w, d, z, h, color):
        if side:
            m.box(x+v, y+u, z, d, w, h, color)
        else:
            m.box(x+u, y+v, z, w, d, h, color)
    for s in (-1, 1):
        rect(extent*s-4, -7, 8, 14, .18, p.height-1, 'D9CCAF')
        rect(extent*s-5, -7.6, 10, 15, p.height-1, 1.45, CLOUD)
        rect(extent*s-4.15, -7.2, 8.3, 14.4, 3, 3.2, '648A93')
        rect(extent*s+(4 if s > 0 else -16), -2, 12, 3, .18, 4, 'DBCEA9')
    if p.key == 'gate_s':
        rect(-12, 2, 24, 2, 1, 1.3, 'D6B78A')


def building(p):
    group = '03  教学与科研'
    if p.key.startswith('gate_'):
        group = '05  校门'
    elif p.key in ('gym', 'library', 'science', 'humanities', 'art', 'hall'):
        group = '02  校园地标'
    elif p.key.startswith('d0') or p.key.startswith('d1') or p.key in ('service', 'olympic_dining',
            'hospital', 'gourmet', 'bath', 'intl_dorm', 'exchange'):
        group = '04  生活与服务'
    m = Mesh(p.name, group, place_id=p.key)
    if p.style in PALETTES:
        standard(p, m)
    elif p.style == 'stadium':
        stadium(m)
    elif p.style == 'science':
        science(m)
    elif p.style == 'gate':
        gate(p, m)
    else:
        special(p, m)
    return m
