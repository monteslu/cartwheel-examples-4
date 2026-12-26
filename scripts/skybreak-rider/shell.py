"""Full-face downhill helmet. Coordinates are in metres in the head bind pose."""

import numpy as np
from math import cos, sin, pi


def helmet():
    points, normals, triangles, colors = [], [], [], []
    carbon = (0.018, 0.026, 0.035)
    graphite = (0.064, 0.083, 0.098)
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

    panel(lambda u, v: cap(2 * pi * u, 1.10 * v), graphite, 64, 18)
    for side in (-1, 1):
        for offset, width, color in [
            (0.18, 0.075, copper),
            (0.30, 0.032, bone),
            (0.70, 0.26, carbon),
        ]:
            panel(
                lambda u, v: cap(
                    pi + side * (offset + side * width * u + 0.27 * v), v * 0.83, 0.0018
                ),
                color,
                2,
                13,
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

    # Face guard curves out from the ears below the goggles.
    def jaw(u, v):
        a = (u - 0.5) * 3.87
        return (0.104 * sin(a), 1.57 + 0.057 * v + 0.082 * (1 - cos(a)), 0.011 + 0.158 * cos(a))

    panel(jaw, graphite, 36, 4)
    panel(lambda u, v: np.add(jaw(u, 0.75 + 0.09 * v), (0, 0, 0.001)), copper, 36, 1)

    # Projecting visor with a distinct dark underside.
    def peak(u, v):
        x = 2 * u - 1
        return (0.111 * x, 1.758 + 0.019 * v - 0.023 * x * x, 0.082 + 0.125 * v - 0.057 * x * x)

    panel(peak, carbon, 18, 5)
    panel(lambda u, v: np.add(peak(u, 1), (0, 0.006 * v, 0)), copper, 18, 1)
    return tuple(map(np.array, (points, normals, triangles, colors)))
