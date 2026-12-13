"""独立的逸夫馆功能区展示。板间距、书架和桌椅只帮助阅读分层。"""
from shape import Mesh, rounded
from floors import ZONES, boundary

PALETTE = {
    'read': ('89BDB0', 'C5E2CD'), 'study': ('8BA9CA', 'C5D9F2'),
    'desk': ('EEA552', 'FFCF82'), 'garden': ('80B77D', 'ADCF89'),
    'entry': ('EAAF6A', 'FFDB9C'), 'archive': ('B5926D', 'DEBFA3'),
    'hall': ('C48C76', 'EDBFA7'),
}
PAPER = 'F9F7EF'
DARK = '51747B'


def bookcases(m, x, y, w, d):
    for dy in range(3, int(d)-2, 4):
        for dx in range(3, int(w)-4, 9):
            length = min(6, x+w-(x+dx)-1)
            m.box(x+dx, y+dy, .58, length, 1.2, 2.45, 'BF9673', 'FFDEAD')
            m.box(x+dx+.25, y+dy+1.22, 1.1, length-.5, .08, 1.36, '728D90')
            m.box(x+dx, y+dy+1.32, 1.75, length, .06, .16, 'E0C094')


def tables(m, x, y, w, d):
    for dx in range(4, int(w)-3, 8):
        for dy in range(4, int(d)-2, 7):
            m.box(x+dx-1.7, y+dy-.95, .63, 3.4, 1.9, 1.23, 'DEAE7C', 'FFF1DB')
            for direction in (-2, 2):
                m.box(x+dx-.6, y+dy+direction-.4, .63, 1.2, .9, 1, DARK, '709696')


def floor_plate(floor):
    m = Mesh(f'{floor}F · 外轮廓', f'{floor}F', level=floor)
    m.poly(boundary, -3.6, '7B929B', 3, 'D5DFDB')
    m.poly(boundary, -.59, 'E9EAE3', .59, PAPER)
    m.line(boundary+[boundary[0]], .85, .05, 'B2C7C6', 1.2)
    for x, y in [(11, 12), (79, 12), (11, 49), (79, 48), (11, 79.6), (79, 84), (11, 124), (78, 124)]:
        m.box(x, y, .05, 8.3, 6, 1.21, 'B0BCBD', 'D3D8D8')
        for j in range(4):
            m.box(x+.6, y+.5+1.3*j, 1.31, 7, .38, .08, 'FAF9F7')
    if floor > 1:
        for x, y, w, d in [(31, 37, 13, 38), (29, 96, 20, 24)]:
            m.poly(rounded(x, y, w, d, 1), .08, 'E4EFEC', .15)
            m.trim(x, y, w, d, .31, .62, 'C3D8D3')
    else:
        m.box(22, 46, .05, 46, 22, .38, 'D5E1DF')
        m.box(37, 71, .05, 34, 9, .35, 'D5E1DF')
    return m


def zone_model(z):
    m = Mesh(f'{z.floor}F · {z.name}', f'{z.floor}F', level=z.floor, zone_id=z.key)
    side, top = PALETTE[z.kind]
    for pts in z.parts:
        x, y = pts[0]
        w, d = pts[2][0]-x, pts[2][1]-y
        m.poly(rounded(x, y, w, d, .78), .08, side, .51, top)
        if z.kind in ('read', 'archive'):
            bookcases(m, x, y, w, d)
        if z.kind == 'study':
            tables(m, x, y, w, d)
        if z.kind == 'desk':
            m.poly(rounded(x+1, y+2, w-2, d-4, 1.5), .59, 'BF7443', 1.6, 'FFF0CC')
        if z.kind == 'hall':
            for i in range(3, int(d)-2, 3):
                m.box(x+1.2, y+i, .59, w-2.4, 1.4, 1.3, 'AE7562', 'CB8A72')
        if z.kind == 'entry':
            for i in range(4):
                m.box(x+4+i*5, y+4, .6, 1.3, 5, 1.5, '99ACAC', 'FFF2CD')
        if z.kind == 'garden':
            for i in range(5):
                m.tree(x+5+i*7, y+4, .6, 5, '62977B')
    return m


def models():
    for floor in range(1, 5):
        yield floor_plate(floor)
        for z in ZONES:
            if z.floor == floor:
                yield zone_model(z)
