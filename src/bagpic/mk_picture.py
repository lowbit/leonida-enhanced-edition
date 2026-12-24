# mk_picture.py <baggie | vitality | pure> <out.png> [out.rgba]: our own drawings for the items wheel (128x128 RGBA), in the look of their
# neighbours there: dark outline, flat colors, one shadow, one light. A small zip bag with white powder; two slim vape sticks,
# the Vitality Manifestick green on its cord, the Pure one light yellow with a clear end and a drop.
import sys
from PIL import Image, ImageChops, ImageDraw, ImageFilter
Z, N = 8, 128 * 8
INK = (38, 28, 46, 255)
im = Image.new('RGBA', (N, N))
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
def paint(m, color): im.alpha_composite(Image.composite(Image.new('RGBA', (N, N), color), Image.new('RGBA', (N, N)), m))
def line(p, color, w, inside=None):
    q = Image.new('RGBA', (N, N)); ImageDraw.Draw(q).line(at(*p), fill=color, width=int(w * Z), joint='curve')
    if inside: q.putalpha(ImageChops.multiply(q.getchannel('A'), inside.point(lambda v: 255 * (v > 0))))
    im.alpha_composite(q)
def baggie():
    bag = curve((29, 32), (64, 33.5), (99, 32), (100, 60), (106, 92), (102, 110), (64, 114), (26, 110), (22, 92), (28, 60))
    strip = [(27, 14), (101, 14), (101, 33), (27, 33)]
    powder = curve((21, 88), (31, 76), (44, 71), (56, 62), (69, 60), (80, 68), (93, 74), (107, 86), (112, 124), (16, 124))
    B, T = mask(bag), mask(strip)
    paint(B, (205, 218, 232, 150)); paint(T, (222, 232, 242, 190))                       # plastic
    P = ImageChops.multiply(B, mask(powder)); paint(P, (250, 250, 253, 255))
    paint(ImageChops.multiply(P, mask(curve((18, 98), (40, 104), (66, 103), (92, 92), (112, 84), (114, 126), (14, 126)))), (207, 201, 222, 255))   # its shadow
    paint(ImageChops.multiply(P, mask(curve((40, 82), (50, 78), (56, 84), (48, 90)))), (222, 217, 233, 255))
    paint(ImageChops.multiply(P, mask(curve((70, 72), (79, 74), (80, 82), (71, 80)))), (222, 217, 233, 255))
    line(curve((21, 88), (31, 76), (44, 71), (56, 62), (69, 60), (80, 68), (93, 74), (107, 86))[:98], (104, 92, 122, 255), 2.2, B)
    for p in (((37, 43), (33, 66)), ((94, 42), (90, 52), (94, 62))): line(p, (255, 255, 255, 230), 3.4, B)   # light and a crease
    line(((56, 36), (53, 46)), (120, 116, 142, 200), 2, B); line(((73, 36), (77, 48)), (120, 116, 142, 200), 2, B)
    line(((27, 24), (101, 24)), (196, 44, 66, 255), 4.6, T); line(((27, 29.6), (101, 29.6)), (255, 255, 255, 235), 2, T)   # the zip
    for p in (bag, strip): line(p + p[:2], INK, 4.4)
    return 9
def bar(a, b, y, r):                                          # a rounded bar from x = a to b around y
    import math
    k = [math.pi * i / 16 for i in range(17)]
    return [(a + r - r * math.sin(t), y - r * math.cos(t)) for t in k] + [(b - r + r * math.sin(t), y + r * math.cos(t)) for t in k]
def stick(body, shade, light, tip, tip_shade, cord):
    y = 64
    if cord:                                                  # behind the stick: a loop from the ring at its end
        loop = curve((105, 60), (110, 46), (101, 34), (82, 28), (60, 30), (44, 39), (48, 45), (64, 39), (84, 39), (98, 50))
        line(loop + loop[:2], INK, 6.4); line(loop + loop[:2], (150, 138, 160, 255), 2.6)
    mouth, tube = bar(3, 34, y, 7.5), bar(21, 125, y, 12)
    M, T = mask(mouth), mask(tube)
    paint(M, tip); paint(ImageChops.multiply(M, mask([(0, y + 1.5), (128, y + 1.5), (128, 90), (0, 90)])), tip_shade); line(mouth + mouth[:2], INK, 3.7)
    paint(T, body); paint(ImageChops.multiply(T, mask([(0, y + 3), (128, y + 3), (128, 90), (0, 90)])), shade)
    end = mask([(103, 0), (128, 0), (128, 128), (103, 128)]) if cord else mask([(0, 0), (47, 0), (47, 128), (0, 128)])
    if cord:                                                  # a metal end with the ring
        paint(ImageChops.multiply(T, end), (214, 216, 226, 255)); paint(ImageChops.multiply(ImageChops.multiply(T, end), mask([(0, y + 3), (128, y + 3), (128, 90), (0, 90)])), (158, 158, 178, 255))
        line(((103, 40), (103, 90)), INK, 2.8, T)
        for x in (36, 44): line(((x, 40), (x, 90)), (236, 255, 240, 255), 3.4, T)
    else:                                                     # a clear end with the oil in it
        paint(ImageChops.multiply(T, end), (226, 238, 246, 255)); paint(ImageChops.multiply(ImageChops.multiply(T, end), mask([(0, y + 1), (128, y + 1), (128, 90), (0, 90)])), (240, 168, 52, 255))
        line(((47, 40), (47, 90)), INK, 2.8, T)
    line(((52, y - 6.2), (97 if cord else 113, y - 6.2)), light, 3.6, T)
    if cord:                                                  # its button
        b = bar(66, 84, y + 1.5, 4); paint(mask(b), (240, 255, 244, 255)); line(b + b[:2], INK, 2.2)
    else:
        b = curve((68, 64.5), (79, 59.5), (85, 64.5), (79, 69.5)); paint(mask(b), (246, 158, 38, 255)); line(b + b[:2], INK, 2.2)
    line(tube + tube[:2], INK, 3.7)
def vitality(): stick((58, 190, 104, 255), (30, 140, 82, 255), (186, 246, 198, 255), (62, 66, 74, 255), (40, 42, 52, 255), 1); return -42
def pure(): stick((255, 234, 150, 255), (234, 190, 92, 255), (255, 253, 232, 255), (246, 246, 250, 255), (200, 198, 214, 255), 0); return 42
turn = {'baggie': baggie, 'vitality': vitality, 'pure': pure}[sys.argv[1]]()
im = im.rotate(turn, Image.BICUBIC, center=(N / 2, N / 2))
if turn != 9: im = im.crop([12 * Z, 12 * Z, N - 12 * Z, N - 12 * Z])   # a stick on its diagonal leaves room
im = im.resize((128, 128), Image.LANCZOS)
im.save(sys.argv[2])
if len(sys.argv) > 3: open(sys.argv[3], 'wb').write(im.tobytes())
