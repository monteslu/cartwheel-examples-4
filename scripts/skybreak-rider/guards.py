"""Soft sleeves and moulded shells on the rider's articulated limbs."""
import numpy as np


def guards(joints, transforms):
    positions, normals, colors, faces = [], [], [], []

    def joint(name):
        r, p = transforms[name + side]
        return r @ joints[name + side] + p

    def sleeve(start, end, front, rings, upper=None):
        axis = (end - start) / np.linalg.norm(end - start)
        if upper is not None:
            incoming = (start - upper) / np.linalg.norm(start - upper)
            front = incoming - axis
        right = np.cross(axis, front)
        right /= np.linalg.norm(right)

        angles = np.linspace(0, 2 * np.pi, 20, endpoint=False)

        # Fold each hem inward to meet the limb. A bare open tube shows
        # the inside of the pad from the camera above the saddle.
        rings = [(rings[0][0] - .003, rings[0][1] * .56, 0, .013), *rings,
                 (rings[-1][0] + .003, rings[-1][1] * .58, 0, .014)]
        for i, (distance, radius, pad, shade) in enumerate(rings):
            # Rotate the upper cuff with the upper limb. Across the bend,
            # the shell faces the bisector of the two adjacent bones.
            along = axis
            center = start + axis * distance
            if upper is not None:
                t = np.clip(.5 - distance / .105, 0, 1)
                along = axis + t * (incoming - axis)
                along /= np.linalg.norm(along)
                center = start + (incoming if distance < 0 else axis) * distance
            forward = np.cross(right, along)
            radial = np.outer(np.cos(angles), forward) + np.outer(np.sin(angles), right)
            first = len(positions)
            cap = np.clip(1.45 * np.cos(angles), 0, 1)
            rim = radius + cap * pad
            vertices = center + radial * rim[:, None]
            tangent = np.roll(vertices, -1, 0) - np.roll(vertices, 1, 0)
            a, b = rings[max(0, i - 1)], rings[min(len(rings) - 1, i + 1)]
            rise = (b[1] - a[1] + cap * (b[2] - a[2])) / (b[0] - a[0])
            normal = np.cross(tangent, along + radial * rise[:, None])
            normals.extend(normal / np.linalg.norm(normal, axis=1)[:, None])
            positions.extend(vertices)
            for k in range(len(angles)):
                tint = np.array([.72, .86, 1.0]) * shade
                if pad > 0:
                    tint *= 1 + cap[k] * .46
                if upper is not None and i == 6 and k in (4, 5, 6, 14, 15, 16):
                    tint = [.82, .26, .045]
                colors.append(tint)
                if i:
                    left, right_index = first + k, first + (k + 1) % len(angles)
                    faces.extend([left - 20, right_index - 20, left, left, right_index - 20, right_index])

    for side in ("_L", "_R"):
        knee, ankle = joint("calf"), joint("foot")
        # Ribbed sock cuffs, fabric sleeve, lower strap and hard knee cup.
        sleeve(ankle, knee, [0, 0, 1], [
            (.013,.043,0,.024), (.061,.048,0,.047), (.111,.052,0,.055),
            (.127,.053,0,.033), (.131,.055,0,.36), (.136,.055,0,.36),
            (.14,.054,0,.048), (.155,.056,0,.061), (.158,.051,0,.026)])
        sleeve(knee, ankle, [0, 0, 1], [
            (-.086,.079,.003,.031), (-.079,.08,.002,.072), (-.069,.078,.002,.045), (-.024,.073,.012,.07), (.016,.075,.024,.108),
            (.04,.073,.021,.083), (.068,.071,.018,.058), (.081,.068,.012,.047),
            (.089,.067,.004,.022), (.123,.065,.003,.039), (.129,.068,0,.08),
            (.148,.067,0,.047), (.152,.065,0,.019)], joint("thigh"))
        elbow, wrist = joint("forearm"), joint("hand")
        sleeve(elbow, wrist, [0, 0, -1], [
            (-.085,.052,.002,.023), (-.078,.054,.002,.073), (-.069,.054,.002,.04), (-.015,.057,.01,.054), (.009,.056,.014,.108),
            (.025,.055,.011,.069), (.054,.054,.008,.052), (.07,.052,.001,.03),
            (.077,.054,0,.062), (.092,.052,0,.056), (.095,.05,0,.023)], joint("upperarm"))
    return tuple(map(np.asarray, (positions, normals, faces, colors)))
