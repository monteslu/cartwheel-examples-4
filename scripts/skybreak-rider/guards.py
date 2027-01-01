"""Bake stretch fabric, straps and raised cups around the articulated joints."""
import numpy as np


def guards(joints, transforms):
    positions, normals, colors, faces = [], [], [], []

    def joint(name):
        r, p = transforms[name + side]
        return r @ joints[name + side] + p

    def sleeve(start, end, front, rings, upper=None, elbow=False):
        axis = (end - start) / np.linalg.norm(end - start)
        if upper is not None:
            incoming = (start - upper) / np.linalg.norm(start - upper)
            front = incoming - axis
        right = np.cross(axis, front)
        right /= np.linalg.norm(right)
        # Only the front of the joint gets a hard impact plate. The
        # flexible textile behind it bunches into small transverse folds.
        count = 32
        a = np.arange(count) * (2 * np.pi / count)
        c, s = np.cos(a), np.sin(a)
        panel = np.clip((c + .28) * 1.47, 0, 1)
        cap = panel * panel * (3 - 2 * panel)
        buckle = np.clip((np.abs(s) - .85) * 10, 0, 1)
        rear = np.clip(-c, 0, 1)
        rings = [(rings[0][0] - .002, rings[0][1] * .50, 0, .009, 'seam'), *rings,
                 (rings[-1][0] + .002, rings[-1][1] * .59, 0, .010, 'seam')]
        rows = []
        for i, (distance, radius, pad, shade, kind) in enumerate(rings):
            along = axis
            center = start + axis * distance
            if upper is not None:
                t = np.clip(.5 - distance / (.123 if elbow else .142), 0, 1)
                along = axis + t * (incoming - axis)
                along /= np.linalg.norm(along)
                center = start + (incoming if distance < 0 else axis) * distance
            forward = np.cross(right, along)
            radial = np.outer(c, forward) + np.outer(s, right)
            # A bevel follows the edges and the ridge down the middle.
            rim = radius + cap * pad * (.91 + .09 * c)
            ink = np.array([.72, .84, 1.0])
            tint = np.tile(ink * shade, (count, 1))
            longitudinal = np.zeros(count)
            if kind == 'strap':
                rim += .0024 * buckle
                tint *= 1 + .47 * buckle[:, None]
                tint[np.abs(c) < .05] = [.33, .38, .43]
            elif kind == 'shell':
                # Two recessed vents to each side of the raised spine.
                vent = np.isin(np.arange(count), [2, 3, 29, 30]) & (i in (9, 10, 13, 14))
                rim -= vent * .0036
                rim += .0025 * cap * np.cos(a * 6)
                tint += np.outer(cap, [.03, .038, .046])
                tint[vent] *= .14
                tint[np.abs(c - .383) < .02] *= .25
            elif kind == 'tab':
                tint[buckle > .5] = [.89, .247, .025]
                rim += .0017 * buckle
            elif kind == 'stitch':
                tint[cap > .75] = [.47, .52, .55]
            elif kind == 'sock':
                rim += np.sin(a * 9) * .00065
                tint *= (1 + .24 * np.sin(a * 9))[:, None]
            if upper is not None:
                back = rear * np.exp(-(distance / .085) ** 2)
                rim += .003 * np.cos(i * 2.45 + .5 * s) * back
                longitudinal -= (.011 if elbow else .014) * cap * np.cos(a * 1.5) * np.sin(14 * distance)
                longitudinal += .002 * s
                tint *= (1 + back * .24 * np.sin(i * 2.34 + s))[:, None]
            vertices = center + radial * rim[:, None] + np.outer(longitudinal, along)
            rows.append(vertices)
            colors.extend(tint)
        for i, row in enumerate(rows):
            tangent = np.roll(row, -1, 0) - np.roll(row, 1, 0)
            along = rows[min(i + 1, len(rows) - 1)] - rows[max(i - 1, 0)]
            normal = np.cross(tangent, along)
            normals.extend(normal / np.linalg.norm(normal, axis=1)[:, None])
            first = len(positions)
            positions.extend(row)
            if i:
                for k in range(count):
                    x, y = first + k, first + (k + 1) % count
                    faces.extend((x - count, y - count, x, x, y - count, y))

    for side in ("_L", "_R"):
        knee, ankle = joint("calf"), joint("foot")
        sleeve(ankle, knee, [0, 0, 1], [
            (.011,.041,0,.021,'seam'), (.058,.046,0,.044,'sock'), (.094,.048,0,.055,'sock'),
            (.117,.051,0,.047,'sock'), (.128,.053,0,.054,'sock'), (.132,.054,0,.29,'sock'),
            (.135,.054,0,.29,'sock'), (.139,.053,0,.034,'sock'), (.148,.054,0,.037,'sock'),
            (.156,.055,0,.052,'sock'), (.159,.053,0,.024,'seam')])
        # The upper strap pulls the textile tight above the knee. The
        # impact plate and the shin panel have separate bevelled rims.
        sleeve(knee, ankle, [0, 0, 1], [
            (-.117,.074,0,.023,'seam'), (-.113,.077,0,.068,'strap'),
            (-.102,.077,0,.048,'strap'), (-.099,.076,0,.102,'tab'),
            (-.095,.074,0,.028,'strap'), (-.089,.073,0,.018,'seam'),
            (-.071,.072,.002,.043,'cloth'), (-.052,.071,.003,.016,'seam'),
            (-.044,.071,.012,.055,'shell'), (-.026,.070,.019,.069,'shell'),
            (-.019,.070,.021,.062,'shell'), (-.010,.071,.024,.076,'shell'),
            (.008,.070,.025,.069,'shell'), (.018,.068,.024,.078,'shell'),
            (.026,.068,.022,.066,'shell'), (.046,.067,.016,.049,'shell'),
            (.053,.065,.006,.018,'seam'), (.059,.065,.011,.058,'cloth'),
            (.068,.063,.012,.047,'cloth'), (.087,.062,.007,.063,'cloth'),
            (.093,.062,.004,.017,'seam'), (.119,.062,.003,.034,'cloth'),
            (.126,.064,.002,.072,'strap'), (.137,.063,.002,.047,'strap'),
            (.139,.063,0,.12,'stitch'), (.143,.061,0,.025,'seam'),
            (.157,.062,0,.036,'cloth'), (.161,.061,0,.017,'seam')], joint("thigh"))
        elbow, wrist = joint("forearm"), joint("hand")
        sleeve(elbow, wrist, [0, 0, -1], [
            (-.093,.047,0,.016,'seam'), (-.089,.049,0,.056,'strap'),
            (-.080,.049,0,.035,'strap'), (-.077,.049,0,.094,'tab'),
            (-.074,.048,0,.041,'strap'), (-.070,.046,0,.018,'seam'),
            (-.051,.046,.002,.031,'cloth'), (-.038,.045,.002,.015,'seam'),
            (-.033,.045,.008,.056,'shell'), (-.027,.046,.011,.049,'shell'),
            (-.019,.046,.014,.057,'shell'), (-.013,.046,.016,.064,'shell'),
            (-.002,.047,.017,.077,'shell'), (.009,.046,.015,.069,'shell'),
            (.017,.046,.013,.054,'shell'), (.029,.046,.010,.035,'shell'),
            (.033,.045,.004,.014,'seam'), (.042,.046,.003,.042,'cloth'),
            (.055,.046,.005,.037,'cloth'), (.062,.045,.002,.012,'seam'),
            (.077,.046,0,.038,'cloth'), (.080,.047,0,.081,'strap'),
            (.092,.047,0,.044,'strap'), (.095,.046,0,.103,'stitch'),
            (.098,.044,0,.026,'seam'), (.108,.044,0,.043,'cloth'),
            (.113,.042,0,.019,'seam')], joint("upperarm"), elbow=True)
    return tuple(map(np.asarray, (positions, normals, faces, colors)))
