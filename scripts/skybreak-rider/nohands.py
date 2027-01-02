"""Bake the release, reach and return shared by both Skybreak cameras.

The gloves are the same meshes used for braking. The jersey and pads
come from the arm solution in pose.py. Store offsets only where a joint
actually moves. The crank, legs, frame and hydraulic hoses stay live.
"""
import struct
from pathlib import Path
import numpy as np
import cockpit as bars

STEPS = 12

def ease(t):
    u = np.clip(t, 0., 1.)
    return u * u * (3. - 2. * u)


def pose_at(t):
    uncurl = ease(t / .31)
    lift = ease((t - .095) / .335)
    reach = ease((t - .284) / .716)
    # Draw the wrist up and slightly back before opening the arms.
    # Keep the inside of the hand clear of the brake reservoir.
    offset = np.array([.029 * lift + .344 * reach,
                       .158 * lift + .293 * reach,
                       .058 * lift + .165 * reach])
    return uncurl, lift, reach, offset


def finger_arc(p, n, index, curl):
    # Preserve the length of each finger as it comes off a 25 mm
    # radius of curvature around the grip.
    z0 = 25 + index * 3
    y, z = p[:, 1] - 22.5, z0 - p[:, 2]
    theta = np.arctan2(z, y)
    theta = np.where(theta < -1.4, theta + 2 * np.pi, theta)
    pivot = -.21
    radius = 24.6 + index * .4
    scale = 1 - .807 * curl
    angle = pivot + scale * (theta - pivot)
    r0 = radius / scale
    r = np.hypot(y, z) - radius + r0
    p[:, 1] = 22.5 + r * np.cos(angle) + (radius - r0) * np.cos(pivot)
    p[:, 2] = z0 - r * np.sin(angle) - (radius - r0) * np.sin(pivot)
    p[:, 0] += (index - .3) * curl * np.maximum(0., theta - pivot) * 2.22
    c, s = np.cos(theta - angle), np.sin(theta - angle)
    y, z = n[:, 1].copy(), n[:, 2].copy()
    n[:, 1], n[:, 2] = c * y - s * z, s * y + c * z


def yaw(t):
    c, s = np.cos(t), np.sin(t)
    return np.array([[c, 0., -s], [0., 1., 0.], [s, 0., c]])


def rotate(p, normal, pivot, mat):
    p[:] = (p - pivot) @ mat.T + pivot
    normal[:] = normal @ mat.T


def release(points, normals, bounds, side, t, close):
    # Work in a right-hand coordinate system on both grips. Each
    # joint drives its guard, fabric, piping and stitches together.
    p, n = points.copy(), normals.copy()
    p[:, 0] *= side
    n[:, 0] *= side
    curl, lift, reach, offset = pose_at(t)
    for i in range(3):
        sl = slice(bounds[i], bounds[i + 1 if i < 2 else "index"])
        finger_arc(p[sl], n[sl], i, curl)
    thumb = slice(bounds["thumb"], bounds[0])
    rotate(p[thumb], n[thumb], [318, 14, 66], yaw(-.804 * curl))
    index = slice(bounds["index"], bounds["panels"])
    # Release the crook over the blade a joint at a time.
    q, a = p[index], n[index]
    d = ease((17. - q[:, 2]) / 55.)
    q[:, 0] -= curl * d * 5.8
    for j, k, u, amount in [(-14, 42, d, .33), (-46, 35, ease((-q[:, 2]-34.)/20.), 1.22)]:
        ang = curl * amount * u
        c, s = np.cos(ang), np.sin(ang)
        y, z = q[:, 1] - k, q[:, 2] - j
        q[:, 1], q[:, 2] = k + c * y - s * z, j + s * y + c * z
        y, z = a[:, 1].copy(), a[:, 2].copy()
        a[:, 1], a[:, 2] = c * y - s * z, s * y + c * z
    # Fingers point along the arms at extension, palm down.
    yaw_angle = 1.31 * reach + .096 * lift
    pitch = .208 * lift - .095 * reach
    c, s = np.cos(pitch), np.sin(pitch)
    turn = yaw(yaw_angle) @ np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
    wrist = np.array([334., 8., 95.])
    rotate(p, n, wrist, turn)
    if close:
        # The helmet lens has its own forearms. Keep the elbow low
        # through the lift, and roll the cuff about the wrist.
        sl = slice(bounds["sleeve"], None)
        weight = ease((points[sl, 2] - 107.) / 137.)[:, None]
        sleeve = points[sl] * [side, 1, 1]
        normal = normals[sl] * [side, 1, 1]
        rotate(sleeve, normal, wrist, yaw(-.41 * reach))
        sleeve[:, 1] -= 98 * lift + 106 * reach
        p[sl] += (sleeve - p[sl]) * weight
        n[sl] += (normal - n[sl]) * weight
        n[sl] = bars.unit(n[sl])
    p += 1000. * offset
    p[:, 0] *= side
    n[:, 0] *= side
    return p, n

def gloves(close):
    bars.external = not close
    bars.count = 0
    for a in (bars.verts, bars.normals, bars.finish, bars.travel, bars.indices):
        a.clear()
    # The two cockpit meshes have different detail. Record both sets
    # of vertex indices while the original part generators run.
    bars.stem()
    parts = []
    for sign in (-1, 1):
        bars.side = sign
        bars.bar()
        bars.hydraulic()
        ids = {}
        first = bars.count
        bars.glove(ids)
        parts.append((slice(first, bars.count), {k: v - first for k, v in ids.items()}, sign))
    return np.vstack(bars.verts), np.vstack(bars.normals), parts


def hands(mesh, close, t):
    points, normal, parts = mesh
    joints = [release(points[q], normal[q], data, sign, t, close) for q, data, sign in parts]
    p, n = [np.vstack(a) for a in zip(*joints)]
    p *= .001
    if not close:
        p += [0., 1.026, -.502]
    return p, n


def differences(values, signed):
    # Much of the glove follows the same motion. Store the difference
    # in displacement between adjacent vertices, one byte plane per
    # component. Keep full precision through the ZIP and Git compressors.
    v = np.rint(values).astype(np.int32)
    v[1:] -= v[:-1]
    v[:, 1:] -= v[:, :-1]
    v = v.astype(signed).astype(np.int32)
    return ((v << 1) ^ (v >> 31)).transpose(0, 2, 1)


def write(out, index, poses, absolute):
    points, normals = map(np.array, zip(*poses))
    if not absolute:
        points -= points[0]
        normals -= normals[0]
        use = (np.abs(points).max(axis=(0, 2)) > .00005) | (np.abs(normals).max(axis=(0, 2)) > .0078)
        index = index[use]
        points, normals = points[:, use], normals[:, use]
    assert len(index) and 0 <= index.min() <= index.max() < 65535
    assert np.all(np.diff(index.astype(int)) > 0)
    assert np.isfinite(points).all() and np.max(abs(points)) < 3.2767
    assert np.isfinite(normals).all() and np.max(abs(normals)) <= (1.001 if absolute else 2.001)
    print("reaching", len(index), "vertices", "direct" if absolute else "offset")
    out.write(struct.pack("<I", len(index)))
    index.astype("<u2").tofile(out)
    out.write(bytes(-out.tell() % 4))
    dp = differences(points * 10000., np.int16)
    dn = differences(normals * (127 if absolute else 63), np.int8)
    for p, n in zip(dp, dn):
        p.astype("u1").tofile(out)
        (p >> 8).astype("u1").tofile(out)
        n.astype("u1").tofile(out)
        out.write(bytes(-out.tell() % 4))


def bar_vertices():
    with open("ride.bin", "rb") as inp:
        for i in range(4):
            total, count, frames = struct.unpack("<3I", inp.read(12))
            if i == 3:
                inp.seek(4 * count, 1)
                uv = np.fromfile(inp, "<f4", 2 * total).reshape(-1, 2)
                mask = np.nonzero(uv[:, 1] == -1)[0]
                inp.seek((3 * total + 3) & ~3, 1)
                p = np.fromfile(inp, "<i2", 3 * total).reshape(-1, 3) / 10000.
                return mask, p[mask]
            inp.seek(4 * count + 8 * total + ((3 * total + 3) & ~3) + frames * ((9 * total + 3) & ~3), 1)


def bake(pose, protection, body, jersey):
    pilot = gloves(True)
    remote = gloves(False)
    palm_indices, bar_points = bar_vertices()
    assert np.max(abs(hands(remote, False, 0)[0] - bar_points)) < .000051
    coat, suit, armour = [], [], []
    outside, close = [], []
    for t in np.linspace(0, 1, STEPS + 1):
        _, lift, reach, delta = pose_at(t)

        def release_arm(side, wrist, pole):
            goal = wrist + delta * [side, 1, -1]
            elbow = pole + np.array([-.56 * side * reach, -.38 * lift - .24 * reach, -.20 * lift])
            return goal, elbow

        p, n = pose(0, 1, release=release_arm)
        p, n = p * [1, 1, -1], n * [1, 1, -1]
        suit.append((p[body], n[body]))
        coat.append((p[jersey], n[jersey]))
        pads, faces = protection[-1][:2]
        armour.append((pads * [1, 1, -1], faces * [1, 1, -1]))
        outside.append(hands(remote, False, t))
        close.append(hands(pilot, True, t))
    with open("nohands.bin", "wb") as out:
        out.write(struct.pack("<4sI", b"GRP1", STEPS))
        for data in (suit, coat, armour):
            write(out, np.arange(len(data[0][0])), data, False)
        write(out, palm_indices, outside, True)
        helmet = np.concatenate([np.arange(region.start, region.stop) for region, _, _ in pilot[2]])
        write(out, helmet, close, True)
    print("nohands.bin", Path("nohands.bin").stat().st_size)
