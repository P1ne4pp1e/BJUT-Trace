"""构造 Windows 多尺寸应用图标，需要 Pillow。"""
from pathlib import Path
from PIL import Image, ImageDraw

s = 8
im = Image.new('RGBA', (128*s, 128*s))
draw = ImageDraw.Draw(im)


def pts(*seq):
    return [i*s for i in seq]


draw.rounded_rectangle(pts(1, 1, 127, 127), radius=s*29, fill='#064B4E')
draw.ellipse(pts(21, 16, 99, 94), fill='#F3FAED')
draw.polygon(pts(28, 78, 92, 78, 60, 112), fill='#F3FAED')
draw.ellipse(pts(41, 36, 79, 74), fill='#064B4E')
draw.ellipse(pts(81, 69, 114, 102), fill='#064B4E')
draw.ellipse(pts(87, 75, 108, 96), fill='#F8AC53')
im.save(Path(__file__).resolve().parents[2] / 'assets/icons/Trace.ico',
        sizes=[(x, x) for x in [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]])
