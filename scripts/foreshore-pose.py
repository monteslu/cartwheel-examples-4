"""Bake the CC0 skater to a race stance, speed tuck, carve, slide and push.

Pass the path to the unpacked cyclist.json and the output skate.bin. The
moving joint data is saved beside the poses as skate-joints.bin. The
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
faces = faces[(wrist[faces].mean(1) < .006) & (y[faces].min(1) < 1.592) & (y[faces].mean(1)>.157)]
used, suit_faces = np.unique(faces.flatten(), return_inverse=True)
suit_faces = suit_faces.reshape(-1,3)
def soft(value):
    f=np.clip(value,0,1)
    return f*f*(3-2*f)

# Tailor the suit in its bind pose. The large folds stop at the stress
# lines on the hip, calf and elbow. Each side bunches up differently.
def crease(d,w):
    return np.exp(-(d/w)**2)-.56*np.exp(-((d+w*1.24)/(w*.79))**2)

leg=soft((y-.14)*8) * soft((1.01-y)*12)
lower=leg*soft((side-.006)*15)
trunk=soft((y-.91)*21)*soft((1.57-y)*18)
fabric=.011*lower+.008*trunk
for level,skew,depth,size in [
    (.223,.12,.073,.0051),(.281,-.28,.12,.004),(.409,.17,-.24,.003),
    (.52,.49,-.43,.0046),(.642,-.17,.259,.0041),(.763,.432,-.14,.0043),
    (.834,.78,.29,.0052),(.879,-.38,-.23,.0047),(.926,.17,.27,.0041)]:
    d=y-level+skew*(side-.124)+z*depth+x*.088
    fabric+=size*crease(d,.011+size*1.45)*lower
for level,skew,slant,depth in [(1.033, .16,-.52,.0049),(1.067,-.17,.21,.0038),
                                (1.137,-.39,-.12,.004),(1.166,.24,.26,.003)]:
    waist=y-level+x*skew+z*slant
    fabric+=depth*crease(waist,.014)*trunk*soft((.17-side)*14)
for level,skew,width in [(.312,-.31,.012),(.358,.154,.009),(.423,-.68,.015),(.562,.23,.016)]:
    along=(side-.181)*.737+(1.504-y)*.699+z*skew
    fabric+=.0043*crease(along-level,width)*soft((side-.23)*16)
# Raised protector and shoulder foam spread the outline of the armour.
fabric+=.021*soft((-z-.026)*16)*np.exp(-((y-1.298)/.184)**4-(x/.088)**4)
fabric+=.0115*np.exp(-((side-.186)/.063)**2-((y-1.46)/.123)**2)
# Keep the rear of the jacket outside the waistband when the spine
# folds over. The extra ease gathers into the stretch panels at the side.
back=soft((-z-.019)*13)
side_panel=soft((side-.076)*16)
hem=y-.966+z*.16
fabric+=back*(.012*soft((y-.927)*21)*soft((1.189-y)*13)+.0062*crease(hem,.018))
fabric+=side_panel*.0037*crease(y-1.03-.154*x-.341*z,.012)
# Extra ease over the stretch leather. Form the thigh slider and the
# high turn-up at the back of the waist before bending the legs. The
# two seams pinch the foam where it is sewn to the trousers.
seat=soft((-z-.041)*22)
edge=y-.882-(side-.101)*.412-z*.146
pad=soft((side-.119)*21)*soft((y-.592)*14)*soft((.895-y)*17)
fabric+=.0136*pad-.0038*crease(y-.634+x*.11+z*.31,.009)*pad
fabric+=.004*seat*soft((y-.842)*18)*soft((1.032-y)*13)
fabric+=.0053*crease(edge,.011)*seat+.0049*crease(edge-.067,.013)*seat
fabric+=.0062*crease(y-1.026+z*.163,.015)*soft((.274-side)*14)
fabric+=.0042*crease(y-.381-.34*z+.17*x,.014)*lower
# Gather the sleeves above each elbow. Keep the leather underneath
# the hard caps and extend the glove cuff over the wrist binding.
fabric+=.0056*soft((side-.256)*19)*soft((.497-side)*15)
point+=normal0*fabric[:,None]
# A thick, single-piece saddle panel bridges the centre seam. Do not
# mould the seat of the trousers into the cleft between the thighs.
saddle=seat*soft((1.046-y)*16)*soft((y-.833)*14)
point[:,2]-=.041*saddle*soft((.074-side)*16)
point[:,0]*=1-.063*soft((1.081-y)*11)*soft((y-.741)*10)*soft((.283-side)*19)

# On the suit the dye channels carry actual skin weights and tailors'
# coordinates. A shirt seam must follow the upper arm into a slide
# without ever crossing the hips, even where both have the same width.
arm_bones=A([k.startswith(("upperarm","forearm","hand")) for k in model["bones"]])
sleeve_weight=(arm_bones[A(mesh["JOINTS_0"])]*A(mesh["WEIGHTS_0"])).sum(1)
shoulder=joints["upperarm_L"]
toward=unit(joints["forearm_L"]-shoulder)
axis=(np.column_stack((side,y,z))-shoulder)@toward
span=np.clip((axis+.094)/.724,0,1)
rib=soft((side-.083)*13)*soft((.18-side)*12)*soft((y-.89)*15)*soft((1.342-y)*11)
tailoring=np.column_stack((np.clip(sleeve_weight,0,1),span,rib,np.zeros(len(point))))[used]
assert len(tailoring)==len(used) and np.isfinite(tailoring).all()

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

def quaternion(m):
    # Pick the most reliable quaternion column, even through a half turn.
    a,b,c=m[0]
    d,e,f=m[1]
    g,h,i=m[2]
    q=A([[1+a+e+i,h-f,c-g,d-b],
         [h-f,1+a-e-i,b+d,c+g],
         [c-g,b+d,1-a+e-i,h+f],
         [d-b,c+g,h+f,1-a-e+i]])
    return unit(q[np.argmax(np.diag(q))])

def multiply(a,b):
    real=a[...,0:1]*b[...,0:1]-np.sum(a[...,1:]*b[...,1:],axis=-1,keepdims=True)
    imag=a[...,0:1]*b[...,1:]+b[...,0:1]*a[...,1:]+np.cross(a[...,1:],b[...,1:])
    return np.concatenate([real,imag],axis=-1)

def skin(matrices,offsets):
    # Blend rotations and translations as dual quaternions. The outer
    # hip keeps its volume through the deep twist into a slide.
    q=A([quaternion(r) for r in matrices])
    v=.5*multiply(np.column_stack([np.zeros(len(q)),offsets]),q)
    bones=A(mesh["JOINTS_0"])
    weights=A(mesh["WEIGHTS_0"])
    ref=q[bones[np.arange(len(bones)),np.argmax(weights,axis=1)]]
    blend=np.where(np.einsum("nki,ni->nk",q[bones],ref)<0,-weights,weights)
    real=np.einsum("nk,nki->ni",blend,q[bones])
    imag=np.einsum("nk,nki->ni",blend,v[bones])
    length=norm(real,axis=-1,keepdims=True)
    real/=length
    shift=2*multiply(imag/length,real*A([1,-1,-1,-1]))[:,1:]
    def rotate(vec):
        axis=real[:,1:]
        return vec+2*np.cross(axis,np.cross(axis,vec)+real[:,:1]*vec)
    return rotate(point)+shift,rotate(normal0)

def joint_frame(axis,hinge):
    down=unit(axis)
    across=unit(hinge-down*(hinge@down))
    return np.column_stack([across,down,np.cross(across,down)])

def sole_curve(z):
    return .027*np.clip((z-.135)/.08,0,1)**2 + .004*np.clip(-z/.081,0,1)**4

def skate_rubber(a):
    x=np.sign(sin(a))*np.abs(sin(a))**.78
    z=.067+.148*np.sign(cos(a))*np.abs(cos(a))**.88
    width=.054+.008*np.tanh(15*(z-.059))-.006*np.exp(-300*(z-.023)**2)
    return x*width,z,sole_curve(z)

def sole_height(r):
    x,z,h=skate_rubber(np.linspace(0,2*pi,81))
    return -np.min(np.stack([x,h-.084,z],axis=1)@r[1])


# Foot placement keys for the two stances. For each state the first
# triple adjusts the pelvis. The other two rows give shoe yaw, heel
# rise angle, edge roll, the loaded part of the sole (x, z), and knee
# swing about the line joining hip and ankle. Angles are in radians.
# These were fitted with fixed bone lengths, sole contacts, calf
# clearance and a penalty for turning the knee away from the toes.
STEPS = {
    "coast": ((0.0274, 0.0474, -0.0238),
               (-0.3645, 0.0132, 0.0233, -0.0046, 0.2389, 0.1194),
               (-1.1210, 0.2249, 0.0000, -0.0785, -0.1833, 0.2099)),
    "tuck": ((0.0278, 0.0135, -0.0375),
               (-0.2031, 0.0141, 0.0170, -0.0045, 0.2389, 0.1054),
               (-1.0313, 0.4620, 0.0051, -0.0842, -0.1681, -0.0014)),
    "left": ((0.0915, 0.0581, -0.0384),
               (-0.3812, 0.0232, -0.0414, -0.0072, 0.2410, -0.0224),
               (-1.0268, 0.3989, -0.0403, -0.0857, -0.1722, 0.1787)),
    "right": ((0.0252, 0.0294, -0.0393),
               (-0.3407, 0.0158, 0.0944, -0.0023, 0.2402, 0.3259),
               (-1.1469, 0.2597, 0.0487, -0.0819, -0.1785, 0.3607)),
    "slideL": ((0.0943, 0.1031, -0.0760),
               (-0.3083, 0.0212, -0.1020, -0.0133, 0.2389, -0.2495),
               (-0.6639, 0.5543, -0.0594, -0.0910, -0.1472, -0.1817)),
    "slideR": ((0.0169, 0.0928, -0.0196),
               (-0.3680, 0.0013, 0.1314, 0.0033, 0.2375, 0.5223),
               (-1.1544, 0.2929, 0.0543, -0.0812, -0.1745, 0.4668)),
    "win": ((0.0091, 0.0182, -0.0244),
               (-0.3660, 0.0094, 0.0218, -0.0044, 0.2379, 0.1026),
               (-1.1137, 0.1731, 0.0001, -0.0770, -0.1844, 0.1824)),
}

# Small dimensions on the side towards the bend force the outside
# arm to counterbalance and keep both soles on the drop-through deck.
def skeleton(lean=0, slide=0, tuck=0, push=0, win=0, stand=0):
    t = {}
    def put(name,pos,r):
        t[name] = (r,pos-r@joints[name])
    def at(parent,name):
        r,d=t[parent]
        return r@joints[name]+d

    if stand:
        slide=.358*stand
        lean=.428*stand
    side = slide or lean
    crush = abs(slide)
    pump = abs(lean)
    sink = (.118*pump + .196*tuck + .371*crush)*(1-win)
    hip = A([.012+.119*lean+.189*slide, .867-sink+.061*win, -.042-.071*tuck-.047*crush])
    state = ("slideL" if slide<0 else "slideR" if slide>0 else
             "left" if lean<0 else "right" if lean>0 else
             "tuck" if tuck else "win" if win else "coast")
    shift,lead,trail=STEPS[state]
    if stand:
        other=STEPS["left" if stand<0 else "right"]
        shift,lead,trail=[.46*A(a)+.54*A(b) for a,b in zip(STEPS[state],other)]
        if stand<0: lead[-1]+=.169   # rotate the lead knee back over the toes
    hip+=A((.0084,.0194,-.0088) if push else shift)
    if push:
        hip += A([-.082, -.023 if push!=3 else -.079, .126])
    put("hips",hip,yaw(-.767+.126*slide)@roll(.084*side)@pitch(.148+.255*tuck+.223*crush))
    for n,parent,a,b,c in [
        ("spine","hips",.47, .92,.911),
        ("spine1","spine",.62,1.24,1.116),
        ("chest","spine1",.69,1.419,1.241),
        ("neck","chest",.48,.91,.201),
        ("head","neck",.011,.023,.058),
    ]:
        tilt = a+(b-a)*tuck+(c-a)*crush+.139*pump-.374*win
        tilt = .01 if n=="head" and win else tilt + max(slide,0) * .057 * (n not in ("neck","head"))
        # Shoulder roll brings the planted palm down to the road while
        # the head stays upright and looks along the exit of the turn.
        twist = -.36+.28*tuck+.611*slide+.237*crush+.188*lean
        angle = .33*lean+.769*slide+.041*crush
        if stand:
            # Shoulders stay almost square to the road as the board
            # rotates across the direction of travel. Keep an upright
            # head looking to the exit above the inside elbow.
            twist=.394*stand-.105
            angle=.241*stand
        if n=="head":
            twist,angle=(.573*stand,.064*stand) if stand else (.665*slide+.237*lean,.161*side)
        put(n,at(parent,n),roll(angle)@yaw(twist)@pitch(tilt))

    gloves = []
    for sign, suffix in [(1,"_L"),(-1,"_R")]:
        def chain(names,a,b,h,swing=0):
            first,mid,last = [n+suffix for n in names]
            l1 = norm(joints[mid]-joints[first])
            l2 = norm(joints[last]-joints[mid])
            v = b-a
            length = norm(v)
            assert abs(l1-l2)<length<l1+l2, (first,a,b,length,l1+l2)
            v /= length
            c=(l1*l1-l2*l2+length*length)/(2*length)
            radial=unit(h-v*(h@v))
            k=a+v*c+(cos(swing)*radial+sin(swing)*np.cross(v,radial))*np.sqrt(l1*l1-c*c)
            bone1=joints[mid]-joints[first]
            bone2=joints[last]-joints[mid]
            if names[0]=="thigh":
                hinge=unit(np.cross(k-a,b-k))
                if hinge[0]<0: hinge=-hinge
                r1=joint_frame(k-a,hinge)@joint_frame(bone1,A([1.,0,0])).T
                r2=joint_frame(b-k,hinge)@joint_frame(bone2,A([1.,0,0])).T
            else:
                chest=t["chest"][0]
                r1=align(chest@bone1,k-a)@chest
                r2=align(r1@bone2,b-k)@r1
            put(first,a,r1)
            put(mid,k,r2)
            return k

        front=sign==1
        angle,rise,edge,px,pz,swing=lead if front else trail
        if not front and push:
            shoe=yaw(-.16)@pitch((-.13,0,0,.47)[push-1])
            foot=A([-.289, (.174,.084,.084,.267)[push-1], (.11,.297,-.13,-.343)[push-1]])
            swing=0
        else:
            shoe=yaw(angle)@roll(edge)@pitch(rise)
            pivot=shoe@A([0,-.084,.084 if front else .17])
            foot=A([px-pivot[0],.108+sole_height(shoe),pz-pivot[2]])
        chain(["thigh","calf","foot"],at("hips","thigh"+suffix),foot,
              A([-.16+.15*side,0,1]) if front else A([-.17,.04,1]) if push else
              A([-.78+.175*side,.42*crush,.622+.27*crush]),swing)
        put("foot"+suffix,foot,shoe)
        t["toe"+suffix]=t["foot"+suffix]

        shoulder = "shoulder"+suffix
        t[shoulder]=t["chest"]
        root = at(shoulder,"upperarm"+suffix)
        hint = A([sign,-.33,-1])
        contact = slide==sign
        if stand:
            # Turn from the outside arm. The other hand comes forward,
            # palm down, to balance the swing of the rear truck.
            inside=sign==stand
            target=root+A([.435*sign,-.176,.221] if inside else [.483*sign,.064,-.196])
            axis=unit(target-root+A([0,-.111,.125 if inside else -.194]))
            normal=unit(A([-.13*sign,.841,-.36]))
            hint=A([sign,-.247,-1])
        elif contact:
            rise = root[1]-.064
            # The gloved palm uses a 24 mm replaceable nylon disc.
            reach = np.sqrt(max(.0004,.53**2 - rise**2))
            target = root+A([.73*sign*reach,-rise,-.683*reach])
            normal = A([0.,1.,0.])
            axis = unit(A([sign*.35,0.,-.74]))
            hint=A([sign,.32,-.52])
        elif crush:
            target = root+A([.414*sign, .197, -.254])
            axis = unit(A([sign*.409,.32,-.515]))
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
    p,n=skin(mats,offs)
    # The trouser hem sits inside the separate skate shoe collar.
    for sign, suffix in [(1,"_L"),(-1,"_R")]:
        shoe, offset = t["foot"+suffix]
        a = (np.clip((.153-y)/.061,0,1) * (sign*x>0))[:,None]
        p += a*(point@shoe.T + offset - p)
        n += a*(normal0@shoe.T - n)
    return t,p[used],unit(n[used]),gloves

STANCES = [{},{"tuck":1},{"lean":-1},{"lean":1},{"slide":-1},{"slide":1},
            {"push":1},{"push":2},{"push":3},{"push":4},{"win":1},{"stand":-1},{"stand":1}]

# Each colour carries a material index in its fourth component. Materials
# 1 and 2 use the lacquer and mirrored visor, 3 uses the rider's livery.
coal = (.011,.016,.025,4)
trim = (.075,.086,.102,4)
red = (1.,.98,.92,3)
bone = (.818,.77,.659,1)
carbon = (.008,.014,.022,1)
amber = (.848,.364,.097,1)
glass = (.06,.13,.197,2)
reinforced = (.028,.036,.049,5)
nylon = (.389,.324,.23,6)
alloy = (.312,.32,.328,7)
pearl = (.818,.77,.659,8)

class Parts:
    def __init__(self):
        self.points,self.normals,self.colors,self.indices = [],[],[],[]
        self.rigid=[]
        self.count=0

    def shell(self,start,bone):
        self.rigid.append((start,self.count,PIVOTS.index(bone)))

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
        c=np.broadcast_to(A(colors).reshape(-1,1,4),(rows,count,4))
        # Duplicate a ring at every material boundary. Interpolating
        # between material numbers would put a stripe of visor glass on
        # a glove or a shoe at the edge of a leather panel.
        breaks=np.flatnonzero(np.diff(c[:,0,3]))+1
        starts=[0]+list(breaks)
        for start,last in zip(starts,[*breaks,rows-1]):
            if start>=last: continue
            i=(np.arange(last-start)[:,None]*count+np.arange(count-1)).ravel()
            idx=np.stack((i,i+1,i+count,i+1,i+1+count,i+count),axis=1)
            sl=slice(start,last+1)
            ink=c[sl].copy()
            if ink[-1,0,3]!=ink[-2,0,3]:
                ink[-1]=ink[-2]
            self.add(points[sl].reshape(-1,3),n[sl].reshape(-1,3),ink.reshape(-1,4),idx)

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
        # Fade the fore-aft rake into the dome. Preserving the full
        # rake at the very last millimetre leaves a pinched crest.
        slope=soft(w/.069)
        v = np.stack((w*sin(theta), h+.011*(1-z*slope), d*z-skew*np.maximum(-z,0)**2),axis=-1)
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
    kit.rings(A([shell(a,*row[:4]) for row in profile]),
              [pearl if row[-1]==bone else row[-1] for row in profile])
    # The visor ends at the temples. Close the back with a contrasting
    # pearl shell, moulded exhaust lip and two sunken vent housings.
    cover=profile[4:17]
    shell_rows=[]
    for j,(h,w,d,e,c) in enumerate(cover):
        limit=1.398-.092*sin(j*pi/12)
        b=np.linspace(pi-limit,pi+limit,51)
        height=h-.012*np.maximum(0,-np.cos(b))**3*sin(j*pi/12)
        shell_rows.append(shell(b,height,w+.0038,d+.0038,e))
    kit.rings(A(shell_rows),[carbon,carbon,red,red,pearl,pearl,pearl,pearl,pearl,carbon,amber,pearl,pearl])
    for sign in (-1,1):
        b=np.linspace(pi+sign*.46-.197,pi+sign*.46+.197,14)
        vents=[]
        for h,w,d,e,c in profile[7:13]:
            vents.append(shell(b,h-.007,w+.006,d+.006,e))
        kit.rings(A(vents),[pearl,carbon,trim,carbon,pearl,pearl])
        # Recessed slats keep the rear exhaust openings dark as they
        # turn towards the low sun. The raised lip sheds water.
        for lift in (-.038,-.022,-.006):
            edge=np.linspace(pi+sign*.46-.183,pi+sign*.46+.183,10)
            kit.rings(A([shell(edge,lift+dh,.124,d,.031) for dh,d in
                        [(-.005,.173),(.003,.176),(.004,.17)]]),[reinforced,trim,trim])
        for depth in [.002,.019]:
            h=.019-depth
            b=np.linspace(pi+sign*.082-.029,pi+sign*.082+.029,6)
            kit.rings(A([shell(b,h-.041,.124,.17,.024),
                         shell(b,h-.006,.126,.167,.037)]),[red])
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
    # The raised brow shades the visor and its rubber seal. A narrow
    # gasket sits below the flexible screen along the bridge of the nose.
    b=np.linspace(-1.49,1.49,63)
    brow=[(.036,.118,.166,coal),(.041,.122,.17,carbon),(.046,.123,.171,red),
          (.049,.123,.171,red),(.052,.12,.166,pearl),(.065,.109,.149,pearl)]
    kit.rings(A([shell(b,h+.006*sin(b)**2,w,d) for h,w,d,_ in brow]),[c for *_,c in brow])
    base=-.073+.017*np.exp(-34*b*b)
    kit.rings(A([shell(b,base+h,w,d) for h,w,d in
                 [(-.004,.118,.176),(-.002,.122,.181),(.001,.123,.182),(.004,.122,.181)]]),
              [carbon,coal,reinforced,coal])
    # A recessed mouth vent opens above the chin protector. Narrow
    # ribs, a lower return and a centre stanchion give it thickness.
    for sign in (-1,1):
        b=np.linspace(.014*sign,.371*sign,21)
        h=-.094-.014*np.abs(b)
        edges=[(-.019,.108,.181,carbon),(-.015,.11,.185,alloy),
               (-.012,.109,.183,carbon),(.011,.11,.181,carbon),(.015,.112,.183,trim),
               (.017,.108,.178,carbon)]
        kit.rings(A([shell(b,h+dh,w,d) for dh,w,d,_ in edges])[:,::sign,:],[c for *_,c in edges])
        for k in range(1,6):
            teeth=np.linspace((.055*k+.006)*sign,(.055*k+.023)*sign,4)
            tooth=-.094-.014*np.abs(teeth)
            kit.rings(A([shell(teeth,tooth+dh,.111,d) for dh,d in
                         [(-.012,.183),(-.01,.185),(.009,.184),(.011,.181)]])[:,::sign,:],
                      [coal,trim,coal,coal])
        # Circular visor hinge, recessed bolts and two rear exhausts.
        pin = r@(center+A([sign*.116,.012,.002]))+offset
        kit.sleeve(pin,r[:,0]*sign,r[:,2],[
            (-.003,.022,.022,carbon),(.005,.021,.021,trim),(.006,.019,.019,carbon),
            (.007,.01,.01,alloy),(.008,.009,.009,alloy),(.009,.001,.001,trim)])
        for turn in (-1,1):
            centre=pin+r[:,1]*(.015*turn)
            kit.sleeve(centre,r[:,0]*sign,r[:,2],[
               (.006,.003,.003,alloy),(.008,.0026,.0026,alloy),
               (.009,.0017,.0017,carbon),(.009,.0003,.0003,carbon)],6)
        for step in (.54,1.01):
            b=np.linspace(pi+sign*step-.13,pi+sign*step+.13,11)
            kit.rings(A([shell(b,h,w+.002,d+.002,e) for h,w,d,e,c in profile[16:20]]),[carbon])
        # Side intake and three recessed vents below the visor.
        for k in range(3):
            beta=np.linspace(sign*.47+.104*sign*k,sign*.527+.104*sign*k,7)
            rows=[shell(beta,h,.11,.182) for h in (-.109,-.105,-.091,-.088)]
            kit.rings(A(rows)[:,::sign,:],[trim,carbon,carbon,trim])
        # Pinstripes converge towards the exhaust in plan view.
        for start,end,c in [(.0,.139,red),(.176,.226,carbon)]:
            rows=[]
            for h,w,d,e,_ in profile[15:]:
                b=np.linspace(pi+sign*start,pi+sign*end,10)
                b+=sign*.21*(.152-h)/.112
                rows.append(shell(b,h+.0015,w+.002,d+.002,e))
            kit.rings(A(rows)[:,::sign,:],[c])

def skate_shoe(t,kit,sign):
    """Cupsole, suede upper, padded collar, tongue and six pairs of eyelets."""
    suffix = "_L" if sign==1 else "_R"
    shell_start=kit.count
    rot, offset=t["foot"+suffix]
    base=rot@joints["foot"+suffix]+offset
    calf, d=t["calf"+suffix]
    top=calf@joints["calf"+suffix]+d
    ink=(.012,.014,.016,4)
    rubber=(.519,.455,.366,4)
    gum=(.164,.091,.049,4)
    suede=(.031,.039,.051,4)
    lace=(.294,.275,.24,4)
    edge=(.151,.132,.119,4)

    def attach(x,y,z):
        q=np.stack(np.broadcast_arrays(x,y-.084,z),axis=-1)
        return q@rot.T+base
    def rim(a,h,scale):
        x,z,lift=skate_rubber(a)
        z=.068+(z-.068)*scale
        return attach(x*scale,sole_curve(z)+h,z)
    def skin(a,f,pad=0):
        x,z,lift=skate_rubber(a)
        blend=f*f*(3-2*f)
        heel=1-.107*np.sin(pi*f)
        w=x*heel*(1-blend)+.056*np.sin(a)*blend
        v=z*(1-blend)+(.004+.061*np.cos(a))*blend
        h=.029+lift*(1-f)+(.112+.006*np.cos(a*2))*f
        h-=.102*np.clip(np.cos(a),0,1)*f*(1-f)
        return attach(w+pad*np.sin(a), h+pad*f, v+pad*np.cos(a)*(1-f))
    a=np.linspace(0,2*pi,57)
    # A rounded toe bumper and a dark outsole wrap the heel.
    rows=[(.002,w,gum) for w in (.004,.238,.466,.601,.737,.84,.936)]
    rows+=[(.003,.99,ink),
          (.006,1,gum),(.009,1.017,rubber),(.019,1.019,rubber),
          (.02,1.024,ink),(.023,1.026,ink),(.024,1.025,rubber),
          (.029,1.015,rubber),(.032,1.001,trim)]
    kit.rings(A([rim(a,h,w) for h,w,c in rows]),[c for h,w,c in rows])
    # A chevron tread follows the rocker at the toe. The base rubber
    # is recessed 2 mm so the lugs touch the deck, even on a heel lift.
    u=np.linspace(-1,1,13)
    for centre in np.linspace(-.065,.197,17):
        c=abs((centre-.067)/.148)**(1/.88)
        w=(1-c*c)**.39*(.047+.008*np.tanh(15*(centre-.059))-.006*np.exp(-300*(centre-.023)**2))
        v=centre+.16*w*abs(u)
        points=[attach(u*w,sole_curve(v+d)+h,v+d) for d,h in
                [(-.0068,.002),(-.005,0),(.005,0),(.0068,.002)]]
        kit.rings(A(points),[ink,gum,gum,ink])
    kit.rings(A([skin(a,f) for f in np.linspace(0,1,16)]),[suede])
    kit.rings(A([skin(a,f,q) for f,q in [(.874,0),(.938,.005),(1,.005),(1.024,-.002),(.91,-.012)]]),
              [trim,trim,suede,ink,ink])
    # Ankles continue upward from the shoe into the shin guard.
    kit.shell(shell_start,"foot"+suffix)
    shell_start=kit.count
    kit.sleeve(base,top-base,rot[:,0],[
        (-.011,.031,.037,ink),(.021,.041,.042,ink),(.047,.045,.048,suede),
        (.063,.048,.052,ink),(.067,.052,.056,ink),(.075,.052,.056,trim),
        (.079,.05,.053,ink),(.104,.051,.053,suede),(.113,.048,.051,coal),
        (.133,.044,.047,coal),(.146,.021,.026,coal)])
    kit.shell(shell_start,"foot"+suffix)
    shell_start=kit.count
    # Reinforced heel and toe. Keep the upper's piping separate from
    # the rubber stripe to show the lip where the two pieces are sewn.
    b=np.linspace(pi-.81,pi+.81,21)
    arc=.08*np.cos((b-pi)*3.2)
    kit.rings(A([skin(b,f+arc*f,.002) for f in [0,.14,.19,.51,.54,.58,.612]]),
              [coal,suede,ink,coal,edge,coal,suede])
    b=np.linspace(pi-.198,pi+.198,9)
    kit.rings(A([skin(b,f,.003) for f in [.164,.214,.328,.389,.691,.726,.912]]),
              [ink,suede,red,coal,red,ink,suede])
    b=np.linspace(-1.02,1.02,24)
    kit.rings(A([skin(b,f,.0016) for f in [.008,.14,.209,.217,.278]]),[ink,ink,suede,trim,coal])
    for hand in [-1,1]:
        b=np.linspace(hand*1.12,hand*2.37,21)[::hand]
        arc=.32+.084*np.sin(abs(b)*5.7)+.14*(abs(b)-1.55)
        kit.rings(A([skin(b,arc+f,.0018) for f in [0,.022,.041,.103,.122,.147]]),
                  [trim,ink,red,red,ink,edge])
        # Edge binding on the eye stay.
        b=np.linspace(hand*.414,hand*.878,9)[::hand]
        kit.rings(A([skin(b,f,.0024) for f in [.278,.32,.827,.89]]),[trim,suede,coal,trim])
    b=np.linspace(-.53,.53,17)
    kit.rings(A([skin(b,f,.003) for f in [.271,.327,.711,.834,.856,.909,.979,1.052]]),
              [coal,suede,suede,coal,red,red,suede,trim])
    # Flat woven laces bend over the vamp in alternating crossings.
    for i in range(6):
        f=.329+.091*i
        for hand in [-1,1]:
            start=skin(.605*hand,f,.004)
            out=unit(start-skin(.605*hand,f))
            kit.sleeve(start,out,rot[:,0],[(0,.006,.006,trim),(.0015,.006,.006,edge),(.002,.0031,.0031,ink)],10)
            if i==5: continue
            points=[skin(.605*hand*(1-2*u),f+.091*u,.006+.003*sin(pi*u)*(.5+.5*hand)) for u in (0,.33,.67,1)]
            for a,b in zip(points,points[1:]):
                kit.sleeve(a,b-a,rot[:,1],[(0,.0034,.0018,lace),(norm(b-a),.0034,.0018,lace)],8)

    kit.shell(shell_start,"foot"+suffix)

def gauntlet(kit,hand):
    sign,palm,axis,right,normal,elbow=hand
    wrist_joint="hand_L" if sign==1 else "hand_R"
    start=kit.count
    # Ribbed gauntlet, soft leather shell and four independent fingers.
    kit.sleeve(palm,palm-elbow,right,[
        (-.087,.041,.044,trim),(-.082,.044,.047,coal),(-.069,.043,.046,coal),
        (-.065,.043,.046,red),(-.061,.043,.046,red),(-.054,.042,.045,trim),
        (-.032,.04,.043,coal),(-.019,.038,.042,trim),(.007,.036,.037,coal)])
    kit.shell(start,wrist_joint)
    start=kit.count
    kit.sleeve(palm,axis,right,[
        (-.028,.029,.027,coal),(.003,.038,.031,trim),(.023,.045,.032,coal),
        (.066,.048,.032,coal),(.084,.043,.028,trim),(.094,.034,.012,coal)])
    # Fingers of the leather overglove curl around the edge of the
    # slide puck. Each has its own metacarpal, seam and fingertip.
    for k in range(4):
        length=(.073,.085,.078,.061)[k]
        p=palm+axis*.078+right*((k-1.5)*.021*sign)
        spine=unit(axis+right*((k-1.5)*.038*sign))
        lateral=unit(right-spine*(right@spine))
        angle=np.linspace(0,2*pi,13)
        curl=(.443,.528,.612,.756)[k]
        rings=[]
        profile=[(0,.011,.015,coal),(.151,.012,.016,trim),(.268,.011,.015,coal),
            (.356,.011,.014,reinforced),(.427,.011,.013,reinforced),(.46,.011,.013,trim),
            (.487,.011,.013,coal),(.529,.011,.013,coal),(.612,.01,.012,reinforced),
            (.705,.011,.012,reinforced),(.756,.011,.012,coal),(.842,.01,.012,coal),
            (.902,.009,.011,coal),(.969,.006,.008,trim),(1,.001,.001,coal)]
        origin=p
        prev=0
        for at,w,d,_ in profile:
            bend=.163-curl*(.64*soft((at-.34)/.24)+.36*soft((at-.71)/.17))
            along=spine*cos(bend)+normal*sin(bend)
            origin=origin+(at-prev)*length*along
            prev=at
            raised=np.cross(along,lateral)
            rings.append(origin+np.outer(cos(angle)*w,lateral)+np.outer(sin(angle)*d,raised))
        kit.rings(A(rings),[c for *_,c in profile])
    kit.sleeve(palm-right*(sign*.033)+axis*.031,axis*.79-right*(sign*.59)+normal*.22,normal,
        [(0,.022,.019,coal),(.025,.017,.017,trim),(.064,.014,.015,coal),(.077,.001,.001,trim)],14)
    # Moulded knuckle armour and the contrasting break in its binding.
    for i in range(4):
        position=palm+axis*.063+right*((i-1.5)*.02*sign)+normal*.027
        kit.sleeve(position,normal,right,[
            (-.012,.011,.014,coal),(.002,.011,.015,trim),(.007,.009,.013,coal),
            (.009,.005,.008,carbon),(.009,.001,.001,carbon)],12)
    # The bottom of the nylon slider is 64 mm below the palm. Both
    # hand-down slides place that contact face on the road.
    kit.sleeve(palm+axis*.047,-normal,right,[
        (.018,.051,.049,coal),(.036,.053,.052,coal),(.039,.052,.052,trim),
        (.042,.049,.049,red),(.045,.049,.049,red),(.049,.048,.048,nylon),
        (.059,.048,.048,nylon),(.064,.044,.044,nylon),(.064,.001,.001,nylon)],28)
    kit.shell(start,wrist_joint)

def impact_cap(kit, transforms, suffix):
    """Replaceable slider above each knee cup, with ribs and recessed fasteners."""
    def at(joint):
        name=joint+suffix
        r,d=transforms[name]
        return r@joints[name]+d
    hip,knee,foot=map(at,("thigh","calf","foot"))
    upper=unit(knee-hip)
    lower=unit(foot-knee)
    front=unit(upper-lower)
    right=unit(np.cross(lower,front))
    along=np.cross(front,right)
    dark=(.017,.021,.028,4)
    edge=(.112,.121,.134,4)
    plate=(.031,.04,.052,4)
    # Each lip has a full bevel so the silhouette survives side lighting.
    kit.sleeve(knee,front,right,[
        (.049,.058,.073,dark),(.069,.062,.071,coal),(.075,.060,.069,edge),
        (.077,.059,.068,trim),(.078,.058,.067,coal),(.083,.054,.063,dark),
        (.092,.049,.055,plate),(.098,.039,.046,plate),(.102,.024,.029,dark),
        (.104,.011,.014,dark),(.104,.001,.001,dark)],40)
    for sign in (-1,1):
        # Slightly curved replaceable skid ribs bracketing the central channel.
        center=knee+right*(sign*.023)+front*.102
        kit.sleeve(center,along,right,[
            (-.038,.004,.002,dark),(-.032,.008,.005,trim),(-.028,.008,.005,plate),
            (.024,.008,.005,plate),(.027,.008,.004,red),(.032,.006,.003,red),
            (.034,.002,.002,dark)],14)
        for up in (-1,1):
            pivot=knee+right*(sign*.042)+along*(up*.027)
            kit.sleeve(pivot,front,along,[
                 (.081,.006,.006,dark),(.094,.006,.006,trim),(.095,.004,.004,dark),
                 (.095,.001,.001,dark)],12)

# The clothing already carries pose-dependent folds and visibility.
# Save attachment weights and the moving pivots for the rider's gaze,
# counterbalance and leg rotation. A calf turns about the hip-to-ankle
# line so both ends stay put and the shoe remains on the deck.
PIVOTS = ["head","upperarm_L","upperarm_R","forearm_L","forearm_R",
          "thigh_L","thigh_R","foot_L","foot_R","hand_L","hand_R","calf_L","calf_R"]
def pose_pivots(t):
    return A([t[k][0]@joints[k]+t[k][1] for k in PIVOTS])

def attachments(kit, guards_start, guard_faces, helmet_start, helmet_end, limbs, t):
    table=np.zeros((kit.count, 3),dtype=np.uint8)
    bones=A(mesh["JOINTS_0"])[used]
    w=A(mesh["WEIGHTS_0"])[used]
    # The thumb base extends back into the cuff. Treat all of its
    # weights as hand weights just as skeleton() does, otherwise a
    # finger-weighted sleeve seam lags behind a rising elbow.
    links=["hand"+k[-2:] if k.startswith(("thumb_","index_","middle_","pinky_","ring_")) else k
           for k in model["bones"]]
    weight=[]
    for keys in (("neck","head"),("upperarm_L","forearm_L","hand_L"),
                 ("upperarm_R","forearm_R","hand_R"),("thigh_L","calf_L"),("thigh_R","calf_R")):
        mask=A([k in keys for k in links])
        weight.append((mask[bones]*w).sum(1))
    strength=A(weight).T
    table[:guards_start,0]=np.argmax(strength,axis=1)+1
    table[:guards_start,1]=np.round(np.clip(strength.max(1),0,1)*255)
    lower=A([k.startswith(("forearm","hand","calf","foot")) for k in links])
    table[:guards_start,2]=np.round(np.clip((lower[bones]*w).sum(1),0,1)*255)
    assert (table[:guards_start][wrist[used]>-.06,1:] == 255).all()
    # Map each cuff to its own limb. A guard spans two bones, so its
    # lower rings follow the forearm or shin, and the upper strap
    # follows the upper arm or thigh. All vertices along a ring share
    # one weight to preserve the circular profile at the hinge.
    group=kit.points[1]
    leaders=np.arange(len(group))
    a,b,c=guard_faces.reshape(-1,3).T
    while True:
        previous=leaders.copy()
        edge=np.minimum.reduce((leaders[a],leaders[b],leaders[c]))
        for col in (a,b,c):
            np.minimum.at(leaders,col,edge)
        leaders=leaders[leaders]
        if np.array_equal(leaders,previous):break
    piv=pose_pivots(t)
    pieces=A([2,3,4,5,4,5])
    for leader in np.unique(leaders):
        indices=np.flatnonzero(leaders==leader)
        centre=group[indices].mean(0)
        pick=np.argmin(norm(piv[[3,4,7,8,11,12]]-centre,axis=1))
        side=pick%2
        pivot=piv[[3,4,7,8,11,12][pick]]
        table[guards_start+indices]=[pieces[pick],255,255]
        if norm(centre-pivot)<.08:
            assert pick in (0,1,4,5) and not len(indices)%32
            incoming=unit(pivot-piv[(1 if pick<2 else 5)+side])
            outgoing=unit(piv[(9 if pick<2 else 7)+side]-pivot)
            rows=group[indices].reshape(-1,32,3).mean(axis=1)
            start=-np.maximum(0,(pivot-rows)@incoming)
            end=np.maximum(0,(rows-pivot)@outgoing)
            t=soft(.5+(start+end)/(.097 if pick<2 else .128))
            table[guards_start+indices,2]=np.round(t*255).repeat(32)
    table[helmet_start:helmet_end]=[1,255,0]
    for start,end,part in limbs: table[start:end]=[part,255,255 if part<=3 else 0]
    assert set(np.unique(table[:,0]))==set(range(6))
    return table


def arrange(stance):
    kit=Parts()
    t,p,n,hands=skeleton(**stance)
    # The skinned normals alone cannot describe the folds in bent
    # leather. Accumulate the new area-weighted normals at each join.
    a,b,c=p[suit_faces].transpose(1,0,2)
    triangle=np.cross(b-a,c-a)
    smooth=np.zeros_like(n)
    for corner in suit_faces.T:
        np.add.at(smooth,corner,triangle)
    sign=np.where(np.sum(smooth*n,axis=1)<0,-1,1)[:,None]
    n=unit(.17*n+.83*unit(smooth)*sign)
    kit.add(p,n,tailoring.copy(),suit_faces)
    guards_start=kit.count
    p,n,idx,c=guards(joints,t)
    kit.add(p,n,np.column_stack((c,np.full(len(p),4))),idx)
    helmet_start=kit.count
    helmet(t,kit)
    helmet_end=kit.count
    kit.shell(helmet_start,"head")
    limbs=[]
    for sign in (-1,1):
        start=kit.count
        impact_cap(kit,t,"_L" if sign==1 else "_R")
        kit.shell(start,"calf_L" if sign==1 else "calf_R")
        limbs.append((start,kit.count,4 if sign==1 else 5))
        skate_shoe(t,kit,sign)
    for h in hands:
        start=kit.count
        gauntlet(kit,h)
        limbs.append((start,kit.count,2 if h[0]==1 else 3))
    weights=attachments(kit,guards_start,idx,helmet_start,helmet_end,limbs,t) if not stance else None
    geometry=tuple(np.concatenate(seq) for seq in (kit.points,kit.normals,kit.colors,kit.indices))
    return (*geometry,weights,kit.rigid)

def orientation(base,target):
    # Recover the exact orientation of each formed part around its
    # joint. A cuff follows the forearm, while the palm has a separate
    # axis and the contact surface of the slider must stay circular.
    u,_,vt=np.linalg.svd(base.T@target)
    r=(u@vt).T
    assert np.linalg.det(r)>.9999
    assert norm(base@r.T-target,axis=1).max()<.000001
    w=.5*np.sqrt(1+np.trace(r))
    assert w>.06
    vector=A([r[2,1]-r[1,2],r[0,2]-r[2,0],r[1,0]-r[0,1]])/(4*w)
    q=A([*vector,w])
    q[abs(q)<1e-8]=0
    assert abs(norm(q)-1)<1e-6
    return q

def bake(output):
    poses=[]
    occ=[]
    soles=[]
    pivots=[]
    for i,stance in enumerate(STANCES):
        p,n,c,idx,links,parts=arrange(stance)
        if not i:
            weights=links
            shells=parts
        assert parts==shells
        transforms,_,_,hands=skeleton(**stance)
        pivots.append(pose_pivots(transforms))
        for r,d in transforms.values():
            assert np.allclose(r.T@r,np.eye(3),atol=1.e-6)
        for hand,palm,axis,_,normal,_ in hands:
            if hand==stance.get("slide"):
                puck=palm+.047*axis-.064*normal
                assert abs(puck[1])<.0001
        plane=[]
        lift=[]
        for side in ("_L","_R"):
            r,off=transforms["foot"+side]
            # The ankle stays mobile but never folds against the
            # shoe. Keep the trailing heel below 33 degrees, even
            # with the rider low enough to reach the road.
            shin,shift=transforms["calf"+side]
            leg=unit(shin@joints["calf"+side]+shift-(r@joints["foot"+side]+off))
            assert abs(leg@r[:,0])<.21 and leg@r[:,2]<.665
            if side=="_L" or not stance.get("push"):
                assert r[1,2]>-.545
                height=(r@joints["foot"+side]+off)[1]-sole_height(r)
                assert abs(height-.108)<.0001
            for mark in (A([0,-.084,-.042]),A([0,-.079,.173])):
                pos=r@(joints["foot"+side]+mark)+off
                plane.extend((pos[0],-pos[2]))
                lift.append(pos[1]-.108)
        soles.append(A(plane+lift,dtype="<f4"))
        assert np.isfinite(p).all() and np.isfinite(n).all()
        assert abs(p).max() < 3.27 and p[:,1].min()>-.006, (stance,p[:,1].min())
        assert not np.any(np.ptp(c[idx,3],axis=1))
        assert len(p)<60000 and idx.min()==0 and idx.max()<len(p)
        print("stance",i,len(p),len(idx),p.min(0).round(3),p.max(0).round(3),flush=True)
        if not i:
            layout=idx
            colors=c.copy()
        else:
            assert np.array_equal(layout,idx)
        # The rider's own deck darkens under the toe of the shoe.
        # Store visibility per pose alongside its moving normal.
        deck=A([[u*.116,.108,v*.427] for u in (-1,1) for v in (-1,1)])
        deck_faces=A([[0,1,2],[1,3,2]])+len(p)
        light=visibility(np.vstack([p,deck]).astype("f"),
                         np.vstack([n, np.tile([0,1,0],(4,1))]).astype("f"),
                         np.vstack([idx,deck_faces]).astype("i"),64)
        occ.append(np.clip(light[:len(p)],0,1))
        poses.append((p,n))
    anchor=poses[0][0].copy()
    anchor[:len(used)]=point[used]
    # Rigid pieces use their own rigid-body transforms in every pose.
    # Store their bind vertices, normals and posed visibility once,
    # retaining the full positions and normals for the soft parts.
    garment=shells[0][0]
    shell_normals=np.round(poses[0][1][garment:]*[127,127,-127]).astype("i1")
    stride=48+((garment*10+len(p)-garment+3)&~3)
    with open(output,"wb") as f:
        f.write(struct.pack("<4sIIII",b"FS05",len(p),idx.size,len(poses),garment))
        f.write(idx.astype("<u4").tobytes())
        f.write(anchor.astype("<f4").tobytes())
        colors[:,:3]=np.sqrt(np.clip(colors[:,:3],0,1))*255
        f.write(np.round(colors).astype("u1").tobytes())
        f.write(np.column_stack([shell_normals,np.zeros(len(shell_normals),dtype="i1")]).tobytes())
        start=f.tell()
        for i,(p,n) in enumerate(poses):
            f.write(soles[i].tobytes())
            f.write(np.round(p[:garment]*[10000,10000,-10000]).astype("<i2").tobytes())
            normals=np.round(n[:garment]*[127,127,-127]).astype("i1").view("u1")
            ambient=np.round(occ[i]*255).astype("u1")
            f.write(np.column_stack([normals,ambient[:garment]]).tobytes())
            f.write(ambient[garment:].tobytes())
            f.write(bytes(-f.tell()%4))
            assert f.tell()==start+(i+1)*stride
    with open(Path(output).with_name("skate-joints.bin"),"wb") as f:
        f.write(struct.pack("<4sIIII",b"FSJ2",len(p),len(PIVOTS),len(poses),len(shells)))
        f.write((A(pivots)*[1,1,-1]).astype("<f4").tobytes())
        for start,end,bone in shells:
            f.write(struct.pack("<III",start,end,bone))
            local=[(p[start:end]-centre[bone])*[1,1,-1] for (p,_),centre in zip(poses,pivots)]
            turns=A([orientation(local[0],part) for part in local])
            f.write(turns.astype("<f4").tobytes())
        f.write(weights.tobytes())

if __name__ == "__main__":
    bake(sys.argv[2])
