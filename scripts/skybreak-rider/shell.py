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
                n = np.cross(a, b)
                normals.append(n / max(1e-8, np.linalg.norm(n)))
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
        for i in range(3):

            def vent(u, v):
                a = 0.56 + i * 0.35 + 0.19 * u + 0.23 * v
                return cap(pi + side * a, 0.16 + 0.44 * v + 0.04 * sin(pi * u), 0.0026)

            panel(vent, rubber, 4, 8)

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
            a = 2*pi*u
            return (side*(.114+.004*v),1.64+.017*cos(a)*v,-.014+.017*sin(a)*v)
        panel(fastener, bone, 14, 2)
    panel(lambda u,v: np.multiply(jaw(u,0),[1-.6*v,1,1-.6*v]), rubber, 36, 3)

    # Projecting visor with a distinct dark underside.
    def peak(u, v):
        x = 2 * u - 1
        return (0.126 * x, 1.752 + 0.035 * v - 0.023 * x * x, 0.082 + 0.161 * v - 0.057 * x * x)

    panel(peak, carbon, 18, 5)
    panel(lambda u,v: np.add(peak(u,v),(0,.006,0)), copper, 22, 6)
    panel(lambda u, v: np.add(peak(u, 1), (0, 0.006 * v, 0)), copper, 18, 1)
    optical = np.zeros(len(points))
    optical[lens_start:lens_end] = 1
    optical_uv = np.column_stack((optical, np.zeros_like(optical)))
    optical_uv[lens_start:lens_end, 1] = np.repeat(np.arange(13)/12, 37)
    return tuple(map(np.array, (points, normals, triangles, colors, optical_uv)))
