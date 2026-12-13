"""轻量的几何积木。平面坐标向右为东、向下为南，高度向上。"""
from math import cos, sin, hypot, pi, tau
from random import Random


def ellipse(x, y, a, b, n=36, angle=0):
    return [(x+a*cos(tau*i/n+angle), y+b*sin(tau*i/n+angle)) for i in range(n)]


def rounded(x, y, w, d, r, n=5):
    r = min(w/2-.01, d/2-.01, r)
    centers = [(x+w-r, y+d-r), (x+r, y+d-r), (x+r, y+r), (x+w-r, y+r)]
    return [(cx+r*cos((j+i/n)*pi/2), cy+r*sin((j+i/n)*pi/2))
            for j, (cx, cy) in enumerate(centers) for i in range(n+1)]


def scaled(points, cx, cy, sx, sy=None):
    if sy is None:
        sy = sx
    return [(cx+(x-cx)*sx, cy+(y-cy)*sy) for x, y in points]


class Mesh:
    def __init__(self, name, group, **tags):
        self.name, self.group, self.tags = name, group, tags
        self.verts, self.faces, self.colors = [], [], []
        self.rng = Random(name)
        self.layers = {}

    def layer(self, points, z):
        # 分离共面的铺装和屋面。相邻边共线时仍允许在同一层。
        xs, ys = zip(*points)
        l, r, t, b = min(xs), max(xs), min(ys), max(ys)
        layer = round(z*256)
        while any(l < right and r > left and t < bottom and b > top
                  for left, right, top, bottom in self.layers.get(layer, [])):
            layer += 2
        self.layers.setdefault(layer, []).append((l, r, t, b))
        return layer/256

    def face(self, inds, color):
        self.faces.append(inds)
        self.colors.append(color)

    def quad(self, a, b, c, d, color):
        i = len(self.verts)
        self.verts.extend((a, b, c, d))
        self.face((i, i+1, i+2, i+3), color)

    def poly(self, points, z, color, height=0, roof=None):
        # 顺时针屏幕坐标在 Blender 中须反转，底面省略。
        pts = list(points)
        if sum(a*d-b*c for (a, b), (c, d) in zip(pts, pts[1:]+pts[:1])) < 0:
            pts.reverse()
        n = len(pts)
        k = len(self.verts)
        top = self.layer(pts, z+height) if len(pts) != 5 else z+height
        self.verts.extend((x, y, top) for x, y in pts)
        self.face(tuple(range(k+n-1, k-1, -1)), roof or color)
        if height != 0:
            self.verts.extend((x, y, z) for x, y in pts)
            for i in range(n):
                a, b = k+i, k+(i+1)%n
                self.face((a, b, b+n, a+n), color)

    def box(self, x, y, z, w, d, h, color, roof=None):
        self.poly([(x, y), (x+w, y), (x+w, y+d), (x, y+d)], z, color, h, roof)

    def disk(self, x, y, z, a, b, color, h=0, n=28, roof=None):
        self.poly(ellipse(x, y, a, b, n), z, color, h, roof)

    def band(self, outer, inner, z, top, color):
        """两个屏幕顺时针闭合环间的台面、倒角或外立面。"""
        n = len(outer)
        assert n == len(inner)
        start = len(self.verts)
        self.verts.extend((x, y, z) for x, y in outer)
        self.verts.extend((x, y, top) for x, y in inner)
        for i in range(n):
            a, b = start+i, start+(i+1)%n
            self.face((a+n, b+n, b, a), color)

    def ring(self, x, y, z, a, b, width, color, n=36):
        self.band(ellipse(x, y, a, b, n), ellipse(x, y, a-width, b-width, n), z, z, color)

    def strip(self, a, b, width, z, color, height=0):
        dx, dy = b[0]-a[0], b[1]-a[1]
        length = hypot(dx, dy)
        if length < .001:
            return
        vx, vy = -dy/length*width*.5, dx/length*width*.5
        self.poly([(a[0]+vx, a[1]+vy), (b[0]+vx, b[1]+vy),
                   (b[0]-vx, b[1]-vy), (a[0]-vx, a[1]-vy)], z, color, height)

    def line(self, pts, width, z, color, height=0, caps=False):
        for a, b in zip(pts, pts[1:]):
            self.strip(a, b, width, z, color, height)
        if caps:
            for x, y in pts:
                self.disk(x, y, z+.01, width*.5, width*.5, color, height, 10)

    def trim(self, x, y, w, d, z, width, color):
        self.box(x, y, z, w, width, 0, color)
        self.box(x, y+d-width, z, w, width, 0, color)
        self.box(x, y+width, z, width, d-width*2, 0, color)
        self.box(x+w-width, y+width, z, width, d-width*2, 0, color)

    def tree(self, x, y, z, h, green, size=1, pine=False):
        rng = self.rng
        self.disk(x, y, z, .042*h, .042*h, '977654', h*.45, 5)
        phase = rng.random()*pi
        a = h*rng.uniform(.265, .335)*size
        b = a*rng.uniform(.82, 1.04)
        rings = [(.25, .71), (.42, 1.0), (.72, .9), (.95, .5), (1, .16)]
        if pine:
            rings = [(.22, .92), (.62, .6), (.78, .34), (1, .06)]
        last = None
        for i, (height, r) in enumerate(rings):
            points = ellipse(x, y, a*r, b*r, 7, phase+i*.32)
            if i:
                self.band(last, points, z+prev*h, z+height*h, green)
            last, prev = points, height
        self.poly(last, z+h, green)

    def stair(self, x, y, w, d, z, h, steps, color, south=True):
        for i in range(steps):
            self.box(x, y+i*d/steps, z, w, d/steps, h*(steps-i if south else i+1)/steps, color)

    def dash(self, a, b, width, z, color, length, gap):
        dx, dy = b[0]-a[0], b[1]-a[1]
        dist = hypot(dx, dy)
        t = gap*.5
        while t+length < dist:
            self.strip((a[0]+dx*t/dist, a[1]+dy*t/dist),
                       (a[0]+dx*(t+length)/dist, a[1]+dy*(t+length)/dist), width, z, color)
            t += length+gap
