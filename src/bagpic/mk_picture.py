# mk_picture.py <out.png> [out.rgba]: the Coke Baggie's picture for the items wheel, our own drawing (128x128 RGBA): a small
# zip bag with white powder, in the look of its neighbours there: dark outline, flat colors, one shadow, one light.
import sys
from PIL import Image, ImageChops, ImageDraw, ImageFilter
Z, N = 8, 128 * 8
INK = (38, 28, 46, 255)
def at(*p): return [(x * Z, y * Z) for x, y in p]
def curve(*p, n=14):                                          # closed smooth line through the points (Catmull-Rom)
    r = []
    for i in range(len(p)):
        a, b, c, d = (p[(i + k - 1) % len(p)] for k in range(4))
        for j in range(n):
            t = j / n
            r.append(tuple(.5 * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t ** 3) for k in (0, 1)))
    return r
def mask(p):
    m = Image.new('L', (N, N)); ImageDraw.Draw(m).polygon(at(*p), fill=255); return m
def paint(im, m, color): im.alpha_composite(Image.composite(Image.new('RGBA', (N, N), color), Image.new('RGBA', (N, N)), m))
def line(im, p, color, w, inside=None):
    q = Image.new('RGBA', (N, N)); ImageDraw.Draw(q).line(at(*p), fill=color, width=int(w * Z), joint='curve')
    if inside: q.putalpha(ImageChops.multiply(q.getchannel('A'), inside.point(lambda v: 255 * (v > 0))))
    im.alpha_composite(q)
bag = curve((29, 32), (64, 33.5), (99, 32), (100, 60), (106, 92), (102, 110), (64, 114), (26, 110), (22, 92), (28, 60))
strip = [(27, 14), (101, 14), (101, 33), (27, 33)]
powder = curve((21, 88), (31, 76), (44, 71), (56, 62), (69, 60), (80, 68), (93, 74), (107, 86), (112, 124), (16, 124))
im = Image.new('RGBA', (N, N)); B, T = mask(bag), mask(strip)
paint(im, B, (205, 218, 232, 150)); paint(im, T, (222, 232, 242, 190))                   # plastic
P = ImageChops.multiply(B, mask(powder)); paint(im, P, (250, 250, 253, 255))
paint(im, ImageChops.multiply(P, mask(curve((18, 98), (40, 104), (66, 103), (92, 92), (112, 84), (114, 126), (14, 126)))), (207, 201, 222, 255))   # its shadow
paint(im, ImageChops.multiply(P, mask(curve((40, 82), (50, 78), (56, 84), (48, 90)))), (222, 217, 233, 255))
paint(im, ImageChops.multiply(P, mask(curve((70, 72), (79, 74), (80, 82), (71, 80)))), (222, 217, 233, 255))
line(im, curve((21, 88), (31, 76), (44, 71), (56, 62), (69, 60), (80, 68), (93, 74), (107, 86))[:98], (104, 92, 122, 255), 2.2, B)
for p in (((37, 43), (33, 66)), ((94, 42), (90, 52), (94, 62))): line(im, p, (255, 255, 255, 230), 3.4, B)   # light and a crease
line(im, ((56, 36), (53, 46)), (120, 116, 142, 200), 2, B); line(im, ((73, 36), (77, 48)), (120, 116, 142, 200), 2, B)
line(im, ((27, 24), (101, 24)), (196, 44, 66, 255), 4.6, T); line(im, ((27, 29.6), (101, 29.6)), (255, 255, 255, 235), 2, T)   # the zip
for p in (bag, strip): line(im, p + p[:2], INK, 4.4)
im = im.rotate(9, Image.BICUBIC, center=(N / 2, N / 2)).resize((128, 128), Image.LANCZOS)
im.save(sys.argv[1])
if len(sys.argv) > 2: open(sys.argv[2], 'wb').write(im.tobytes())
