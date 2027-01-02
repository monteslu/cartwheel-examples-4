"""Bake short range ambient occlusion into the shared linear vertex colours."""
import sys
import struct
from pathlib import Path
import numpy as np
from embreex.mesh_construction import TriangleMesh
from embreex.rtcore_scene import EmbreeScene

# Bind positions in game space. Wheel geometry is relative to each axle.
front, rear, crank = (0, .372, -.799), (0, .372, .433), (0, .342, 0)
left, right = (.105, .342, .17), (-.105, .342, -.17)
offsets = [(0, 0, 0)] * 4 + [front, front, rear, rear, crank, left, left, right, right] + [(0, 0, 0)] * 2


def visibility(points, normals, faces, samples):
    scene = EmbreeScene()
    mesh = TriangleMesh(scene, points, faces)
    # A cosine-weighted disc lifted into each vertex's local hemisphere.
    tangent = np.cross(normals, np.where(abs(normals[:, :1]) > .8, [0, 1, 0], [1, 0, 0]))
    tangent /= np.maximum(1e-7, np.linalg.norm(tangent, axis=1, keepdims=True))
    bitangent = np.cross(normals, tangent)
    start = (points + normals * .0014).astype('f')
    blocked = np.zeros(len(points))
    for k in range(samples):
        r = (k + .5) / samples
        angle = k * 2.39996323
        side = tangent * np.cos(angle) + bitangent * np.sin(angle)
        direction = normals * np.sqrt(1 - r) + side * np.sqrt(r)
        distance = scene.run(start, direction.astype('f'), query='DISTANCE')
        blocked += np.maximum(0, 1 - distance / .185) ** 2
    return 1 - blocked / samples


def bake(source, output):
    data = bytearray(Path(source).read_bytes())
    cursor = 0
    groups = [[], []]
    for part, offset in enumerate(offsets):
        count, size, frames = struct.unpack_from('<III', data, cursor)
        cursor += 12
        faces = np.frombuffer(data, '<i4', size, cursor).reshape(-1, 3)
        cursor += 4 * size + 8 * count
        colors = np.frombuffer(data, 'u1', count * 3, cursor).reshape(-1, 3)
        cursor += (3 * count + 3) & ~3
        stride = (9 * count + 3) & ~3
        start = cursor
        cursor += frames * stride
        transforms = None
        if part == 13:
            # Move the shell with the head to get the shadow of the
            # peak and chin guard on the shoulders in every pose.
            assert frames == 1
            transforms = np.frombuffer(data, '<f4', 96 * 16, cursor).reshape(96, 4, 4)
            cursor += transforms.nbytes
            stride = 0
        groups[int(frames > 1 or part == 13)].append((offset, faces, colors, start, stride, transforms))

    # Keep the moving rider separate from the bike to avoid a permanent
    # leg shadow on the rotating chainset. Average six positions across
    # the three ground stances. The brief airborne fold uses the same
    # resting albedo to avoid darkening the chest while riding upright.
    for moving, parts in enumerate(groups):
        frames = [0, 12, 24, 36, 48, 60] if moving else [0]
        light = []
        for frame in frames:
            positions, normals, indices = [], [], []
            base = 0
            for offset, faces, colors, start, stride, transforms in parts:
                k = start + frame * stride
                n = len(colors)
                p = np.frombuffer(data, '<i2', 3 * n, k).reshape(-1, 3)
                normal = np.frombuffer(data, 'i1', 3 * n, k + 6 * n).reshape(-1, 3)
                pos = p * .0001 + offset
                direction = normal / 127.
                if transforms is not None:
                    transform = transforms[frame]
                    pos = pos @ transform[:3, :3] + transform[3, :3]
                    direction = direction @ transform[:3, :3]
                positions.append(pos)
                normals.append(direction)
                indices.append(faces + base)
                base += n
            light.append(visibility(np.vstack(positions).astype('f'), np.vstack(normals),
                                    np.vstack(indices), 32 if moving else 96))
        occlusion = np.mean(light, axis=0)
        start = 0
        for _, _, colors, _, _, _ in parts:
            stop = start + len(colors)
            gain = .24 + .82 * occlusion[start:stop, None]
            colors[:] = np.clip(np.round(colors * gain), 0, 255)
            start = stop
    Path(output).write_bytes(data)


if __name__ == '__main__':
    bake(*sys.argv[1:])
