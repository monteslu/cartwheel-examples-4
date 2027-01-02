"""Build both sides of the long-travel bike in rider coordinates.

Millimetres, +X rider's right, +Y up, -Z ahead. Each cross section
carries its finish and occlusion. Brake travel is a second pose.
"""
import struct
import sys
from pathlib import Path
import numpy as np

# sRGB, smoothness, metal, cloth
carbon = (0x242528, .49, .21, 0)
alloy = (0x252528, .74, .41, 0)
rubber = (0x24252a, .18, .01, .19)
hose = (0x191b21, .39, 0, .10)
silver = (0x989999, .87, .65, 0)
dark = (0x16171d, .30, .07, 0)
gun = (0x444440, .68, .52, 0)
blue = (0x1467a0, .8, .45, 0)
leather = (0x202126, .16, .02, .78)
mesh = (0x2c2b2e, .08, .0, 1)
suede = (0x1c1f24, .08, 0, 1)
reflector = (0xeee4d8, .16, 0, .75)
thread = (0x88837c, .10, 0, .92)
orange = (0xec681e, .13, 0, 1)
red = (0x9c310e, .1, 0, .95)
brass = (0x996533, .77, .53, 0)

verts, normals, indices, finish, travel = [], [], [], [], []
side = 1
count = 0
external = False


def unit(x):
    return x / np.maximum(1e-8, np.linalg.norm(x, axis=-1, keepdims=True))


def loft(p, mat, motion=None, closed=True, outward=None):
    global count
    u, v, _ = p.shape
    a = np.gradient(p, axis=0)
    b = np.roll(p, -1, axis=1) - np.roll(p, 1, axis=1)
    if not closed:
        b[:, (0, -1)] = np.gradient(p, axis=1)[:, (0, -1)]
    n = unit(np.cross(a, b))
    centre = p.mean(axis=1, keepdims=True)
    flip = np.sum(n * (p - centre)) < 0
    if outward is not None:
        flip = np.sum(n * (p - outward)) < 0
    elif not closed:
        flip = np.sum(n[..., 1]) < 0
    if flip:
        n = -n
    mir = [side, 1, 1]
    verts.append((p * mir).reshape(-1, 3))
    normals.append((n * mir).reshape(-1, 3))
    faces = np.arange((u - 1) * v).reshape(u - 1, v)
    wrap = np.roll(faces, -1, axis=1)
    if not closed:
        faces, wrap = faces[:, :-1], wrap[:, :-1]
    f = np.stack((faces, faces + v, wrap, wrap, faces + v, wrap + v), axis=-1).reshape(-1, 3)
    indices.append(count + (f[:, ::-1] if flip != (side < 0) else f))
    if motion:
        q = motion(p)
        if q.shape[-1] == 3:
            q = np.concatenate((q, np.zeros_like(q[..., :1])), axis=-1)
        travel.append((q * [side, 1, 1, 1]).reshape(-1, 4))
    else:
        travel.append(np.zeros((u * v, 4)))
    c, g, m, soft = mat
    finish.append(np.tile([c >> 16, c >> 8 & 255, c & 255, g * 255, m * 255, soft * 255], (u * v, 1)))
    count += u * v


def curve(keys, steps):
    """Centrally differenced cubic spline through the section centres."""
    p = np.array(keys, float)
    if steps == 1:
        return p
    tangents = np.gradient(p, axis=0)
    t = np.arange(steps)[:, None] / steps
    return np.vstack([p[i] + (p[i + 1] - p[i]) * t * t * (3 - 2 * t)
                      + (tangents[i] * (1 - t) - tangents[i + 1] * t) * t * (1 - t)
                      for i in range(len(p) - 1)] + [p[-1:]])


def superellipse(angle, power):
    x = np.cos(angle)
    return np.sign(x) * np.abs(x) ** power


def tube(keys, mat, sides=16, steps=1, ref=(0, 1, 0), power=1, motion=None, adjust=None):
    if external:
        sides = max(6, (sides * 5 + 4) // 8)
        steps = max(1, (steps + 1) // 2)
    sections = curve(keys, steps)
    c = sections[:, None, :3]
    tangent = unit(np.gradient(c, axis=0))
    u = unit(np.cross(tangent, ref))
    v = np.cross(u, tangent)
    a = np.arange(sides)[None, :, None] * (2 * np.pi / sides)
    r = np.maximum(.06, sections[:, None, 3:4])
    h = np.maximum(.06, sections[:, None, -1:])
    p = c + u * superellipse(a, power) * r + v * superellipse(a - np.pi / 2, power) * h
    if adjust:
        p = adjust(p, c)
    loft(p, mat, motion)


def stud(x, y, z, profile, mat, sides=16, motion=None):
    tube([(x, y + h, z, r) for h, r in profile], mat, sides, ref=(1, 0, 0), motion=motion)


def bolt(x, y, z, size=1):
    # Lower flared washer and the bevel and socket of the bolt itself.
    def lathe(rings, mat, sides=14):
        stud(x, y, z, np.array(rings) * size, mat, sides)
    lathe([(-4, 4.5), (-.7, 4.55), (-.4, 4.2), (-.33, 3.3)], dark)
    lathe([(-1, 3.86), (.55, 3.87), (.92, 3.43), (1.02, 2.1)], silver)
    lathe([(1.03, 2.25), (.73, 1.94), (-.6, 1.89), (-.69, .1)], dark, 6)


def sleeve(x, w, y, z, r, mat, slope=.0, sides=24):
    profile = [(0, r - 3), (.06, r - .6), (.16, r), (.85, r), (.96, r - .52), (1, r - 3)]
    tube([(x + d * w, y, z + d * w * slope, h) for d, h in profile], mat, sides)


def stem():
    tube([(0, -4, -14, 19, 16), (0, -3, -5, 21, 18), (0, -3, 18, 21, 15),
          (0, -5, 32, 18, 14), (0, -10, 47, 23, 11), (0, -10, 57, 19, 9)], alloy, 28, 3, power=.6)
    stud(0, -3, 48, [(-57, 19), (-26, 20), (-23, 18), (9, 18), (12, 17),
                     (13, 15), (14, 13), (14.22, 7), (13, 6), (10, 4)], gun, 32)
    stud(0, 12, 48, [(-1, 15), (.62, 14), (1.24, 11), (1.32, 7), (.85, 6)], alloy, 32)
    bolt(0, 13.77, 48, 1.39)


def bar(bands=None):
    first = count
    tube([(-1, 0, 0, 17.44), (62, 0, 0, 17.42), (99, 2, 1, 16.5), (145, 12, 4, 14.4),
          (178, 17, 8, 12.4), (222, 20, 13, 11.11), (272, 21, 20, 11.1),
          (390, 23, 37, 11.1)], carbon, 32, 6)
    if bands is not None:
        bands.append(slice(first, count))
    sleeve(14, 15, 0, 0, 20, alloy, sides=32)
    # Reinforced bridge, machined slots and paired clamping screws.
    for z in (-17, 17):
        tube([(21, 3, z, 7, 7), (21, 12, z, 7, 7), (21, 14, z, 6.9, 6.8),
              (21, 15, z, 6, 6), (21, 15.2, z, .3, .3)], alloy, 16, ref=(1, 0, 0), power=.69)
        bolt(21, 16, z, 1.09)
    for t, y in ((34, 0), (40, -.12)):
        sleeve(t, 1.6, y, 0, 17.55, gun)
    # The external model has a complete fork below the head tube.
    if not external:
        tube([(0, -33, 49, 17, 10), (29, -34, 46, 10, 9), (54, -34, 45, 22, 11),
              (71, -34, 45, 12, 11)], alloy, 24, 3, power=.68)
        stud(55, -32, 45, [(-122, 15), (-32, 15), (-28, 16), (-12, 16)], brass)
        stud(55, -32, 45, [(-11, 19), (10, 19), (14, 16), (16, 15), (17, 11)], dark, 24)
        stud(55, -32, 45, [(12, 14), (17, 14), (19, 13), (20, 12), (21, 9)], blue, 24)
        bolt(55, -8, 45, 1.3)
    # Knurled grip, lock rings and end plug.
    tube([(251, 21, 17, 12), (254, 21, 17.4, 14.7), (267, 21, 19.5, 15),
          (374, 23, 34.9, 15.9), (387, 23, 36.7, 16), (390, 23, 37, 14)], rubber, 28)
    for pos, w, r, mat in [(242, 8, 13, dark), (251, 9, 15.9, gun), (260, 2, 15.5, dark),
                           (378, 11, 17, alloy), (389, 4, 16, dark)]:
        sleeve(pos, w, 21 + (pos - 250) * .016, 17 + (pos - 250) * .144, r, mat, .144)
    bolt(255, 38.9, 17.72, .69)
    for i in range(10):
        sleeve(263 + i * 2.6, 1.28, 21.2, 19 + i * .38, 15.28, rubber, .144, 16)


def squeeze(p):
    # Rotate 15 degrees about the vertical hinge.
    x, z = p[..., 0] - 223, p[..., 2] + 30
    return np.stack((-.034 * x - .259 * z, x * -.027, .259 * x - .034 * z), -1)


def trigger(p):
    follow = np.clip((24 - p[..., 2]) * .021, 0, 1)
    return squeeze(p) * follow[..., None]


def hydraulic():
    # Split clamp and the forged body of the master cylinder.
    sleeve(215, 18, 20, 13.4, 15.37, alloy, .14)
    for z in (-1, 26):
        stud(224, 21, z, [(-11, 8), (8, 8), (10, 7), (10.1, .3)], alloy)
        bolt(224, 34.6, z, .96)
    tube([(224, 20, 10, 9, 8), (222, 20, -4, 9, 8), (216, 18, -15, 14, 9),
          (210, 17, -26, 24, 10), (208, 17, -33, 25, 9), (207, 17, -41, 19, 8),
          (207, 17, -43, 14, 6), (207, 17, -44, .2, .2)], alloy, 20, 2, power=.6)
    tube([(183, 19, -32, 1, 1), (185, 19, -32, 9, 7), (190, 19, -32, 11, 8),
          (215, 19, -32, 11, 8), (226, 19, -32, 9, 8)], gun, 18, power=.52)
    tube([(185, 27, -32, 6, 1.5), (189, 27, -32, 9, 1.8), (213, 27, -32, 9, 1.8),
          (222, 27, -32, 5, 1.5)], alloy, power=.55)
    bolt(192, 29, -32, .76)
    bolt(209, 29, -34, .62)
    stud(223, 20, -30, [(-10, 8), (9, 9), (10, 8), (10.2, 3)], dark)
    bolt(223, 31, -30, 1.13)
    stud(232, 20, -16, [(-6, 4), (7, 5), (8, 4), (8.1, .2)], red)
    bolt(232, 28, -16, .65)
    tube([(222, 20, -30, 7, 6), (237, 19, -31, 7, 5), (251, 18, -35, 6, 4.6),
          (271, 16, -41, 5, 4.9), (297, 14, -42, 4.6, 5.2), (308, 14, -44, 5, 5.5),
          (313, 14, -46, 4, 4), (315, 14, -46, .2, .2)], gun, 16, 3, power=.8, motion=squeeze)
    # Hose crimp and bleed ferrule on each line.
    for x, w, r, mat in ((177, 9, 5, gun), (170, 7, 5.4, alloy), (168, 3, 4.5, silver)):
        sleeve(x, w, 18, -32 + .21 * (x - 177), r, mat, .21, 12)
    for line in (0, 1):
        q = 1.5 + 3.4 * side
        begin = [(174, 18, -32, 2.72), (150, 17, -37, 2.63)] if not line else [
            (229, 11, -4, 2.26), (175, 9, -16, 2.19)]
        d = line * 27
        end = [(112, 25 + q - .37*d, -68 + d, 2.49), (66, 26 + q - .37*d, -99 + d, 2.58),
               (28 + q, 8 - .48*d, -109 + d, 2.44), (8 + 2*q, -23 - .67*d, -96 + d, 2.48),
               (1 + q, -64, -84 + d, 2.46), (-9, -124, -23, 2.48), (-50, -156, 34, 2.46)]
        if external:
            # Reach the cable port and fork crown in the external frame.
            end = end[:-2] + [(-8, -88, -66 + d, 2.45),
                              (-14, -116, -48 + d, 2.46),
                              (-26, -144, -44 + d, 2.39)]
            if side == -1 and line == 0:
                end += [(-78, -173, -84, 2.48), (-87, -245, -115, 2.44),
                        (-81, -342, -149, 2.46), (-70, -444, -206, 2.41),
                        (-59, -540, -247, 2.46), (-49, -607, -281, 2.36)]
        def bend(p):
            arch = np.clip((-p[..., 2] - 37 + d) / (61 if line else 59), 0, 1)
            return np.concatenate((np.zeros_like(p), (arch * (7 + q * .56))[..., None]), axis=-1)
        tube(begin + end, hose, 12, 5, ref=(.34, 1, -.1), motion=bend)


def glove(landmarks=None):
    def mark(name):
        if landmarks is not None:
            landmarks[name] = count
    mark("palm")
    # Rounded palm and the back of the hand, running forward to the
    # individual knuckles. Constrict the wrist underneath the cuff.
    def wrinkle(p, c):
        x, y, z = np.moveaxis(p, -1, 0)
        rear = np.clip((z - 5) / 45, 0, 1)
        p[..., 1] += rear * (.82 * np.sin(z * .43 - x * .082 + side) + .38 * np.sin(z * .77 + x * .15))
        return p
    tube([(334, 8, 108, 26, 16), (334, 8, 95, 29, 18), (332, 11, 85, 35, 23),
          (330, 16, 64, 44, 24), (326, 21, 40, 46, 21), (324, 32, 24, 45, 15),
          (323, 38, 12, 43, 11), (324, 39, 6, 37, 8), (324, 39, 2, 23, 1)],
         leather, 32, 4, power=.82, adjust=wrinkle)
    mark("thumb")
    # Soft thumb folds around the inboard end of the grip.
    tube([(318, 14, 66, 17), (297, 12, 56, 15), (285, 6, 37, 15),
          (281, 1, 22, 13), (285, 0, 12, 12), (292, 1, 6, 10), (298, 2, 4, .1)],
         suede, 18, 3, ref=(0, 1, .35))
    # The three shorter fingers each wrap under the grip at a slightly
    # different angle. Thin piping follows the protective outer panels.
    for i in range(3):
        mark(i)
        x = 314 + i * 22 - i * i * .85
        y, z = 22.5, 25 + i * 3
        r = 11.83 - .48 * i
        def section(a, radius):
            t = np.deg2rad(a)
            reach = 24.6 + .4 * i
            return (x - .017*a, y + reach*np.cos(t), z - reach*np.sin(t), radius, radius*.92)
        finger = [section(a, r*s) for a, s in [(-14,.87),(13,1.08),(35,1),(47,.9),(62,1.01),
                                                (89,1),(105,.88),(124,.97),(150,.86),(167,.52),(171,.09)]]
        tube(finger, mesh, 16, 3, ref=(1, 0, 0), power=.83)
        tube([(x, 44, z+16, 4, 2), (x-.6, 51, z+7, 9, 5), (x-.6, 54, z-4, 10, 6), (x-1, 53, z-14, 9, 5),
              (x-2, 46, z-22, 8, 4.5), (x-2, 39, z-23, 5, 3), (x-2, 34, z-23, 2, .45)], leather, 16, 3,
             ref=(0, .83, -.57), power=.98)
        tube([(x+4, 55, z+4, .32), (x+6, 59, z-8, .55), (x+5, 56.4, z-14, .48),
              (x+4, 48, z-23, .17)], thread, 7, 3)
        if not external:
            # Tapered protective cap sits over the seam at each of the
            # bent knuckles. The shorter fingers curl closer to the grip.
            pad = (0x333237,.23,.034,.61)
            tube([(x-.7,55.1,z-15,1,.32),(x-.77,58.9,z-11,7.32,1.46),
                  (x-.8,59.4,z-6,7.03,1.62),(x-.56,58.8,z-2,6.31,1.53),
                  (x-.45,56.45,z+2,5.4,.84),(x-.3,54.47,z+4,1,.3)],
                 pad,12,3,ref=(0,1,-.35),power=.64)
            tube([(x-7,57.1,z-4,.17),(x-5,59.98,z-5,.48),(x-1,60.76,z-6,.74),
                  (x+4.8,60.2,z-7,.42),(x+6,59.4,z-8,.14)],rubber,7,3)
    mark("index")
    # Index fingertip folds over the brake. Its base stays anchored at
    # the first knuckle while the upper joints follow the lever.
    tube([(296, 30, 46, 12), (293, 40, 28, 13), (291, 47, 12, 13.1), (289, 45, -7, 11.8),
          (287, 40, -26, 11), (286, 34, -43, 11.9), (286, 24, -53, 11.1),
          (287, 12, -54, 10.2), (287, 7, -52, 8.1), (287, 3, -49, .3)],
         leather, 20, 4, ref=(1, 0, 0), power=.84, motion=trigger)
    tube([(290, 52, 17, 4, 2), (290, 56.4, 7, 10, 5.5), (289, 53.8, -8, 10, 4.9),
          (287, 48.6, -26, 10, 4.2), (286, 44, -39, 9, 4.5), (286, 38, -48, 9, 3.5), (286, 33, -51, 6, 2)],
         orange, 16, 3, ref=(0, 1, -.25), power=.77, motion=trigger)
    for offset in (-7, 7):
        tube([(290+offset,58,11,.3), (290+offset,59,1,.66), (288+offset,54.8,-16,.48),
              (287+offset,48.6,-31,.29)], red, 7, 3, motion=trigger)
    mark("panels")
    # The stretch mesh runs under the knuckle pads between two seams.
    tube([(335, 31, 90, 23, 3), (332, 36.3, 75, 28, 4), (328, 40, 54, 33, 5),
          (325, 43, 35, 34, 6), (325, 47, 19, 32, 6), (327, 48, 12, 20, 4)],
         mesh, 30, 4, power=.74, adjust=wrinkle)
    tube([(372, 23, 51, .25), (366, 38, 47, 2), (360, 43, 39, 3.4),
          (354, 48, 29, 3.3), (344, 52, 17, 3.5), (340, 51, 10, 1)], orange, 12, 4)
    for offset in (-1, 1):
        tube([(321 + 21*offset, 48, 12, .24), (324+17*offset, 50.7, 26, .63),
              (324+24*offset, 47, 37, .67), (327+26*offset, 43, 52, .59),
              (331+25*offset, 36, 78, .39)], suede, 7, 4)
    tube([(290, 25, 39, .5, .5), (295, 39, 43, 3, 1), (305, 45.5, 46, 5.8, 1.8),
          (322, 46, 57, 7.1, 1.6), (339, 43, 59, 5.3, 1.35), (351, 41, 56, 4, 1.25),
          (365, 34, 48, .62, .28)], reflector if external else (0xcac8bf, .16, 0, .75), 12, 4, power=.45)
    # Lace the reflective strip to its dark backing. Each stitch
    # sinks back into the fabric at the ends.
    tube([(295, 37, 43, 2, 1), (305, 44, 46, 7.2, 1.7),
          (322, 44.7, 57, 9, 1.7), (339, 41.7, 59, 6.6, 1.7),
          (351, 39.5, 56, 5.4, 1.5), (365, 33, 48, .83, .35)], suede, 12, 4, power=.5)
    seam = curve([(300, 43, 45), (306, 46.8, 51), (321, 47, 62),
                  (335, 44.5, 64), (347, 42.8, 62), (360, 36, 54)], 7)
    for start, stop in zip(seam[::2], seam[1::2]):
        mid = .52 * start + .48 * stop + [0, .31, 0]
        tube([(*start, .25), (*mid, .36), (*stop, .24)], thread, 6)
    tube([(331, 8, 73, 39, 26), (332, 10, 77, 40, 29), (333, 9, 85, 39, 27),
          (335, 8, 99, 37, 27), (335, 7, 103, 33, 21)], suede, 32, 3, power=.83)
    tube([(332, 9, 83, 40, 28), (334, 9, 86, 40, 29), (334, 9, 97, 41, 30),
          (335, 8, 101, 41, 30), (335, 8, 103, 40, 28), (335, 8, 104, 36, 26)], leather, 32, 2, power=.81)
    for z in (86, 100):
        tube([(333, 9, z, 40, 29), (333, 9, z+.58, 41.3, 30.5),
              (333, 9, z+1, 39, 28)], thread, 32, power=.84)
    # Velcro tab and the grip point on the wrist.
    tube([(313, 24, 89, 3, 1), (324, 36, 91, 6, 2.2), (340, 39, 92, 6.6, 2.8),
          (352, 36.2, 93, 6.3, 2.6), (363, 28, 94, 5, 1.9), (367, 22, 93, 1, 1)],
         rubber, 10, 3, power=.55)
    tube([(352, 38.5, 87, .65), (353, 38.9, 91, 1.35), (353, 38.4, 96, .68)],
         orange, 8, 3)
    if external:
        # The articulated forearm ends inside the wrist cuff.
        tube([(335, 9, 96, 36, 22), (335, 8, 103, 37, 27),
              (335, 8, 106, 35, 27), (335, 8, 109, 23, 18),
              (335, 8, 108, .8, .8)], suede, 28, 3, power=.85)
        return
    mark("sleeve")
    # Follow the ulna from the wrist to the wider edge of the elbow
    # guard. The fabric gathers against both cuffs, with tension across
    # the middle. Panel boundaries follow the displaced cloth.
    def folds(p, c):
        x, y, z = np.moveaxis(p, -1, 0)
        gather = np.exp(-((z - 137)/27)**2) + .89*np.exp(-((z - 213)/28)**2)
        pleat = z - .21*y + .34*x + side*13 + 7.1*np.sin(.042*x + .032*y - .03*z)
        crimp = np.cos(.221*pleat + 2*np.sin(.076*z + side))
        tension = np.sin(.193*z + .044*y - .06*x + side)
        crest = (1.2 - 4.8*np.maximum(0,crimp)**3)*gather
        warp = np.sin(.20*z - .026*y + .087*x - side) + .56*np.sin(.38*z - .071*x)
        amount = (crest + .64*warp + 1.82*tension) * np.clip((z-106)/16,0,1)
        return p + unit(p - c)*amount[..., None]

    # .098 on cloth marks the panels dyed in the earned team colour.
    textile = (0x173d4a, .102, .098, 1)
    insert = (0x202939, .159, 0, .92)
    binding = (0x55838b, .11, 0, .9)
    seam = (0x151b23, .031, 0, .97)
    tape = (0xd75017, .126, 0, .96)
    keys = [(333, 8, 92, 30, 21), (334, 8, 99, 33, 22), (335, 6, 105, 35, 25),
            (336, 6, 116, 36, 26), (337, 4, 124, 39, 31), (344, 0, 148, 42, 34),
            (354, -4, 175, 45, 39), (365, -11, 195, 47, 41), (373, -18, 216, 50, 44),
            (382, -27, 239, 51, 45), (388, -38, 264, 49, 45)]
    sections = curve(keys, 7)
    c = sections[:, None, :3]
    direction = unit(np.gradient(c, axis=0))
    u = unit(np.cross(direction, (0,1,0)))
    v = np.cross(u,direction)
    axis = (sections[:,2:3,None] - 164) * .0055 + .34
    def ribbon(start, stop, count, finish, relief=0):
        q = np.linspace(0,1,count)[None,:,None]
        theta = axis + start + (stop-start)*q
        raise_mm = relief*np.sin(np.pi*q)**.5
        p = c + u*np.cos(theta)*(sections[:,None,3:4]+raise_mm)
        p += v*np.sin(theta)*(sections[:,None,4:5]+raise_mm)
        loft(folds(p,c), finish, closed=False, outward=c)
    # Avoid closed caps where the cuffs cover the ends. Disjoint
    # fabric pieces share an edge along each lengthwise seam.
    ribbon(-.53, -.39, 5, tape, .4)
    ribbon(-.39, -.33, 4, seam, .82)
    ribbon(-.33, .78, 11, insert)
    ribbon(.78, .82, 3, binding, .92)
    ribbon(.82, .88, 3, seam, .44)
    ribbon(.88, 2.41, 17, textile)
    ribbon(2.41, 2.58, 6, tape, .41)
    ribbon(2.58, 2.63, 3, seam, .76)
    ribbon(2.63, 3.38, 8, textile)
    ribbon(3.38, 2*np.pi-.53, 15, insert)
    tube([(335, 6, 101, 36, 26), (335, 6, 105, 38, 28),
          (336, 6, 115, 38, 28), (336, 6, 116, 35, 26)], seam, 32, 3, power=.86)
    tube([(335, 6, 107, 38, 28), (336, 6, 109, 39, 28.75),
          (336, 6, 110, 38, 28)], tape, 32, power=.86)

    # The rider can turn and look down to the side. Continue the arm
    # past the elbow and behind the eye, into the shoulder of the jersey.
    jersey = (0x1f2f3c, .095, 0, 1)
    edge = (0x42515c, .19, .02, .82)
    sleeve = [(378, -23, 228, 44, 39), (387, -33, 257, 55, 50),
              (389, -47, 295, 55, 49), (383, -56, 338, 56, 53),
              (368, -49, 383, 60, 57), (335, -35, 430, 64, 58),
              (309, -21, 461, 66, 62), (272, -4, 502, 68, 66),
              (232, 11, 546, 79, 74), (192, 11, 582, 86, 79),
              (110, -49, 590, 114, 94), (0, -104, 592, 110, 88)]
    tube(sleeve, jersey, 38, 6, adjust=folds)
    # Stretch-knit cuff with a bound edge and a moulded elbow cup.
    guard = [(378, -23, 224, 56, 46), (380, -25, 231, 58, 53),
             (383, -27, 239, 59, 51), (389, -37, 266, 60, 54),
             (391, -44, 291, 59, 52), (389, -52, 317, 57, 51),
             (382, -56, 343, 62, 59), (369, -50, 377, 64, 61),
             (355, -44, 402, 65, 63), (349, -40, 412, 62, 59)]
    tube(guard, mesh, 38, 5, power=.89)
    tube([(379, -24, 228, 59, 52), (380, -25, 232, 60, 54),
          (381, -26, 235, 59, 53)], suede, 36, 2)
    tube([(388, -34, 251, 59, 53), (388, -35, 254, 61, 56),
          (389, -36, 259, 61, 56), (389, -37, 262, 59, 53)], edge, 36, 2)
    tube([(385, -32, 259, 57, 49), (390, -37, 274, 60, 56),
          (390, -42, 284, 61, 56), (389, -45, 289, 58, 51)], suede, 36, 3, power=.87)
    tube([(412, -75, 277, 9, 8), (419, -83, 298, 34, 18),
          (415, -90, 332, 44, 26), (406, -87, 363, 44, 27),
          (399, -81, 390, 31, 16), (383, -62, 405, 9, 8)], rubber, 28, 4, power=.78)


def riding_position():
    """External bar, hydraulic lines and padded gloves in the bike's frame."""
    global external, side
    assert not verts, "Build a single bike per bake"
    external = True
    palms, bands = [], []
    stem()
    for side in (-1, 1):
        bar(bands)
        hydraulic()
        start = count
        glove()
        palms.append(slice(start, count))
    # The bake uses metres and positive Z forward until serialization.
    p = np.vstack(verts) * [.001, .001, -.001] + [0, 1.026, .502]
    n = np.vstack(normals) * [1, 1, -1]
    color = np.vstack(finish)[:, :3] / 255.
    # This material uses a 1x1 white map. The free V channel tags
    # both gloves so the renderer can shade fabric separately from metal.
    uv = np.zeros((len(p), 2))
    for glove_range in palms:
        uv[glove_range, 1] = -1.
    for bar_range in bands:
        uv[bar_range, 1] = -2.
    return p, n, np.vstack(indices), 1.38 * np.maximum(.012, color ** 2.14), uv


def save(path):
    from occlusion import visibility
    points, n, faces = np.vstack(verts), np.vstack(normals), np.vstack(indices)
    assert count < 65536 and np.isfinite(points).all()
    occ = visibility((points * .003).astype('f'), n, faces.astype('i'), 96)
    color = np.column_stack((np.vstack(finish), (occ * .91 + .09) * 255))
    # The shoulders reach almost 0.65 m behind the bar. Preserve
    # micrometre detail on the lever pivots inside the signed range.
    assert np.max(abs(points))*44 < 32767
    with Path(path).open('wb') as out:
        out.write(struct.pack('<II', count, faces.size))
        faces.astype('<u2').tofile(out)
        np.rint(points * 44).astype('<i2').tofile(out)
        np.rint(n * 127).astype('i1').tofile(out)
        np.clip(np.rint(color), 0, 255).astype('u1').tofile(out)
        np.clip(np.rint(np.vstack(travel) * 4), -127, 127).astype('i1').tofile(out)
    print(count, 'vertices,', len(faces), 'triangles,', Path(path).stat().st_size, 'bytes')


if __name__ == '__main__':
    stem()
    for side in (-1, 1):
        bar()
        hydraulic()
        glove()
    save(sys.argv[1])
