"""在 Blender 正交北向总图上标注地点。仅用于离线导览图，程序内标签随相机投影。"""
from pathlib import Path
from functools import lru_cache
import sys
from PIL import Image, ImageDraw, ImageFont, ImageEnhance, ImageFilter

sys.dont_write_bytecode = True
from campus import MAIN, WEST, PLACES

PREVIEW = Path(__file__).resolve().parents[2] / 'docs/images'
INK, PINE, SEA = '#173940', '#064f50', '#087970'
MUTED, PAPER, OCHRE = '#45666b', '#fbfdfa', '#b75625'
SCALE = 3000/1835


def screen(pt):
    return round(1500+(pt[0]-932)*SCALE), round(1105+(pt[1]-714)*SCALE)


@lru_cache
def font(size, bold=True):
    return ImageFont.truetype('C:/Windows/Fonts/msyh' + ('bd' if bold else '') + '.ttc', size)


def base_image():
    bg = Image.open(PREVIEW / 'north.png').convert('RGB')
    if bg.size != (3000, 2210):
        raise ValueError('请使用 3000 × 2210 的原始北向总图')
    bg = ImageEnhance.Color(bg).enhance(1.34)
    bg = ImageEnhance.Contrast(bg).enhance(1.08)
    stencil = Image.new('L', bg.size)
    draw = ImageDraw.Draw(stencil)
    for area in (MAIN, WEST):
        poly = [screen(p) for p in area]
        draw.polygon(poly, fill=255, outline=255, width=5)
        draw.line(poly+poly[:1], fill=255, width=58, joint='curve')
    return Image.composite(bg, Image.new('RGB', bg.size, '#edf3f2'), stencil.filter(ImageFilter.GaussianBlur(14)))


def pill(d, x, y, name, size, color, bg, *, pad=12):
    f = font(size)
    w, h = int(d.textlength(name, font=f)/2)+pad, size//2+8
    if bg:
        d.rounded_rectangle((x-w, y-h+2, x+w, y+h+3), 9, fill=(16, 57, 62, 32))
        d.rounded_rectangle((x-w, y-h, x+w, y+h), 9, fill=bg, outline=(255, 255, 255, 190), width=2)
    else:
        w -= pad-4
        h -= 3
    d.text((x, y-2), name, fill=color, font=f, anchor='mm', stroke_width=0 if bg else 4, stroke_fill=PAPER)
    return x-w, y-h, x+w, y+h


def heading(d):
    d.text((2136, 129), '拾迹    /    校园寻物地图', font=font(33), fill=SEA, anchor='lm')
    d.text((2132, 234), '北京工业大学', font=font(84), fill=INK, anchor='lm')
    d.text((2134, 336), '平乐园校区', font=font(55), fill=PINE, anchor='lm')
    d.line((2138, 413, 2870, 413), fill='#b5cdca', width=3)
    d.text((2140, 468), '校园示意图    ·    北向    /    无测绘比例', fill=MUTED, font=font(29, False), anchor='lm')
    x, y = 2816, 231
    d.text((x, y-107), 'N', font=font(34), fill=INK, anchor='mm')
    d.polygon([(x, y-73), (x-29, y+54), (x, y+28)], fill=PINE)
    d.polygon([(x, y-73), (x+29, y+54), (x, y+28)], fill='#429791')


def legend(d):
    x, y = 119, 1332
    d.text((x, y), '地图图例', font=font(39), fill=INK, anchor='lm')
    d.line((x, y+49, x+300, y+49), fill='#b6cdca', width=3)
    choices = [('校门', PAPER, OCHRE, '校区出入口'), ('一教', PINE, PAPER, '主要地标'),
               ('公寓', '#765737', None, '学生住宿'), ('广场', '#35714f', None, '室外地点'),
               ('场馆', '#215f82', None, '体育设施'), ('楼宇', INK, None, '其他建筑')]
    for index, (label, color, bg, title) in enumerate(choices):
        at = y+116+index*78
        pill(d, x+39, at, label, 23, color, bg)
        d.text((x+114, at-2), title, font=font(26, False), fill=INK, anchor='lm')
    d.line((x, y+565, x+300, y+565), fill='#b6cdca', width=3)
    d.text((x, y+625), f'{len(PLACES)} 处可检索地点', font=font(29), fill=PINE, anchor='lm')
    d.text((x, y+684), '含 6 座校门和 14 栋学生公寓', font=font(22, False), fill=MUTED, anchor='lm')


def roads(d):
    for word, coord, vertical in [
            ('思 源 路', (678, 248), False), ('日 新 路', (543, 985), False),
            ('博 雅 路', (841, 1175), False), ('四 教 北 路', (1388, 659), False),
            ('秋实路', (416, 699), True), ('学子路', (624, 398), True),
            ('春华路', (946, 1091), True), ('实训路', (1523, 777), True),
            ('奥林匹克路', (1096, 538), True), ('西大望路', (334, 248), True)]:
        x, y = screen(coord)
        for i, text in enumerate(word if vertical else [word]):
            at = y+(i-(len(word)-1)/2)*27 if vertical else y
            d.text((x, at-1), text, font=font(19), fill=MUTED, anchor='mm', stroke_width=3, stroke_fill='#fcfdf9')


def annotate():
    page = base_image()
    d = ImageDraw.Draw(page, 'RGBA')
    heading(d)
    legend(d)
    roads(d)
    placed = {}
    offsets = {'gate_west_e': (-6, -40), 'gate_w': (-12, 9), 't2': (18, 0), 'chuxin': (-31, 0),
               'd13': (25, 0), 'd14': (26, 0), 'hvac': (25, 0), 'gate_n': (0, -23),
               'gate_e': (30, -8), 'transport': (43, 0), 'print': (42, 0), 'gate_se': (19, 15)}
    for p in PLACES:
        x, y = screen(p.center)
        dx, dy = offsets.get(p.key, (0, 0))
        if p.key.startswith('gate_'):
            style = (24, PAPER, OCHRE)
        elif p.rank <= 1 or p.key in {'service', 'olympic_dining', 'gourmet'}:
            style = (24 if p.rank <= 1 else 21, PINE, (253, 255, 252, 242))
        elif p.key == 'intl_dorm' or (p.key.startswith('d') and p.key[1:].isdigit()):
            style = (21, '#765737', None)
        elif p.style in ('plaza', 'avenue'):
            style = (24 if p.style == 'avenue' else 22, '#35714f', None)
        elif p.style in ('court', 'pool') or p.key == 'training':
            style = (21, '#215f82', None)
        else:
            style = (22, INK, None)
        if p.key == 'gate_west_e':
            d.line((x, y, x+dx, y+dy), width=4, fill=OCHRE)
            d.ellipse((x-5, y-5, x+5, y+5), fill=OCHRE)
        box = pill(d, x+dx, y+dy, p.name, *style)
        for other, b in placed.items():
            if box[2]+3 > b[0] and box[0]-3 < b[2] and box[3]+3 > b[1] and box[1]-3 < b[3]:
                raise ValueError('标注重叠 ' + p.name + ' / ' + other)
        placed[p.name] = box
    assert len(placed) == len(PLACES)
    page.save(PREVIEW / 'guide.jpg', quality=92, subsampling=0, optimize=True)
    print('已标注', len(placed), '处地点')


if __name__ == '__main__':
    annotate()
