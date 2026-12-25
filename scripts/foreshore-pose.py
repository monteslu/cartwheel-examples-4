"""Bake a coasting stance, tuck, and two hand-down slides on the CC0 rig."""
import json
import numpy as np
from PIL import Image
from numpy import array as A, cos, sin
from numpy.linalg import norm

g = json.load(open("cyclist.json"))

m = g["meshes"][0]
M = lambda v: A(v).reshape(4, 4).T
B = M(g["joints"]["hips"]) @ M(g["ib"][0])
sc = 1.095
points = (A(m["POSITION"]) @ B[:3, :3].T + B[:3, 3]) * sc
normals = A(m["NORMAL"])
j = {n: M(v)[:3, 3] * sc for n, v in g["joints"].items()}

tex = np.asarray(Image.open("cyclist.png").convert("RGB"))
uv = A(m["TEXCOORD_0"])
x, y, z = points.T
col = tex[(uv[:, 1] * 2048).astype(int), (uv[:, 0] * 2048).astype(int)].astype(float)
shirt = (
    (y > 0.84)
    & (y < 1.58)
    & (np.abs(x) < 0.341)
    & ((col[:, 2] > col[:, 0] * 1.35) | (col.min(1) > 134))
)
faces = A(m["idx"]).reshape(-1, 3)
panel = shirt[faces].sum(1) >= 2
# Extra space at the waist and shoulders for loose downhill kit.
cloth = shirt[:, None] * np.clip((y[:, None] - 0.96) * 13, 0, 1)
points += normals * cloth * (0.008 + 0.003 * np.cos(86 * y[:, None] + 13 * x[:, None]))
# Build up the helmet shell.
points += normals * np.clip((y[:, None] - 1.72) * 18, 0, 1) * 0.016


def rx(a):
    return A([[1, 0, 0], [0, cos(a), -sin(a)], [0, sin(a), cos(a)]])


def unit(x):
    return x / norm(x)


def align(a, b):
    a, b = unit(a), unit(b)
    x, y, z = np.cross(a, b)
    k = A([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3) + k + k @ k / (1 + a @ b)


def bend(a, b, h, l1, l2):
    v = b - a
    d = norm(v)
    v /= d
    c = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
    return a + v * c + unit(h - v * (h @ v)) * np.sqrt(max(0, l1 * l1 - c * c))


def pose(t):
    T = {}

    def put(name, loc, r):
        T[name] = (r, loc - r @ j[name])

    def at(n, q):
        return T[n][0] @ j[q] + T[n][1]

    def yaw(a):
        return A([[cos(a), 0, sin(a)], [0, 1, 0], [-sin(a), 0, cos(a)]])
    slide = (0, 0, -1, 1)[t]
    crouch = t != 0
    put("hips", A([.22 * slide, (.57 if slide else .71 if crouch else .94), -.10]), yaw(-.75) @ rx(.32))
    for n,p,a in [("spine","hips",.82),("spine1","spine",1.16),("chest","spine1",1.28),
                  ("neck","chest",.76),("head","neck",.18)]:
        put(n, at(p,n), yaw((-.44 if n!="head" else 0)+.50*slide) @ rx(a if crouch else a*.39))
    for sign, side in [(1, "_L"), (-1, "_R")]:

        def chain(names, a, b, h):
            f, k, end = [n + side for n in names]
            mid = bend(a, b, A(h), norm(j[k] - j[f]), norm(j[end] - j[k]))
            put(f, a, align(j[k] - j[f], mid - a))
            put(k, mid, align(j[end] - j[k], b - mid))

        f = "foot" + side
        foot = A([.06, .184, .265 * sign])
        chain(["thigh","calf","foot"],at("hips","thigh"+side),foot,[-.6,0,1 if sign>0 else .66])
        put(f,foot,yaw(-.76 if sign>0 else -1.43))
        T["toe" + side] = T[f]
        shoulder = "shoulder" + side
        T[shoulder] = T["chest"]
        start = at(shoulder, "upperarm" + side)
        wrist = start + A([sign*.46, -.28, sign*.18])
        if slide == sign:
            wrist = A([sign*.70, .11, .36])
        elif t == 1:
            wrist = A([sign*.13, .87, -.19])
        chain(
            ["upperarm", "forearm", "hand"],
            at(shoulder, "upperarm" + side),
            wrist,
            [sign * 0.92, -0.37, -0.48],
        )
        hand = "hand" + side
        put(
            hand,
            wrist,
            align(j["middle_01" + side] - j[hand], A([sign * 0.014, -0.034, 0.078])),
        )
        for finger in ["index", "middle", "ring", "pinky", "thumb"]:
            p = hand
            for knuckle in range(1, 4):
                n = finger + "_0" + str(knuckle) + side
                put(
                    n,
                    at(p, n),
                    rx(0.65 * knuckle if finger != "thumb" else 0.18) @ T[hand][0],
                )
                p = n
    mat, off = map(A, zip(*(T.get(n, T["head"]) for n in g["bones"])))
    rot = mat[A(m["JOINTS_0"])]
    w = A(m["WEIGHTS_0"])
    R = np.einsum("nk,nkij->nij", w, rot)
    P = np.einsum("nij,nj->ni", R, points) + np.einsum(
        "nk,nkj->nj", w, off[A(m["JOINTS_0"])]
    )
    N = np.einsum("nij,nj->ni", R, normals)
    return P, N


out = open("skate.bin", "wb")


def save(P, N, uv, idx, base):
    def write(q, t):
        out.write(A(q, dtype=t).tobytes())

    assert len(uv) <= 75000 and np.max(idx) < len(uv) and len(idx) % 3 == 0
    assert np.max(np.abs(P)) < 3.2767 and np.all(np.isfinite(N))
    assert base.shape == (len(uv), 3)
    write([len(uv), len(idx), len(P)], "<u4")
    write(idx, "<u4")
    write(uv, "<f4")
    for p, n in zip(P, N, strict=True):
        sun = np.clip(n @ [0.72, 0.44, -0.6], 0, 1)
        col = base * (0.32 + 0.93 * sun[:, None] + 0.12 * np.maximum(n[:, 1:2], 0))
        write(np.round(p * [10000, 10000, -10000]), "<i2")
        write(np.clip(col * 156, 0, 255), "u1")
        out.write(bytes(-out.tell() % 4))


P, N = zip(*(pose(t) for t in range(4)))
print(np.min(P, axis=(0, 1)), np.max(P, axis=(0, 1)))


def subset(mask, coords, light):
    keys, indices = np.unique(faces[mask].flatten(), return_inverse=True)
    save(A(P)[:, keys], A(N)[:, keys], coords[keys], indices, light[keys])


kit = np.full(points.shape, 1.12)
# Light from the sky, lower fill on the inside of each thigh.
kit[(y < 0.94) & (y > 0.25)] *= 0.84
helmet = (y > 1.691) & (col.min(1) > 98)
kit[abs(x) > .544] *= A([.065,.13,.17])
kit[(abs(x) > .49) & (abs(x) < .514)] *= A([.14,.19,.25])
kit[helmet] *= A([0.12, 0.19, 0.245])
kit[helmet & (abs(x) < 0.023)] *= A([13, 3, 0.5])
subset(~panel, uv, kit)
racing = np.full(points.shape, 1.02)
racing[(y<1.07) | (abs(x)>.26)] *= A([.13,.17,.28])
racing[(y>1.388) & (y<1.444)] *= A([.13,.17,.28])
subset(panel, uv, racing)
out.close()
