"""室外场景。保留主要场地、庭院和植物带的空间关系。"""
from math import sin, cos, hypot, dist, tau, pi
from shape import Mesh, rounded, ellipse, scaled
from buildings import building, wing, CLOUD
from campus import PLACES, ROADS, MAIN, WEST, edges
from floors import contains
import yifu

LAWN = 'B2CE98'
WALK = 'F8F2E4'
PLAZA = 'F0E8D8'
ROAD = 'A5B0B2'
GREENS = ('7DB37C', '59996D', '87B668', '65A888', '619774', '8FBE76')
GINKGO = ('E6B440', 'F1CB55', 'FFD65B', 'DDA338', 'F4D268')
WHITE = 'FFFCF2'


def ground():
    m = Mesh('台座 · 两区', '01  地形与街道')
    for pts in (MAIN, WEST):
        cx, cy = (957, 701) if pts == MAIN else (194, 350)
        rim = scaled(pts, cx, cy, 1.009 if pts == MAIN else 1.031, 1.013 if pts == MAIN else 1.033)
        m.poly(scaled(rim, cx, cy, .994, .994), -20, 'A9C1C1', 6, 'C2CFCE')
        m.poly(rim, -14, 'F4F3E9', 13.6, 'FBFAF3')
        m.poly(pts, -.4, 'A2C395', .4, LAWN)
    # 西区无名楼只表现体量。
    for i, y in enumerate((112, 173, 233, 288, 343)):
        wing(m, (100, y, 86, 20), 24+i%2*3, 'concrete')
    for r in [(360, 245, 40, 51), (981, 112, 78, 23), (984, 154, 54, 21),
              (726, 557, 68, 29), (1112, 524, 140, 21), (214, 237, 37, 12), (360, 747, 37, 109)]:
        wing(m, r, 15, 'ivory', False)
    return m


def roads():
    m = Mesh('街巷与铺装', '01  地形与街道')
    # 大路衬以人行道，路面浮离草坪；同高交叉口用相同材质。
    junctions, footways = {}, {}
    for index, road in enumerate(ROADS):
        w = road.width
        for segment, (a, b) in enumerate(zip(road.points, road.points[1:])):
            dz = ((index % 4)*2 + segment%2)*.004
            if w >= 9:
                m.strip(a, b, w+6, .14+dz, WALK)
                m.strip(a, b, w, .24+dz, ROAD)
                if w >= 14:
                    m.dash(a, b, .66, .32, 'F4F3D8', 5.4, 5.6)
                for pt in [a, b]:
                    junctions[pt] = max(w, junctions.get(pt, 0))
            else:
                m.strip(a, b, w+.9, .091+dz, WALK)
                if w > 5:
                    for point in (a, b):
                        footways[point] = max(w, footways.get(point, 0))
    for pt, w in footways.items():
        m.disk(*pt, .129, w*.54, w*.54, WALK, n=10)
    for pt, w in junctions.items():
        m.disk(*pt, .182, w*.5+3, w*.5+3, WALK, n=12)
        m.disk(*pt, .29, w*.5, w*.5, ROAD, n=12)
    for x, y, way in [(416, 610, 1), (624, 610, 1), (946, 610, 1), (1096, 610, 1),
                      (946, 1009, 1), (624, 248, 1), (946, 1175, 1), (854, 330, 1),
                      (624, 480, 1), (1140, 659, 1), (522, 985, 1), (854, 248, 1)]:
        for dx in (-17, 17):
            for dy in (-5, -2.5, 0, 2.5, 5):
                m.box(x+dx-2, y+dy-.56, .36, 4.4, 1.1, 0, WHITE)
    for x, y, w, d in [(360, 301, 40, 96), (360, 454, 40, 122), (360, 615, 40, 120),
                       (886, 1029, 45, 118), (1173, 628, 155, 15)]:
        m.poly(rounded(x, y, w, d, 3), .15, 'BBC1BA')
        if d > w:
            for j in range(int((d-5)//6)):
                m.box(x+1, y+3+j*6, .23, 13, .52, 0, WHITE)
                m.box(x+w-14, y+3+j*6, .23, 13, .52, 0, WHITE)
    # 花园中的非寻路装饰支路
    for p in [[(458, 379), (520, 420), (603, 464)], [(458, 464), (520, 420), (602, 375)],
              [(423, 656), (446, 678), (491, 663), (559, 654)], [(447, 746), (509, 622)],
              [(1607, 729), (1635, 712), (1664, 725), (1677, 766), (1654, 840),
               (1661, 897), (1607, 933), (1581, 1021)],
              [(1654, 840), (1628, 859), (1615, 910), (1607, 933)],
              [(1648, 896), (1640, 966), (1519, 1177)], [(1580, 808), (1612, 805), (1669, 746)],
              [(1644, 833), (1674, 862), (1699, 878), (1673, 942), (1640, 966)]]:
        m.line(p, 4.4, .134, WALK, caps=True)
    m.disk(520, 420, .19, 21, 21, WALK)
    m.disk(520, 420, .21, 13.8, 13.8, '8DB972')
    m.ring(478, 816, .15, 25, 32, 4, WALK)
    for cx, cy in [(489, 288), (546, 289)]:
        m.box(cx-25, cy-24, .06, 50, 50, 0, 'AAC595')
    m.box(519, 254, .11, 4, 72, 0, WALK)
    for x, y, a, b in [(1085, 1209, 128, 79), (1234, 1156, 77, 56),
                       (626, 717, 83, 61), (623, 866, 82, 53), (623, 1109, 89, 63)]:
        m.disk(x, y, .08, a, b, PLAZA)
    return m


def sport(m, p):
    x, y = p.center
    south = p.key == 'field_s'
    w, depth = (136, 244) if south else (130, 244)
    m.poly(rounded(x-w/2-3, y-depth/2-3, w+6, depth+6, w/2+1, 10), .19, 'E3DAC4', .22)
    m.poly(rounded(x-w/2, y-depth/2, w, depth, w/2-2, 12), .43, 'D67152')
    for i in range(7):
        iw, ih = w-5-i*4.2, depth-5-i*4.2
        a = rounded(x-iw/2, y-ih/2, iw, ih, iw/2-2, 12)
        b = rounded(x-iw/2+.48, y-ih/2+.48, iw-.96, ih-.96, iw/2-2.48, 12)
        m.band(a, b, .50, .50, 'FFF0DE')
    iw = w-33
    m.poly(rounded(x-iw/2, y-105.5, iw, 211, iw/2-2, 12), .5, 'CD694C')
    m.box(x-iw/2, y-74, .54, iw, 148, 0, '79B573')
    for j in range(0, 12, 2):
        m.box(x-iw/2, y-74+j*148/12, .58, iw, 148/12, 0, '80BE79')
    m.trim(x-iw/2+3, y-71, iw-6, 142, .66, .83, WHITE)
    m.box(x-iw/2+3, y-.44, .66, iw-6, .88, 0, WHITE)
    m.ring(x, y, .66, 14, 14, .8, WHITE)
    m.disk(x, y, .67, 1.1, 1.1, WHITE)
    for s in (1, -1):
        m.trim(x-26, y-71 if s < 0 else y+50, 52, 21, .66, .81, WHITE)
        m.trim(x-12, y-71 if s < 0 else y+64, 24, 7, .66, .81, WHITE)
        m.box(x-6, y+s*71-.33, 4, 12, .66, .53, WHITE)
        for t in (-6, 6):
            m.box(x+t-.3, y+s*71-.3, .68, .6, .6, 3.4, WHITE)
    # 西侧看台
    base = x-w/2-19
    m.box(base, y-92, .43, 17.5, 184, 1.8, 'D0D3C5')
    for i in range(6):
        m.box(base+i*2.85, y-86, 1, 2.6, 172, 1.4+(5-i)*1.55, 'EDDAC0', 'E5AF87' if i%2 else CLOUD)
    if south:
        for j in range(8):
            m.box(base+.8, y-77+j*22, 1, 1.35, 1.6, 17, '95AAAD')
        m.quad((base-4, y-80, 17), (base-4, y+80, 17),
               (base+18, y+80, 21), (base+18, y-80, 21), 'F5F8F6')
        for j in range(9):
            m.box(base-4, y-80+j*20, 16.5, 21.8, .6, .65, 'C7D1CE')


def court(m, x, y, w, d, tennis):
    m.box(x, y, .18, w, d, .17, '729F9A' if tennis else 'CF8063')
    m.box(x+2, y+2, .39, w-4, d-4, 0, '74A5B7' if tennis else '6BABA3')
    m.trim(x+2, y+2, w-4, d-4, .47, .47, WHITE)
    m.box(x+2, y+d*.5-.25, .47, w-4, .5, 0, WHITE)
    if tennis:
        m.box(x+3.7, y+2, .47, .42, d-4, 0, WHITE)
        m.box(x+w-4.1, y+2, .47, .42, d-4, 0, WHITE)
        m.trim(x+3.7, y+d*.25, w-7.4, d*.5, .47, .43, WHITE)
        m.box(x+w*.5, y+d*.25, .47, .42, d*.5, 0, WHITE)
        m.box(x+1, y+d*.5-.18, .45, w-2, .36, 1.5, 'F7F5E9')
    else:
        m.ring(x+w*.5, y+d*.5, .47, 3.5, 3.5, .5, WHITE, 15)
        for yy in [y+6, y+d-6]:
            m.ring(x+w*.5, yy, .47, 4.5, 4.5, .5, WHITE, 15)


def outdoor(p):
    m = Mesh(p.name, '06  运动与公共空间', place_id=p.key)
    x, y = p.center
    if p.style == 'track':
        sport(m, p)
    elif p.key == 'tennis':
        for i in range(6):
            court(m, 964+i*26.2, 660, 24, 36, True)
        for i in range(4):
            court(m, 964+i*37, 630, 34, 27, False)
        for x, y in [(1143, 814), (1143, 856), (1169, 856), (1143, 898), (1169, 898)]:
            court(m, x, y, 22, 39, True)
    elif p.key == 'basket':
        m.box(961, 1024, .14, 93, 74, .03, 'D58F71')
        m.box(1115, 998, .14, 126, 68, .03, 'D58F71')
        for x0, y0, n in [(966, 1027, 3), (1119, 1000, 4)]:
            for i in range(n):
                for j in range(2):
                    court(m, x0+i*29.8, y0+j*33.1, 26.5, 31.5, False)
    elif p.key == 'moon':
        outline = [(1332, 978), (1339, 959), (1356, 950), (1378, 953), (1391, 964),
                   (1395, 981), (1389, 998), (1376, 1010), (1355, 1013), (1342, 1005), (1331, 995)]
        m.poly(scaled(outline, x, y, 1.11), .06, 'ECE3C5', .26)
        m.poly(outline, .35, '78CBCD')
        m.poly(scaled(outline, x, y, .89), .41, '53B7C0')
        m.disk(1347, 983, .45, 10, 9, 'CFD8AC', .55, 18, '9BC77B')
        for dy in (-7, 1, 10):
            m.box(1365+dy*.3, y+dy, .52, 10, .8, 0, 'A8E0E5')
        m.box(1381, 988, .6, 16, 6, .5, 'B88863')
        for i in range(7):
            m.box(1382+i*2, 988, 1.12, .32, 6, 0, 'FFE7BC')
    elif p.key == 'ginkgo':
        for i in range(56):
            xx = 435+i*12.1
            if min(abs(xx-cross) for cross in [553, 624, 701, 811, 946, 1096]) < 10:
                continue
            for dy in (-15, 15):
                if dy > 0 and xx > 950:
                    continue
                m.tree(xx, 610+dy, .15, m.rng.uniform(14.7, 21.1), m.rng.choice(GINKGO), 1.18)
    else:
        w, d = {'chuxin': (45, 94), 'boyue': (81, 48), 'sanshi': (100, 25),
                'rixin': (129, 51), 'art_square': (57, 37), 'qiushi': (73, 45),
                'chunhua': (85, 59), 'olympic_sq': (91, 56)}[p.key]
        m.poly(rounded(x-w/2, y-d/2, w, d, min(w/3, d/3)), .159, PLAZA)
        for j in range(-2, 3):
            m.box(x+j*w/8-.24, y-d*.43, .193, .48, d*.86, 0, 'D7D5CA')
        if p.key == 'rixin':
            for j in range(3):
                m.ring(x, y, .214, 27+j*9, 11+j*4, 1.37, 'D6C1A1')
            m.disk(623, 1155, .21, 5, 5, 'F2E9D6', .83)
            m.disk(623, 1155, 1.04, .53, .53, '82989B', 29, 9)
            m.box(623.3, 1154.5, 24, 9, .38, 5.4, 'D8543E')
    return m


def distance_to_path(x, y, a, b):
    dx, dy = b[0]-a[0], b[1]-a[1]
    t = min(1., max(0., ((x-a[0])*dx+(y-a[1])*dy)/(dx*dx+dy*dy)))
    return hypot(x-a[0]-t*dx, y-a[1]-t*dy)


def greenery():
    m = Mesh('树阵 · 花园与林带', '07  校园植被')
    rng = m.rng
    used = set()
    def plant(x, y, size=1, palette=GREENS, pine=False):
        x, y = round(x, 1), round(y, 1)
        if (int(x/8), int(y/8)) in used:
            return
        if any(xx-1 < x < xx+w+1 and yy-1 < y < yy+d+1 for p in PLACES for xx, yy, w, d in p.blocks):
            return
        if any(distance_to_path(x, y, a, b) < width*.5+1.25 for width, a, b in paths):
            return
        used.add((int(x/8), int(y/8)))
        m.tree(x, y, .02, rng.uniform(10, 17.5)*size, rng.choice(palette), rng.uniform(.92, 1.17), pine)
    paths = [(r.width, a, b) for r in ROADS for a, b in zip(r.points, r.points[1:])]
    def avenue(a, b, step=15, scale=1, pal=GREENS):
        n = max(1, round(dist(a, b)/step))
        for i in range(n+1):
            plant(a[0]+(b[0]-a[0])*i/n, a[1]+(b[1]-a[1])*i/n, scale, pal)
    for a, b in [
            ((368, 233), (405, 233)), ((365, 675), (365, 730)), ((368, 977), (368, 1090)),
            ((381, 1309), (582, 1309)), ((667, 1312), (1021, 1312)), ((1174, 1312), (1329, 1312)),
            ((438, 636), (513, 636)), ((427, 508), (427, 555)), ((432, 904), (520, 904)),
            ((433, 909), (433, 970)), ((535, 763), (535, 874)), ((556, 717), (556, 873)),
            ((688, 711), (688, 883)), ((566, 927), (566, 966)), ((679, 920), (679, 966)),
            ((392, 1001), (392, 1072)), ((536, 1010), (536, 1140)), ((708, 1027), (708, 1140)),
            ((536, 1195), (536, 1259)), ((709, 1184), (709, 1258)), ((744, 1023), (922, 1023)),
            ((743, 1083), (915, 1083)), ((742, 1145), (917, 1145)),
            ((746, 1191), (916, 1191)), ((921, 1201), (921, 1267)), ((935, 751), (935, 916)),
            ((820, 926), (913, 926)), ((817, 819), (922, 819)), ((761, 890), (795, 890)),
            ((714, 748), (921, 748)), ((713, 815), (791, 815)),
            ((435, 230), (609, 230)), ((438, 115), (521, 115)), ((451, 154), (612, 154)),
            ((788, 234), (862, 234)), ((901, 258), (1076, 258)), ((775, 119), (868, 119)),
            ((476, 261), (576, 261)), ((469, 350), (600, 350)), ((610, 384), (610, 464)),
            ((640, 378), (640, 463)), ((653, 378), (699, 378)), ((655, 462), (698, 462)),
            ((487, 490), (603, 490)), ((642, 489), (792, 489)), ((866, 357), (866, 457)),
            ((862, 348), (938, 348)), ((1084, 362), (1084, 413)), ((1084, 522), (1084, 574)),
            ((1110, 371), (1153, 371)), ((1112, 415), (1180, 415)), ((1111, 462), (1224, 462)),
            ((1112, 511), (1279, 511)), ((1109, 552), (1294, 552)), ((1111, 595), (1325, 595)),
            ((1227, 677), (1487, 677)), ((1511, 681), (1511, 875)),
            ((1168, 679), (1245, 892)), ((1370, 835), (1450, 835)), ((1372, 735), (1455, 735)),
            ((1326, 752), (1326, 789)), ((1276, 954), (1317, 1064)),
            ((1365, 1098), (1399, 1098)), ((1384, 1174), (1455, 1189)), ((1478, 1042), (1533, 1042)),
            ((1412, 949), (1412, 1014)), ((1298, 960), (1324, 1021)),
            ((963, 1139), (1045, 1095)), ((986, 1231), (1048, 1289)),
            ((1271, 1100), (1289, 1113)), ((1302, 1120), (1352, 1240)),
            ((90, 107), (90, 580)), ((107, 158), (183, 158)), ((108, 216), (182, 216)),
            ((224, 222), (289, 222)), ((207, 378), (290, 378)), ((221, 586), (290, 586))]:
        avenue(a, b, 14.8, rng.uniform(.85, 1.03))
    for a, b in [((456, 583), (579, 583)), ((732, 628), (913, 628)), ((635, 119), (635, 204)),
                 ((761, 119), (761, 204))]:
        avenue(a, b, 13.5, .92, ('B8C977', 'D4AF68', 'A9BF75'))
    # 片林剔除道路与建筑轮廓；选择性留白保证远视图可读。
    for x0, y0, x1, y1, n in [(1578, 680, 1775, 1046, 230), (1512, 1063, 1651, 1200, 80),
                              (1390, 1219, 1504, 1308, 58), (1314, 931, 1425, 1044, 40),
                              (426, 645, 528, 730, 43), (452, 381, 604, 466, 29),
                              (468, 528, 570, 579, 13), (560, 1176, 691, 1267, 48),
                              (108, 407, 175, 591, 46), (1270, 1247, 1350, 1302, 15),
                              (1010, 1264, 1180, 1317, 24), (443, 917, 518, 968, 12)]:
        for i in range(n):
            x, y = rng.uniform(x0, x1), rng.uniform(y0, y1)
            if not contains(MAIN if x > 340 else WEST, x, y):
                continue
            if hypot(x-1362, y-980) < 42 or hypot((x-1118)/99, (y-1205)/79) < 1:
                continue
            if any(xx-3 < x < xx+w+3 and yy-3 < y < yy+d+3 for p in PLACES for xx, yy, w, d in p.blocks):
                continue
            if any(distance_to_path(x, y, a, b) < 8.4 for a, b in edges()):
                continue
            plant(x, y, rng.uniform(.77, 1.35), pine=(i%5 == 0))
    m.tags['tree_count'] = len(used)
    return m


def street_details():
    m = Mesh('生活细节 · 路灯与停放车辆', '01  地形与街道')
    # 仅表达场景尺度，车辆数据不参与定位及寻路。
    for y0, y1 in [(304, 388), (456, 565), (617, 729), (1031, 1141)]:
        for row in range(0, y1-y0, 6):
            for dx in [0, 25]:
                if m.rng.random() < .59:
                    continue
                x, y = (887 if y0 > 1000 else 361)+dx, y0+row
                col = m.rng.choice(['E1EAE9', '577580', 'E7E3D7', '80959E', 'BACDD1', 'C17851'])
                m.box(x, y, .53, 9.6, 4.1, 1.38, col)
                m.box(x+1.6, y+.21, 1.92, 5.8, 3.63, 1.16, '4A6D79', col)
                m.box(x+2.1, y-.23, .36, 1.34, 4.61, .76, '516268')
                m.box(x+7, y-.23, .36, 1.34, 4.61, .76, '516268')
    for x in [475, 571, 660, 760, 872, 999, 1067, 1159, 1248]:
        for dy in [-11.8, 11.8]:
            yy = 610+dy
            m.disk(x, yy, .1, .63, .63, '587777', 12.4, 7)
            m.box(x-.46, min(yy, yy-dy*.32), 12.5, .92, 4, .68, '77949A')
            m.box(x-.74, yy-dy*.34-.89, 12.37, 1.48, 1.88, .65, 'FAF3DD')
    for x, y in [(612, 666), (641, 666), (598, 940), (640, 940), (604, 1171), (643, 1171),
                 (1274, 890), (1300, 876), (1331, 952), (1372, 1023), (702, 385),
                 (704, 457), (493, 398), (546, 440), (894, 575), (843, 575)]:
        m.box(x-4, y, .28, 8, 2, 1.13, 'A77E57', 'D3A475')
        m.box(x-4, y, 1.41, 8, .45, .95, 'C19962')
    for x, y in [(994, 356), (1045, 356), (1043, 724), (1097, 724),
                 (1041, 940), (1095, 940), (994, 578), (1044, 578)]:
        m.disk(x, y, .65, .74, .74, '8DA1A5', 22, 7)
        m.box(x-4, y-.48, 22.65, 8, 1.1, 2.7, 'BFCAC4', 'FAF1D5')
    return m


def models():
    yield ground()
    yield roads()
    for p in PLACES:
        if p.style == 'library':
            yield from yifu.models()
        elif p.style in ('track', 'court', 'plaza', 'avenue', 'lake'):
            yield outdoor(p)
        else:
            yield building(p)
    yield greenery()
    yield street_details()
