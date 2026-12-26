"""Grades the renders, adds the caption and writes the NV12 files that MoleCam ships.  python pack.py <mole.ppm> <empty.ppm> <out folder>"""
import subprocess, sys, pathlib
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont, ImageFilter
FONT = '/usr/share/fonts/truetype/google-fonts/ofl/montserrat/Montserrat[wght].ttf'
def graded(p):
    subprocess.run([sys.executable, 'grade.py', p, '/tmp/g.png'], check=True)
    a = cv2.imread('/tmp/g.png')
    return cv2.cvtColor(cv2.bilateralFilter(cv2.medianBlur(a, 3), 5, 14, 2), cv2.COLOR_BGR2RGB)
def spaced(d, x, y, text, font, gap, fill):
    w = sum(d.textlength(c, font=font) + gap for c in text) - gap; x -= w / 2
    for c in text: d.text((x, y), c, font=font, fill=fill); x += d.textlength(c, font=font) + gap
def nv12(a, path):
    a = a.astype(np.float32); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    y = 16 + .1826*r + .6142*g + .062*b; u = 128 - .1006*r - .3386*g + .4392*b; v = 128 + .4392*r - .3989*g - .0403*b
    h, w = y.shape; d = lambda c: c.reshape(h//2, 2, w//2, 2).mean((1, 3))
    pathlib.Path(path).write_bytes(np.clip(y + .5, 16, 235).astype('u1').tobytes() + np.clip(np.stack([d(u), d(v)], -1) + .5, 16, 240).astype('u1').tobytes())
out = pathlib.Path(sys.argv[3]); out.mkdir(exist_ok=True)
im = Image.fromarray(graded(sys.argv[1]))
def font(size, weight):
    f = ImageFont.truetype(FONT, size); f.set_variation_by_axes([weight]); return f
glow = Image.new('RGBA', im.size, (0, 0, 0, 0)); d = ImageDraw.Draw(glow)
def words(d, a):
    spaced(d, 960, 158, 'GONE UNDERGROUND', font(62, 300), 17, (244, 238, 224, a)); spaced(d, 960, 254, 'back shortly', font(33, 400), 5, (255, 176, 120, a))
words(d, 150); glow = glow.filter(ImageFilter.GaussianBlur(14)); im = Image.alpha_composite(im.convert('RGBA'), glow)
top = Image.new('RGBA', im.size, (0, 0, 0, 0)); words(ImageDraw.Draw(top), 255); im = Image.alpha_composite(im, top).convert('RGB'); im.save('mole.png')
nv12(np.asarray(im), out/'after_hours.nv12'); nv12(graded(sys.argv[2]), out/'molehill.nv12')
