"""Bake the CC0 skater to a race stance, speed tuck, carve, slide and push.

Pass the path to the unpacked cyclist.json and the output skate.bin. The
bind coordinates match the right-handed model. Forward changes sign only
when writing the cart's vertices. Lengths are in metres throughout.
"""
from pathlib import Path
import json
import struct
import sys
import numpy as np
from numpy import array as A, cos, sin, pi
from numpy.linalg import norm

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent / "skybreak-rider"))
from guards import guards
from occlusion import visibility

model = json.loads(Path(sys.argv[1]).read_text())
mesh = model["meshes"][0]
mat = lambda v: A(v).reshape(4, 4).T
bind = mat(model["joints"]["hips"]) @ mat(model["ib"][0])
scale = 1.095
point = (A(mesh["POSITION"]) @ bind[:3, :3].T + bind[:3, 3]) * scale
normal0 = A(mesh["NORMAL"])
joints = {n: mat(v)[:3, 3] * scale for n, v in model["joints"].items()}
faces = A(mesh["idx"]).reshape(-1, 3)

# A fitted leather suit over the body, gathered into the waistband, elbows
# and knees. Leave space for the separate impact plates and gauntlets.
x, y, z = point.T.copy()
side = abs(x)
def unit(v):
    return v / np.maximum(1e-9, norm(v, axis=-1, keepdims=True))

wrist = np.full(len(point), -1.)
for suffix in ("_L", "_R"):
    hand = joints["hand" + suffix]
    arm = unit(hand - joints["forearm" + suffix])
    d = np.where(norm(point - hand, axis=1) < .285, (point - hand) @ arm, -2.)
    wrist = np.maximum(wrist,d)
    for a, b, diameter in [("calf","foot",.108),("forearm","hand",.073)]:
        u = point - joints[a + suffix]
        axis = unit(joints[b + suffix] - joints[a + suffix])
        r = u - np.outer(u @ axis, axis)
        taper = np.clip((diameter * 1.64 - norm(u,axis=1)) / (.7 * diameter), 0, 1)
        point -= r * (.152 * taper[:, None])
faces = faces[(wrist[faces].mean(1) < .006) & (y[faces].min(1) < 1.592)]
used, suit_faces = np.unique(faces.flatten(), return_inverse=True)
suit_faces = suit_faces.reshape(-1,3)
wrinkles = .6 * sin(79*y + 8*sin(x*9.3) + .7*sin(z*38)) + .4 * sin(144*y - 14*x + 31*z)
legs = np.clip((y-.14)*7,0,1) * np.clip((1.01-y)*12,0,1)
hips = np.clip((side-.016)*13,0,1) * (1-np.exp(-300*(y-.515)**2))
fabric = legs*hips + .58*np.clip((y-.91)*17,0,1)
point += normal0 * (fabric * (.012 + .0036*wrinkles))[:,None]

def pitch(a):
    return A([[1,0,0],[0,cos(a),-sin(a)],[0,sin(a),cos(a)]])

def roll(a):
    return A([[cos(a),sin(a),0],[-sin(a),cos(a),0],[0,0,1]])

def yaw(a):
    return A([[cos(a),0,sin(a)],[0,1,0],[-sin(a),0,cos(a)]])

def align(a,b):
    a,b=unit(a),unit(b)
    x,y,z=np.cross(a,b)
    k=A([[0,-z,y],[z,0,-x],[-y,x,0]])
    return np.eye(3)+k+k@k/(1+a@b)

# Small dimensions on the side towards the bend force the outside
# arm to counterbalance and keep both soles on the drop-through deck.
def skeleton(lean=0, slide=0, tuck=0, push=0, win=0):
    t = {}
    def put(name,pos,r):
        t[name] = (r,pos-r@joints[name])
    def at(parent,name):
        r,d=t[parent]
        return r@joints[name]+d

    side = slide or lean
    crush = abs(slide)
    pump = abs(lean)
    sink = (.13*pump + .179*tuck + .39*crush)*(1-win)
    hip = A([.018+.119*lean+.216*slide, .824-sink+.047*win, -.057-.085*tuck-.059*crush])
    if push:
        hip += A([-.082, -.023 if push!=3 else -.079, .126])
    put("hips",hip,yaw(-.83+.24*slide)@roll(.134*side)@pitch(.32))
    for n,parent,a,b,c in [
        ("spine","hips",.47, .92,1.12),
        ("spine1","spine",.62,1.24,1.36),
        ("chest","spine1",.69,1.419,1.48),
        ("neck","chest",.48,.91,.72),
        ("head","neck",.011,.023,.058),
    ]:
        tilt = a+(b-a)*tuck+(c-a)*crush+.139*pump-.374*win
        tilt = .01 if n=="head" and win else tilt
        # Shoulder roll brings the planted palm down to the road while
        # the head stays upright and looks along the exit of the turn.
        twist = -.36+.28*tuck+.815*slide+.172*crush+.188*lean
        angle = .33*lean+.52*slide+.084*crush
        if n=="head":
            twist,angle=.73*slide+.237*lean,.161*side
        put(n,at(parent,n),roll(angle)@yaw(twist)@pitch(tilt))

    gloves = []
    for sign, suffix in [(1,"_L"),(-1,"_R")]:
        def chain(names,a,b,h):
            first,mid,last = [n+suffix for n in names]
            l1 = norm(joints[mid]-joints[first])
            l2 = norm(joints[last]-joints[mid])
            v = b-a
            length = norm(v)
            assert abs(l1-l2)<length<l1+l2, (first,a,b,length,l1+l2)
            v /= length
            c=(l1*l1-l2*l2+length*length)/(2*length)
            k=a+v*c+unit(h-v*(h@v))*np.sqrt(l1*l1-c*c)
            put(first,a,align(joints[mid]-joints[first],k-a))
            put(mid,k,align(joints[last]-joints[mid],b-k))
            return k

        front = sign==1
        foot = A([.049 if front else .06,.192,.243 if front else -.306])
        shoe = yaw(-.52 if front else -1.36)
        if push and not front:
            foot = A([-.289, (.174,.084,.084,.267)[push-1], (.11,.297,-.13,-.343)[push-1]])
            shoe = yaw(-.16)@pitch((-.13,0,0,.28)[push-1])
        if (tuck or push) and front:
            shoe=yaw(-.19)
        chain(["thigh","calf","foot"],at("hips","thigh"+suffix),foot,
              A([-.28+.53*side,0,1]) if front else A([-.81+.5*side,.76*crush,.75+1.18*crush]))
        put("foot"+suffix,foot,shoe)
        t["toe"+suffix]=t["foot"+suffix]

        shoulder = "shoulder"+suffix
        t[shoulder]=t["chest"]
        root = at(shoulder,"upperarm"+suffix)
        hint = A([sign,-.33,-1])
        contact = slide==sign
        if contact:
            rise = root[1]-.064
            # The gloved palm uses a 24 mm replaceable nylon disc.
            reach = np.sqrt(max(.0004,.53**2 - rise**2))
            target = root+A([.73*sign*reach,-rise,-.683*reach])
            normal = A([0.,1.,0.])
            axis = unit(A([sign*.35,0.,-.74]))
            hint=A([sign,.32,-.52])
        elif crush:
            target = root+A([.492*sign, .18, -.15])
            axis = unit(A([sign*.66,.33,-.32]))
            normal = unit(A([.29*sign,.79,-.12]))
        elif tuck:
            target = root+A([-.084*sign,-.042,-.525])
            hint=A([sign,-.73,.13])
            axis=unit(A([-.53*sign,-.16,-.78]))
            normal=unit(A([.607*sign,.558,-.27]))
        elif win:
            target = root+A([sign*.34,.39,-.1])
            axis=unit(A([sign*.44,.71,-.2]))
            normal=unit(A([0.,.15,-.99]))
        else:
            sway = .087*(1 if push<=2 else -1)*push/4
            target=root+A([sign*(.386+.076*pump),-.259+.084*pump,sign*(.215+sway)])
            axis=unit(A([sign*.58,-.64,sign*.21]))
            normal=unit(A([sign*.74,.62,-.21]))
        elbow=chain(["upperarm","forearm","hand"],root,target,hint)
        put("hand"+suffix,target,t["forearm"+suffix][0])
        for finger in ("thumb","index","middle","ring","pinky"):
            for k in range(1,4):
                t[finger+"_0"+str(k)+suffix]=t["hand"+suffix]
        right=unit(np.cross(axis,normal))
        gloves.append((sign, target,axis,right,np.cross(right,axis),elbow))
    mats,offs=map(A,zip(*(t.get(n,t["head"]) for n in model["bones"])))
    rot=mats[A(mesh["JOINTS_0"])]
    weights=A(mesh["WEIGHTS_0"])
    r=np.einsum("nk,nkij->nij",weights,rot)
    p=np.einsum("nij,nj->ni",r,point) + np.einsum("nk,nkj->nj",weights,offs[A(mesh["JOINTS_0"])])
    n=unit(np.einsum("nij,nj->ni",r,normal0))
    # Calf weights in the source skin flex the heel with the knee.
    # Blend to a rigid shoe below the ankle to keep the sole planted.
    for sign, suffix in [(1,"_L"),(-1,"_R")]:
        shoe, offset = t["foot"+suffix]
        a = (np.clip((.153-y)/.061,0,1) * (sign*x>0))[:,None]
        p += a*(point@shoe.T + offset - p)
        n += a*(normal0@shoe.T - n)
    return t,p[used],unit(n[used]),gloves

STANCES = [{},{"tuck":1},{"lean":-1},{"lean":1},{"slide":-1},{"slide":1},
            {"push":1},{"push":2},{"push":3},{"push":4},{"win":1}]

# Each colour carries a material index in its fourth component. Materials
# 1 and 2 use the lacquer and mirrored visor, 3 uses the rider's livery.
coal = (.011,.016,.025,4)
trim = (.075,.086,.102,4)
red = (1.,.98,.92,3)
bone = (.818,.77,.659,1)
carbon = (.008,.014,.022,1)
amber = (.848,.364,.097,1)
glass = (.06,.13,.197,2)

class Parts:
    def __init__(self):
        self.points,self.normals,self.colors,self.indices = [],[],[],[]
        self.count=0

    def add(self,p,n,c,idx):
        self.points.append(p)
        self.normals.append(n)
        self.colors.append(c)
        self.indices.append(np.asarray(idx).reshape(-1,3)+self.count)
        self.count+=len(p)

    def rings(self,points,colors):
        # A sleeve, visor, finger and cuff are all swept profiles. Each
        # has its own end points so the same rows can follow every pose.
        rows,count,_=points.shape
        a=np.gradient(points,axis=1)
        b=np.gradient(points,axis=0)
        n=unit(np.cross(a,b))
        i=(np.arange(rows-1)[:,None]*count+np.arange(count-1)).ravel()
        idx=np.stack((i,i+1,i+count,i+1,i+1+count,i+count),axis=1)
        c=np.broadcast_to(A(colors).reshape(-1,1,4),(rows,count,4))
        self.add(points.reshape(-1,3),n.reshape(-1,3),c.reshape(-1,4),idx)

    def sleeve(self,base,axis,x,profile,steps=24):
        axis=unit(axis)
        x=unit(x-axis*(x@axis))
        y=np.cross(axis,x)
        theta = np.linspace(0,2*pi,steps+1)
        p=[base+axis*s+np.outer(cos(theta)*u,x)+np.outer(sin(theta)*v,y)
           for s,u,v,c in profile]
        self.rings(A(p),[c for s,u,v,c in profile])

def helmet(t,kit):
    r,offset=t["head"]
    # The aerodynamic shell has a long tail, a recessed lower opening,
    # two brass strips and a chamfered chin bar. Every row of the mould
    # follows the same asymmetric section around the head.
    center=A([0.,1.693,-.018])
    a=np.linspace(0,2*pi,81)
    def shell(theta,h,w,d,skew=0):
        z = cos(theta)
        v = np.stack((w*sin(theta), h+.022*(1-z)/2, d*z-skew*np.maximum(-z,0)**2),axis=-1)
        return (v+center)@r.T+offset
    profile=[
        (-.148,.032,.081,0,coal),(-.139,.081,.154,-.038,coal),
        (-.128,.094,.172,-.049,trim),(-.123,.098,.178,-.047,carbon),
        (-.114,.101,.18,-.041,amber),(-.111,.103,.181,-.039,bone),
        (-.081,.113,.175,-.02,bone),(-.074,.114,.172,-.01,carbon),
        (-.064,.115,.167,.001,carbon),(-.026,.118,.163,.025,carbon),
        (.004,.119,.159,.037,carbon),(.016,.119,.159,.039,red),
        (.023,.118,.158,.041,red),(.031,.118,.157,.043,carbon),
        (.036,.117,.157,.044,amber),(.04,.116,.156,.044,bone),
        (.064,.109,.149,.039,bone),(.088,.099,.136,.036,bone),
        (.105,.088,.124,.026,bone),(.121,.072,.108,.018,bone),
        (.133,.057,.084,.014,bone),(.142,.042,.066,.007,bone),
        (.149,.023,.037,.003,bone),(.152,.001,.001,0,bone)]
    kit.rings(A([shell(a,*row[:4]) for row in profile]),[row[-1] for row in profile])
    # Glossy face shield sweeps from temple to temple. It drops away
    # from a dark flexible gasket at each edge.
    for k,(h0,h1,w,d,extent,c) in enumerate([
            (-.078,.054,.12,.177,1.53,coal),(-.07,.044,.122,.18,1.482,glass)]):
        rows=[]
        b=np.linspace(-extent,extent,47)
        for f in np.linspace(0,1,12):
            height=h0+f*(h1-h0)+.016*(1-f)*np.exp(-34*b*b)
            rows.append(shell(b,height,w-.005*f*f,d-.016*f*f))
        kit.rings(A(rows),[c])
    for sign in (-1,1):
        # Circular visor hinge, recessed bolts and two rear exhausts.
        pin = r@(center+A([sign*.116,.012,.002]))+offset
        kit.sleeve(pin,r[:,0]*sign,r[:,2],[
            (-.003,.022,.022,carbon),(.005,.021,.021,trim),(.006,.019,.019,carbon),
            (.007,.01,.01,carbon),(.008,.009,.009,amber),(.009,.001,.001,trim)])
        for step in (.54,1.01):
            b=np.linspace(pi+sign*step-.13,pi+sign*step+.13,11)
            kit.rings(A([shell(b,h,w+.002,d+.002,e) for h,w,d,e,c in profile[16:20]]),[carbon])
        # Pinstripes converge towards the exhaust in plan view.
        for start,end,c in [(.0,.139,red),(.176,.226,carbon)]:
            rows=[]
            for h,w,d,e,_ in profile[15:]:
                b=np.linspace(pi+sign*start,pi+sign*end,10)
                b+=sign*.21*(.152-h)/.112
                rows.append(shell(b,h+.0015,w+.002,d+.002,e))
            kit.rings(A(rows)[:,::sign,:],[c])

def gauntlet(kit,hand):
    sign,palm,axis,right,normal,elbow=hand
    # Ribbed gauntlet, soft leather shell and four independent fingers.
    kit.sleeve(palm,palm-elbow,right,[
        (-.087,.041,.044,trim),(-.082,.044,.047,coal),(-.069,.043,.046,coal),
        (-.065,.043,.046,red),(-.061,.043,.046,red),(-.054,.042,.045,trim),
        (-.032,.04,.043,coal),(-.019,.038,.042,trim),(.007,.036,.037,coal)])
    kit.sleeve(palm,axis,right,[
        (-.028,.029,.027,coal),(.003,.038,.031,trim),(.023,.045,.032,coal),
        (.066,.048,.032,coal),(.084,.043,.028,trim),(.094,.034,.012,coal)])
    for k in range(4):
        length=(.073,.085,.078,.061)[k]
        p=palm+axis*.078+right*((k-1.5)*.021*sign)
        v=unit(axis+normal*.17+right*((k-1.5)*.038*sign))
        kit.sleeve(p,v,right,[(0,.011,.015,coal),(.012,.012,.016,trim),
            (.023,.012,.015,coal),(.48*length,.011,.013,coal),
            (.52*length,.011,.013,amber),(length-.007,.01,.012,coal),(length,.001,.001,trim)],12)
    kit.sleeve(palm-right*(sign*.033)+axis*.031,axis*.79-right*(sign*.59)+normal*.22,normal,
        [(0,.022,.019,coal),(.025,.017,.017,trim),(.064,.014,.015,coal),(.077,.001,.001,trim)],14)
    # The bottom of the nylon slider is 64 mm below the palm. Both
    # hand-down slides place that contact face on the road.
    kit.sleeve(palm+axis*.047,-normal,right,[
        (.018,.051,.049,coal),(.036,.053,.052,coal),(.039,.052,.052,trim),
        (.042,.049,.049,amber),(.045,.049,.049,bone),(.061,.048,.048,bone),
        (.064,.044,.044,bone),(.064,.001,.001,bone)],28)

def arrange(stance):
    kit=Parts()
    t,p,n,hands=skeleton(**stance)
    kit.add(p,n,np.tile([1.,1.,1.,0],(len(p),1)),suit_faces)
    p,n,idx,c=guards(joints,t)
    kit.add(p,n,np.column_stack((c,np.full(len(p),4))),idx)
    helmet(t,kit)
    for h in hands:
        gauntlet(kit,h)
    return tuple(np.concatenate(sequence) for sequence in (kit.points,kit.normals,kit.colors,kit.indices))

def bake(output):
    poses=[]
    occ=[]
    for i,stance in enumerate(STANCES):
        p,n,c,idx=arrange(stance)
        assert np.isfinite(p).all() and np.isfinite(n).all()
        assert abs(p).max() < 3.27 and p[:,1].min()>-.006, (stance,p[:,1].min())
        assert len(p)<60000 and idx.min()==0 and idx.max()<len(p)
        print("stance",i,len(p),len(idx),p.min(0).round(3),p.max(0).round(3),flush=True)
        if not i:
            layout=idx
            colors=c.copy()
        else:
            assert np.array_equal(layout,idx)
        if i<6:
            occ.append(visibility(p.astype("f"),n.astype("f"),idx.astype("i"),48))
        poses.append((p,n))
    colors[:,:3]*=(.172+.828*np.mean(occ,axis=0))[:,None]
    anchor=poses[0][0].copy()
    anchor[:len(used)]=point[used]
    stride=(len(p)*9+3)&~3
    with open(output,"wb") as f:
        f.write(struct.pack("<4sIII",b"FS02",len(p),idx.size,len(poses)))
        f.write(idx.astype("<u4").tobytes())
        f.write(anchor.astype("<f4").tobytes())
        colors[:,:3]=np.sqrt(np.clip(colors[:,:3],0,1))*255
        f.write(np.round(colors).astype("u1").tobytes())
        start=f.tell()
        for i,(p,n) in enumerate(poses):
            f.write(np.round(p*[10000,10000,-10000]).astype("<i2").tobytes())
            f.write(np.round(n*[127,127,-127]).astype("i1").tobytes())
            f.write(bytes(-f.tell()%4))
            assert f.tell()==start+(i+1)*stride

if __name__ == "__main__":
    bake(sys.argv[2])
