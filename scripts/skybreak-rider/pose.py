"""Fit the CC0 cyclist to the bike, then bake one full crank revolution."""
import json
import sys
import numpy as np
from PIL import Image
from numpy import array as A, cos, sin, pi
from numpy.linalg import norm
from guards import guards
from cockpit import riding_position
from shell import helmet as build_helmet

g = json.load(open("cyclist.json"))
b = json.load(open("mtb.json"))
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
# The actual handlebar mesh carries the gloves, knuckle guards and curled
# fingers. Keep the end of the arm inside the elbow pad. The stretch
# panels from there down to the gloves are part of the articulated kit.
wrist_depth = np.full(len(points), -2.)
for side in ("_L", "_R"):
    wrist = j["hand" + side]
    arm = wrist - j["forearm" + side]
    arm /= norm(arm)
    d = np.where(norm(points - wrist, axis=1) < .285, (points - wrist) @ arm, -2.)
    wrist_depth = np.maximum(wrist_depth, d)
faces = faces[wrist_depth[faces].mean(1) < -.188]
panel = shirt[faces].sum(1) >= 2
# Extra space at the waist and shoulders for loose downhill kit.
cloth = shirt[:, None] * np.clip((y[:, None] - 0.96) * 13, 0, 1)
points += normals * cloth * (0.008 + 0.003 * np.cos(86 * y[:, None] + 13 * x[:, None]))
# Cut looser trail shorts over the original close-fitting bib. Use
# the rest positions for the cut so the panels stay sewn together as
# the legs rotate through the pedal stroke. The outer seam is a narrow
# panel, the inside thigh stays close to the saddle.
shorts = ((y > .615) & (y < .989) & (abs(x) < .23) & (col.max(1) < 52))
thigh_u = np.arctan2(z + .004, abs(x) - .098)
thigh_v = .924 - y
wave = 99 * thigh_v + 2.9 * np.sin(thigh_u * 2 + np.sign(x)) - .52 * np.cos(48 * thigh_v)
crease = .74 * np.sin(wave) + .26 * np.sin(1.61 * wave + 1.9 * thigh_u)
room = shorts * np.clip((.955 - y) / .078, 0, 1) * np.clip((abs(x) - .011) / .076, 0, 1)
seam = np.exp(-((thigh_u + .26 + .77 * thigh_v) / .085) ** 2)
points += normals * (room * (.0123 + .0058 * np.sin(7 * thigh_v) + .0052 * crease - .0031 * seam))[:, None]
tilt = .46 * (.74 * np.cos(wave) + .42 * np.cos(1.61 * wave + 1.9 * thigh_u))
normals[:, 1] += room * tilt
normals[shorts] /= norm(normals[shorts], axis=1, keepdims=True)

# Compress the soft tissue inside the fitted cuffs so the skin cannot
# poke through when the elbow bends or the knee armour crosses the calf.
for side in ("_L", "_R"):
    for upper, hinge, lower, reach in [
        ("upperarm", "forearm", "hand", .093),
        ("thigh", "calf", "foot", .151),
    ]:
        pivot = j[hinge + side]
        delta = points - pivot
        proximal, distal = j[upper + side] - pivot, j[lower + side] - pivot
        proximal, distal = proximal / norm(proximal), distal / norm(distal)
        axial = np.where((delta @ proximal > delta @ distal)[:, None], proximal, distal)
        depth = np.sum(delta * axial, axis=1)
        radial = delta - axial * depth[:, None]
        span = np.where(delta @ proximal > delta @ distal, .061, reach)
        taper = np.clip(1 + (span - depth) / .033, 0, 1)
        taper[norm(radial, axis=1) > .098] = 0
        points -= radial * (.31 * taper[:, None])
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
    assert abs(l1 - l2) <= d <= l1 + l2, "Grip or pedal beyond joint reach"
    v /= d
    c = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
    return a + v * c + unit(h - v * (h @ v)) * np.sqrt(max(0, l1 * l1 - c * c))


head_poses = []
guard_poses = []


def pose(t, brace, manual=0, curl=0, release=None):
    T = {}

    def put(name, loc, r):
        T[name] = (r, loc - r @ j[name])

    def at(n, q):
        return T[n][0] @ j[q] + T[n][1]

    # Drop behind the saddle on the rear wheel. The hands remain
    # constrained to the grips, and the neck compensates for pitch.
    # Multiple flips use a separate fold. Keep the hips above the seat
    # and bring the chest down between wide elbows, eyes on the exit.
    hips = A([.005 * sin(t), 1.145 + 0.008 * cos(2 * t) - .019 * brace - .105 * manual - .008 * curl,
              -0.144 - 0.073 * brace - 0.180 * manual - 0.004 * curl])
    put("hips", hips, rx(0.38 + 0.15 * manual + 0.18 * curl))
    for n, p, a in [
        ("spine", "hips", 0.84 + 0.12 * brace + 0.26 * curl),
        ("spine1", "spine", 1.04 + 0.1 * brace + 0.28 * curl),
        ("chest", "spine1", 1.08 + 0.09 * brace + 0.25 * curl),
        ("neck", "chest", 0.73 + 0.23 * manual + 0.06 * curl),
        ("head", "neck", 0.17 - 0.14 * brace + 0.48 * manual - 0.18 * curl),
    ]:
        put(n, at(p, n), rx(a))
    for sign, side in [(1, "_L"), (-1, "_R")]:

        def chain(names, a, b, h):
            f, k, end = [n + side for n in names]
            mid = bend(a, b, A(h), norm(j[k] - j[f]), norm(j[end] - j[k]))
            put(f, a, align(j[k] - j[f], mid - a))
            put(k, mid, align(j[end] - j[k], b - mid))
            # Verify the animated endpoints, even with a high knee and
            # the elbows drawn back at the centre of a triple.
            assert norm(at(f, k) - mid) < 1e-6
            assert norm(at(k, end) - b) < 1e-6

        f = "foot" + side
        # Pedal axle lies just behind the ball of the foot.
        foot = A(
            [0.159 * sign, 0.44 + sign * 0.17 * sin(t), -0.09 - sign * 0.17 * cos(t)]
        )
        # Set the femurs over the pedals. Knees track outside the
        # flare of the saddle without changing the lengths of the bones.
        chain(
            ["thigh", "calf", "foot"],
            at("hips", "thigh" + side) + A([sign * .019, .003, 0]),
            foot,
            [sign * (.355 + .14 * brace + 0.06 * curl), 0, 1],
        )
        put(f, foot, rx(0.12 * sin(t) * sign))
        T["toe" + side] = T[f]
        shoulder = "shoulder" + side
        T[shoulder] = T["chest"]
        wrist = A([sign * .334, 1.034, .407])
        pole = [sign * (0.92 + 0.16 * brace - 0.15 * curl),
                -0.37 + 0.35 * brace - 0.165 * curl, -0.48 - 0.475 * curl]
        if release is not None:
            wrist, pole = release(sign, wrist, A(pole))
        chain(["upperarm", "forearm", "hand"], at(shoulder, "upperarm" + side), wrist, pole)
        if curl:
            # Leave space for the hard shells on both joints.
            assert norm(at("forearm" + side, "forearm" + side)
                        - at("calf" + side, "calf" + side)) > .171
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
    # The inner fabric compresses against the high point of the saddle.
    # Use a continuous displacement across the seam and transform each
    # normal by the inverse transpose of that displacement's Jacobian.
    dx, dy, dz = P.T
    contact = np.exp(-((dx / .108)**2 + ((dy - .872) / .102)**2
                       + ((dz + .164) / .122)**4))
    press = .032 * contact
    gradient = np.stack((-2 * dx / .108**2, -2 * (dy - .872) / .102**2,
                         -4 * (dz + .164)**3 / .122**4), axis=1) * press[:, None]
    N -= gradient * (N[:, 1] / (1 + gradient[:, 1]))[:, None]
    P[:, 1] += press
    side = np.tanh(dx / .036)
    pad = .024 * np.exp(-((dx / .114)**2 + ((dy - .858) / .109)**2
                          + ((dz + .178) / .136)**4))
    slope = np.stack(((1 - side * side) / .036 - 2 * dx * side / .114**2,
                      -2 * (dy - .858) * side / .109**2,
                      -4 * (dz + .178)**3 * side / .136**4), axis=1) * pad[:, None]
    N -= slope * (N[:, 0] / (1 + slope[:, 0]))[:, None]
    P[:, 0] += side * pad
    N /= np.maximum(1e-6, norm(N, axis=1)[:, None])

    # The source jaw shares weights with the throat. Keep it seated
    # inside the rigid chin bar even when the neck is fully extended.
    face = np.clip((points[:, 1] - 1.56) / .044, 0, 1) * np.clip((points[:, 2] + .044) / .064, 0, 1)
    face *= np.clip((.135 - np.abs(points[:, 0])) / .04, 0, 1)
    head_r, head_o = T["head"]
    P += face[:, None] * (points @ head_r.T + head_o - P)
    N += face[:, None] * (normals @ head_r.T - N)
    # Preserve the clearance under the socks after skinning. Near the
    # ankle the foot has a different rotation from the lower leg.
    for side in ("_L", "_R"):
        ankle = at("foot" + side, "foot" + side)
        knee = at("calf" + side, "calf" + side)
        axis = unit(knee - ankle)
        h = (P - ankle) @ axis
        radial = P - ankle - h[:, None] * axis
        radius = norm(radial, axis=1)
        band = ((h >= .012) & (h <= .159) & (radius < .096)
                & (points[:, 1] >= .088) & (points[:, 1] <= .26))
        limit = .038 + h * .076
        pressure = np.clip((radius - limit) / np.maximum(.001, radius), 0, 1)
        P[band] -= pressure[band, None] * radial[band]
        assert (norm((P - ankle - h[:, None] * axis)[band], axis=1) <= limit[band] + 1e-6).all()
    guard_poses.append(guards(j, T))
    head_poses.append(T["head"])
    return P, N


out = open("ride.bin", "wb")


def save(P, N, uv, idx, base):
    def write(q, t):
        out.write(A(q, dtype=t).tobytes())

    assert len(uv) <= 75000 and np.max(idx) < len(uv) and len(idx) % 3 == 0
    assert np.max(np.abs(P)) < 3.2767 and np.all(np.isfinite(N))
    assert base.shape == (len(uv), 3)
    write([len(uv), len(idx), len(P)], "<u4")
    write(idx, "<u4")
    write(uv, "<f4")
    # Albedo is shared by every pose. Keep the normals in the same
    # handedness as the positions so the sun stays fixed through a spin.
    write(np.clip(base * 156, 0, 255), "u1")
    out.write(bytes(-out.tell() % 4))
    for p, n in zip(P, N, strict=True):
        write(np.round(p * [10000, 10000, -10000]), "<i2")
        write(np.round(np.clip(n, -1, 1) * [127, 127, -127]), "i1")
        out.write(bytes(-out.tell() % 4))


# Each stance uses the same sample times and contact positions.
P, N = zip(*(pose(t * pi / 12, *stance)
             for stance in [(0, 0), (1, 0), (1, 1), (1, 0, 1)]
             for t in range(24)))
print(np.min(P, axis=(0, 1)), np.max(P, axis=(0, 1)))


# Interpolate internal head and neck influences independently of stance.
# A screen-space height cutoff makes the chin turn away from the guard
# when the rider crouches. Keep the skin weights from the source rig.
head_bones = np.array([name in ("head","jaw","eye_L","eye_R") for name in g["bones"]])
head_weight = (head_bones[A(m["JOINTS_0"])] * A(m["WEIGHTS_0"])).sum(axis=1)
jaw = np.clip((y - 1.56)/.044,0,1) * np.clip((z+.044)/.064,0,1) * np.clip((.135-abs(x))/.04,0,1)
head_weight = np.maximum(head_weight, jaw)
turn_masks = []

def subset(mask, coords, light):
    keys, indices = np.unique(faces[mask].flatten(), return_inverse=True)
    turn_masks.append(np.rint(255*np.clip(head_weight[keys],0,1)).astype("u1"))
    save(A(P)[:, keys], A(N)[:, keys], coords[keys], indices, light[keys])


kit = np.full(points.shape, 1.12)
# Light from the sky, lower fill on the inside of each thigh.
kit[(y < 0.94) & (y > 0.25)] *= 0.84
helmet = (y > 1.691) & (col.min(1) > 98)
kit[abs(x) > .544] *= A([.065,.13,.17])
kit[(abs(x) > .49) & (abs(x) < .514)] *= A([.14,.19,.25])
# Charcoal trail shoes with a warm heel panel and a dusty sole.
kit[y < .125] *= A([.22, .34, .4])
kit[y < .032] *= A([1.6, 1.2, .88])
kit[helmet] *= A([0.12, 0.19, 0.245])
kit[helmet & (abs(x) < 0.023)] *= A([13, 3, 0.5])
# The source shorts are nearly ink black. Give them their own fabric
# response, including a ripstop panel on the saddle side and a cuff.
gusset = .64 + .36 * np.clip(.5 + 3 * (thigh_u + .26 + .77 * thigh_v), 0, 1)
fabric = gusset * (.94 + .09 * crease) * (1 - .6 * seam)
fabric *= np.where(y < .681, .56, 1)
kit[shorts] = fabric[shorts, None] * A([.066, .089, .116])
# Send a separate coverage mask so the jersey, shoes and skin can
# keep their original texture coordinates all the way up to the hem.
cloth_mask = shorts[np.unique(faces[~panel].flatten())].astype("u1")
subset(~panel, uv, kit)
# A panel seam is a split in UVs, never a discontinuity inside a
# triangle. Unfold the chest and back separately, reversing X at the
# front so that the plate reads correctly from the finish camera.
tri = faces[panel]
centre = points[tri].mean(axis=1)
zones = (centre[:, 2] > -.006).astype(int)
for sign, side in [(1, "_L"), (-1, "_R")]:
    shoulder = j["upperarm" + side]
    elbow = j["forearm" + side]
    axis = unit(elbow - shoulder)
    sleeve = ((centre - shoulder) @ axis > .025) & (sign * centre[:, 0] > .174)
    zones[sleeve] = 2 if sign == 1 else 3
pairs, jersey_indices = np.unique(np.stack([tri, np.broadcast_to(zones[:, None], tri.shape)], axis=-1).reshape(-1, 2),
                                  axis=0, return_inverse=True)
keys, zone = pairs.T
cloth_uv = np.empty((len(keys), 2))
for i in range(4):
    use = zone == i
    sample = points[keys[use]]
    if i < 2:
        u = .5 + sample[:, 0] * (1 if i == 0 else -1) / .39
        v = (1.586 - sample[:, 1]) / .68
        if i == 1:
            # The shorter front plate sits high on the sternum and
            # leaves room for the side seams to wrap under the arms.
            u = .5 - sample[:, 0] / .309
            v = .432 + (1.39 - sample[:, 1]) / .418
            v = np.where(v > .78, .78 + .32 * (v - .78), v)
    else:
        side = "_L" if i == 2 else "_R"
        shoulder = j["upperarm" + side]
        axis = unit(j["forearm" + side] - shoulder)
        top = unit(np.cross(axis, [0., 0., 1.])) * (-1 if i == 2 else 1)
        edge = unit(np.cross(top, axis))
        # Run the piping parallel to the cuff and keep the seam under the arm.
        wrap = np.arctan2((sample - shoulder) @ edge, (sample - shoulder) @ top)
        u = .50 + .13 * wrap
        v = .654 + .172 * (sample - shoulder) @ axis / .256
    cloth_uv[use] = np.stack([u, v], axis=1)
turn_masks.append(np.rint(255 * head_weight[keys]).astype("u1"))
save(A(P)[:, keys], A(N)[:, keys], np.clip(cloth_uv, .005, .995), jersey_indices, np.full((len(keys), 3), 1.43))
for group in ["body", "wheel_F", "wheel_R", "cranks", "pedal_L", "pedal_R"]:
    for mapped in [True, False]:
        ps = []
        ns = []
        uv = []
        indices = []
        cols = []
        for mesh in b["meshes"]:
            name = mesh["name"]
            if (
                next(
                    (
                        n
                        for n in ["wheel_F", "wheel_R", "cranks", "pedal_L", "pedal_R"]
                        if name.startswith(n)
                    ),
                    "body",
                )
                != group
                or mapped != mesh["map"]
            ):
                continue
            mat = M(b["joints"][name])
            p = A(mesh["POSITION"]) @ mat[:3, :3].T + mat[:3, 3]
            n = A(mesh["NORMAL"]) @ np.linalg.inv(mat[:3, :3])
            n /= np.maximum(0.0001, norm(n, axis=1)[:, None])
            if name == "body":
                # Short-nose downhill saddle, rails set forward on the clamp.
                cushion = (p[:, 1] > 1.02) & (p[:, 2] < 0)
                x, y, z = p[cushion].T
                taper = np.clip((-z - .08) / .21, 0, 1)
                width = .764 + .164 * taper
                n[cushion, 0] /= width
                n[cushion, 2] = (n[cushion, 2] + n[cushion, 0] * x * (.164 / .21)
                                 * (taper > 0) * (taper < 1)) / .95
                n[cushion] /= norm(n[cushion], axis=1)[:, None]
                p[cushion] = np.stack((x * width, y - .179, z * .95 + .047), axis=1)
            if name == "fittings":
                # Compress the dropper down its axis into the seat tube.
                mount = (p[:, 1] > .98) & (p[:, 2] < 0)
                sleeve = (p[:, 1] > .9) & (p[:, 2] < 0) & ~mount
                p[mount] += [0, -.179, .046]
                p[sleeve] += [0, -.121, .031]
                p[sleeve, 0] *= .86

            if name.startswith("handlebar"):
                # Retain the steerer and the lower fork. Replace the stock
                # bar, brake levers and cable bends with the cockpit model.
                triangles = A(mesh["idx"]).reshape(-1, 3)
                if mesh["map"]:
                    # The stock hoses cross the top tube. Keep just the
                    # anodised compression adjusters on the crown.
                    centres = p[triangles].mean(axis=1)
                    keep = triangles[(centres[:, 1] > .874) & (centres[:, 1] < .902)
                                     & (abs(centres[:, 0]) < .07) & (centres[:, 2] > .54)]
                else:
                    keep = triangles[p[triangles, 1].max(1) < .986]
                if not len(keep):
                    continue
                use, remap = np.unique(keep.ravel(), return_inverse=True)
                indices.extend(remap.ravel() + len(uv))
                uv.extend(A(mesh.get("TEXCOORD_0", np.zeros((len(p), 2))))[use])
                ps.extend(p[use])
                ns.extend(n[use])
                cols.extend([mesh["col"][:3]] * len(use))
                continue
            if group != "body":
                p -= M(b["joints"][group])[:3, 3]
            indices.extend(A(mesh["idx"]) + len(uv))
            uv.extend(mesh.get("TEXCOORD_0", np.zeros((len(p), 2))))
            ps.extend(p)
            ns.extend(n)
            cols.extend([mesh["col"][:3]] * len(p))
        if group == "body" and not mapped:
            p, n, idx, colors, wrist_uv = riding_position()
            indices.extend(idx.ravel() + len(uv))
            uv.extend(wrist_uv)
            ps.extend(p)
            ns.extend(n)
            cols.extend(colors)
        if len(ps):
            save([A(ps)], [A(ns)], uv, indices, A(cols))
        print(group, mapped, len(ps))

shell, normal, idx, color, lens = build_helmet()
# A helmet is rigid. Store it once at the first pedal sample, then
# attach one transform per head pose. The rest of the suit still bends
# at every joint. Keep both in the same bind space for grain and mud.
bind, pivot = head_poses[0]
hat = shell @ bind.T + pivot
facets = normal @ bind.T
save([hat], [facets], lens, idx, color)
flip = np.diag([1., 1., -1., 1.])
for r, offset in head_poses:
    matrix = np.eye(4)
    matrix[:3, :3] = delta = r @ bind.T
    matrix[:3, 3] = offset - delta @ pivot
    assert np.allclose(delta.T @ delta, np.eye(3))
    assert np.allclose(hat @ delta.T + matrix[:3, 3], shell @ r.T + offset)
    assert np.allclose(facets @ delta.T, normal @ r.T)
    # Match the reflection used by save() and three.c column order.
    out.write((flip @ matrix @ flip).T.astype('<f4').tobytes())
pads, pad_normals, triangles, colors = zip(*guard_poses)
# Position interpolation depends on a single index and colour stream.
assert all(np.array_equal(frame, triangles[0]) for frame in triangles)
assert all(np.array_equal(frame, colors[0]) for frame in colors)
assert np.allclose(norm(pad_normals, axis=2), 1)
save(pads, pad_normals, np.zeros((len(pads[0]), 2)), triangles[0], colors[0])
for mask in turn_masks:
    out.write(mask.tobytes())
out.write(cloth_mask.tobytes())
out.close()
if "--hands" in sys.argv:
    from nohands import bake
    bake(pose, guard_poses, np.unique(faces[~panel].flatten()), keys)
