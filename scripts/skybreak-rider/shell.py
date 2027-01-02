"""Full-face downhill helmet. Coordinates are in metres in the head bind pose."""

import numpy as np
from math import cos, sin, pi


def helmet():
    points, normals, triangles, colors = [], [], [], []
    carbon = (0.018, 0.026, 0.035)
    graphite = (0.105, 0.155, 0.19)
    rubber = (0.006, 0.009, 0.012)
    copper = (1.04, 0.25, 0.045)
    bone = (0.83, 0.77, 0.63)

    def panel(surface, tint, nx, ny):
        start = len(points)
        for j in range(ny + 1):
            for i in range(nx + 1):
                u, v = i / nx, j / ny
                a = np.subtract(surface(u + 0.0001, v), surface(u - 0.0001, v))
                b = np.subtract(surface(u, v + 0.0001), surface(u, v - 0.0001))
                # Differentiation happens in metres. The cross product
                # can be 1e-13 on a small bevel. Normalize before
                # quantizing, including the fasteners and vent rims.
                n = np.cross(a, b)
                area = np.linalg.norm(n)
                assert np.isfinite(area) and area > 1e-21
                normals.append(n / area)
                points.append(surface(u, v))
                colors.append(tint(u, v) if callable(tint) else tint)
                if i and j:
                    k = start + j * (nx + 1) + i
                    triangles.extend([k - nx - 2, k - nx - 1, k - 1, k - 1, k - nx - 1, k])

    # Crown with two raised reinforcement channels and a swept rear rim.
    def cap(angle, v, lift=0):
        h = 1.53 * v - 0.12
        r = cos(h)
        x = sin(angle) * r
        channel = np.exp(-230 * (abs(x) - 0.43) ** 2)
        return (
            (0.117 + lift) * x,
            1.731 + (0.15 + lift) * sin(h) + 0.006 * channel,
            -0.031 + (0.164 + lift) * cos(angle) * r,
        )

    # Trace the paint boundaries with the mesh itself. Adjacent paint
    # panels share their edges, including the sweep over each ear.
    def stripe(u, index):
        a = 2 * pi * u
        trim = .205 + .118 * cos(a) - .052 * cos(3 * a)
        return (0, trim, trim + .045, trim + .075, .56 + .24 * cos(a), 1)[index]

    for i, (paint, rows) in enumerate([(carbon, 6), (copper, 2), (rubber, 2),
                                       (graphite, 11), ((.67, .64, .57), 12)]):
        def panel_height(u, v):
            level = stripe(u, i) * (1 - v) + stripe(u, i + 1) * v
            return cap(2 * pi * u, 1.10 * level)

        panel(panel_height, paint, 72, rows)
    for side in (-1, 1):
        for offset, width, color in [
            (0.18, 0.135, copper),
            (0.30, 0.032, bone),
            (0.70, 0.26, carbon),
        ]:
            panel(
                lambda u, v: cap(
                    pi + side * (offset + side * width * u + 0.27 * v), v * 0.83, 0.0028
                ),
                color,
                4,
                19,
            )
        # Swept exhausts on the back of the shell. The recessed
        # floor is black foam. The raised rim catches a grazing sun.
        for k, (offset, width, level, high) in enumerate([
            (.56, .19, .185, .425), (.91, .176, .155, .357), (1.24, .154, .127, .302),
            (.052, .202, .622, .291), (2.27, .213, .404, .284)
        ]):
            def louvre(u, v, h):
                reach = 4*v*(1-v)
                shape = .29 + .71*abs(reach)**.42
                a = offset + width * (.5 + side*(u-.5)*shape) + .32*v
                return cap(pi + side*a, level + high*v, .0036 + h)
            def port(u, v):
                return louvre(u, .015+.97*v, .0004)
            panel(port, rubber, 4, 12)
            for edge in [0, 1]:
                def lip(u,v):
                    outer = 1-u if edge == 0 else u
                    x = edge + (2*edge-1)*(.145*outer)
                    v = .015 + .97*v
                    raised = (.0045 + .0035*sin(pi*v)) * sin(pi*outer)
                    return louvre(x, v, raised)
                panel(lip, graphite if k != 3 else bone, 4, 12)
            for level_at in (.23, .61):
                panel(lambda u, v: louvre(u, level_at + .039*v, .0019), carbon, 4, 2)

    # Wraparound goggle strap, liner and smoke lens.
    def wrap(u, v, radius, height, base):
        a = u * 2 * pi
        return (
            radius * sin(a),
            base + height * v + 0.012 * cos(a),
            -0.029 + radius * 1.38 * cos(a),
        )

    panel(lambda u, v: wrap(u, v, 0.113, 0.089, 1.64), carbon, 56, 4)
    panel(lambda u, v: wrap(u, v, 0.119, 0.039, 1.674), rubber, 56, 2)
    panel(lambda u, v: wrap(u, v, 0.12, 0.006, 1.688), copper, 56, 1)
    panel(lambda u, v: wrap(u, v, 0.116, 0.015, 1.636), rubber, 56, 1)
    panel(
        lambda u, v: wrap((u - 0.5) * 0.33, v, 0.122, 0.061, 1.651),
        lambda u, v: (0.045 + 0.25 * v**4, 0.09 + 0.37 * v**4, 0.13 + 0.48 * v**4),
        24,
        6,
    )

    # The elastic strap is under tension between the goggles and
    # buckle. Keep the lower hem separate from the padded ear cup.
    for height, color in [(1.678, graphite), (1.704, bone)]:
        panel(lambda u, v: wrap(u, v, .1204, .0027, height), color, 84, 1)
    for base in (.352, .498):
        for x in (0., .038):
            panel(lambda u, v: wrap(base+x+.008*u, v, .124, .048, 1.669), carbon, 6, 3)
        for y in (1.669, 1.712):
            panel(lambda u, v: wrap(base+.046*u, v, .124, .005, y), graphite, 10, 1)

    # Curved mirrored lens. A contrasting outer gasket gives the cheek
    # pieces a seat and keeps a thin return around the bridge of the nose.
    def lens(u, v, inset=0):
        a = 2.53 * (u-.5)
        brim = .014 * cos(a) + .025 * np.exp(-40*a*a) * (1-v)
        return ((.122-inset)*sin(a), 1.648+brim+.066*v, -.013+(.167-inset - 2.52*(brim+.066*v-.047)**2)*cos(a))

    panel(lambda u,v: lens(1.04*u-.02,1.19*v-.095,.004), rubber, 36, 8)
    lens_start = len(points)
    panel(lens, lambda u,v: (.04 + .58*v**6, .17 + .78*v**3, .29 + 1.02*v*v), 36, 12)

    lens_end = len(points)
    # A raised gasket follows the bridge of the nose. A second,
    # narrower bead seats the mirrored lens against the frame.
    for start, length, inset, hue in [
        (-.165, .16, -.0005, carbon), (.984, .155, -.0004, carbon),
        (-.032, .046, -.0021, copper), (.959, .065, -.002, copper)
    ]:
        panel(lambda u,v: lens(u, start+length*v, inset-.0028*sin(pi*v)), hue, 50, 4)
    for side in (-1, 1):
        def corner(u, v):
            a = .5 + .508 * side + .019 * (2*u-1)
            return lens(a, -.108+1.223*v, -.0039*sin(pi*u))
        panel(corner, graphite, 5, 10)

    # Face guard curves out from the ears below the goggles.
    def jaw(u, v):
        a = (u - 0.5) * 3.87
        return ((.107+.008*cos(a))*sin(a), 1.537+.092*v+.064*(1-cos(a)),
                .013 + (.167 + .011*sin(pi*v))*cos(a))

    panel(jaw, graphite, 48, 9)
    panel(lambda u,v: np.add(jaw(u, .16*v), (0,0,.0018)), rubber, 44, 2)
    for side in [-1,1]:
        def cheek(u,v):
            a = .63 + .36*u
            return np.add(jaw(a, .23 + .41*v + .19*u), (.002,.001,.002))*[side,1,1]
        panel(cheek, copper, 14, 3)
        for k in range(3):
            def port(u,v):
                return np.add(cheek(.065+.25*k+.15*u+.06*v,.16+.62*v),(.002*side,0,.001))
            panel(port, rubber, 4, 4)
    for k in range(5):
        panel(lambda u,v: np.add(jaw(.409+.039*k+.024*u,.22+.42*v), (0,0,.002)), rubber, 3, 5)
    panel(lambda u, v: np.add(jaw(u, 0.75 + 0.09 * v), (0, 0, 0.001)), copper, 36, 1)

    # Ear cups and cheek liner sit under the strap and join the chin
    # bar to the shell all the way to the lower edge of the jaw.
    for side in [-1, 1]:
        def cheek_pad(u, v):
            a = .65 + 1.59*u
            return (side*.111*sin(a), 1.552+.013*u+.121*v, -.017+.168*cos(a))
        panel(cheek_pad, carbon, 16, 5)
        def fastener(u,v):
            a = -side * 2 * pi * u
            r = .001 + .013 * v
            return (side*(.121-.002*v), 1.64+r*cos(a), -.014+r*sin(a))
        panel(fastener, graphite, 16, 3)
    panel(lambda u,v: np.multiply(jaw(u,0),[1-.6*v,1,1-.6*v]), rubber, 36, 3)

    # The peak is a pair of moulded skins with a pinched leading lip.
    # Four open ducts pass through to the brow. Cut the openings along
    # patch boundaries so their walls meet both surfaces exactly.
    def peak(x, v, skin):
        flank = x * x
        width = .124 + .009 * sin(pi * v) - .018 * v**4
        lateral = width * x * (.88 + .12 * v) + .012 * x**3 * (1 - v)
        rib = .0041 * np.exp(-250 * (flank - .322)**2)
        spine = .0072 * np.exp(-36 * flank)
        base = 1.746 - .015 * flank + .036 * v - .021 * v * flank
        y = base + .011 * sin(pi * v) + (rib + spine) * sin(2.8 * v) + .0045 * skin
        z = .031 - .055 * flank + v * (.203 - .021 * flank) - .011 * flank**5
        return (lateral, y, z)

    # A transverse rib protects the edges from a direct strike. Running
    # the upper panels from right to left turns the lit normals skyward.
    xcut = [-1., -.867, -.643, -.476, -.228, -.072, .072, .228, .476, .643, .867, 1.]
    ycut = [0., .225, .405, .625, .764, .94, 1.]
    nx = [3, 5, 3, 5, 3, 5, 3, 5, 3, 5, 3]
    ny = [3, 3, 4, 3, 4, 2]

    def patch(i, j):
        if i in (1, 9) and j in (1, 2):
            return None
        if i in (3, 7) and j in (2, 3):
            return None
        if j == 5:
            return copper if 1 < i < 9 else carbon
        if i in (0, 10):
            return rubber
        if i in (2, 8):
            return copper
        if i == 5:
            return graphite
        return carbon

    for i, (a, b) in enumerate(zip(xcut, xcut[1:])):
        for j, (c, d) in enumerate(zip(ycut, ycut[1:])):
            hue = patch(i, j)
            if hue is None:
                continue
            panel(lambda u, v: peak(b-(b-a)*u, c+(d-c)*v, 1), hue, nx[i], ny[j])
            panel(lambda u, v: peak(a+(b-a)*u, c+(d-c)*v, 0), rubber, nx[i], ny[j])
            if i == 0 or patch(i-1, j) is None:
                panel(lambda u,v: peak(a, c+(d-c)*u, v), graphite, ny[j], 1)
            if i == len(nx)-1 or patch(i+1, j) is None:
                panel(lambda u,v: peak(b, d-(d-c)*u, v), graphite, ny[j], 1)
            if j == 0 or patch(i, j-1) is None:
                panel(lambda u,v: peak(b-(b-a)*u, c, v), graphite, nx[i], 1)
            if j == len(ny)-1 or patch(i, j+1) is None:
                edge = copper if j == len(ny)-1 else graphite
                panel(lambda u,v: peak(a+(b-a)*u, d, v), edge, nx[i], 1)

    # Side hinges with recessed, slotted fasteners. Tangents on the
    # two sides are opposite to keep the metal faces lit from outside.
    for side in (-1, 1):
        def hinge(u, r, pad):
            angle = 2 * pi * u * side
            return (side * (.118 + pad), 1.733 + r * cos(angle), .004 + r * sin(angle))

        panel(lambda u,v: hinge(u, .02 - .006*v, .006*v), carbon, 24, 3)
        panel(lambda u,v: hinge(u, .014 - .004*v, .006), copper, 24, 1)
        panel(lambda u,v: hinge(u, .010 - .003*v, .006 - .002*v), rubber, 24, 2)
        panel(lambda u,v: hinge(u, .007 - .004*v, .004 + .002*v), bone, 18, 2)
        panel(lambda u,v: hinge(u, .003 - .00299*v, .005), rubber, 18, 1)

    assert np.allclose(np.linalg.norm(normals, axis=1), 1.)
    optical = np.zeros(len(points))
    optical[lens_start:lens_end] = 1
    optical_uv = np.column_stack((optical, np.zeros_like(optical)))
    optical_uv[lens_start:lens_end, 1] = np.repeat(np.arange(13)/12, 37)
    return tuple(map(np.array, (points, normals, triangles, colors, optical_uv)))
