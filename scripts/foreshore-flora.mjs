// Rebuild the RGBA needle, grass and flower atlas from the repository root
// with Node and ImageMagick. All lengths are in local atlas-cell pixels.
import { execFileSync } from 'node:child_process';

const size = 512, width = size*4;
const pixels = Buffer.alloc(width*width*4);
let state = 34781, slot = 0;
function random() {
  state ^= state << 13; state ^= state >>> 17; state ^= state << 5;
  return (state >>> 0)/4294967296;
}
const range = (a,b) => a+(b-a)*random();
const tint = (c,k) => c.map(a => Math.min(255,Math.round(a*k)));
const turn = (a,l) => [l*Math.cos(a),l*Math.sin(a)];
const add = (a,b) => [a[0]+b[0],a[1]+b[1]];
const lerp = (a,b,t) => [a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t];

function stroke([x,y],[u,v],r,s,color) {
  const w = Math.max(r,s)+1, dx = u-x, dy = v-y;
  const inv = 1/Math.max(.0001,dx*dx+dy*dy);
  const base = (Math.floor(slot/4)*width+slot%4)*size;
  const l = Math.max(6,Math.floor(Math.min(x,u)-w));
  const h = Math.min(506,Math.ceil(Math.max(x,u)+w));
  for(let j=Math.max(6,Math.floor(Math.min(y,v)-w)); j<Math.min(506,Math.ceil(Math.max(y,v)+w)); ++j) {
    for(let i=l;i<h;i++) {
      const a=i-x, b=j-y;
      const t=Math.max(0,Math.min(1,(a*dx+b*dy)*inv));
      const d=(a-t*dx)**2+(b-t*dy)**2;
      const radius=r+(s-r)*t;
      if (d>(radius+.53)**2) continue;
      const cover=Math.min(1,radius+.53-Math.sqrt(d));
      const at=(base+j*width+i)*4;
      const old=pixels[at+3]*(1-cover)/255;
      for(let c=0;c<3;c++) pixels[at+c]=Math.round((pixels[at+c]*old+color[c]*cover)/(old+cover));
      pixels[at+3]=Math.round(255*(cover+old));
    }
  }
}

function shoot(root,angle,length,green,bend,scale=1) {
  const end=add(root,turn(angle,length));
  const mid=add(lerp(root,end,.54),turn(angle+1.571,bend));
  stroke(root,mid,2.4*scale,1.58*scale,tint(green,.621));
  stroke(mid,end,1.75*scale,.51*scale,tint(green,.75));
  const count=Math.max(6,Math.round(length*.755));
  for(let i=0;i<count;i++) {
    const f=(i+random())/count;
    const a=f<.5?root:mid, b=f<.5?mid:end;
    const p=lerp(a,b,(f*2)%1);
    const tilt=Math.atan2(b[1]-a[1],b[0]-a[0]);
    const u=tilt+(i%2?1:-1)*range(.14,1.41)*(1-.46*f);
    const q=add(p,turn(u,range(6,18)*scale));
    const light=range(.566,1.12)+f*.391-.156*Math.sin(u);
    stroke(p,q,1.33*scale,.25*scale,tint(green,light));
  }
}

// Alternating secondary shoots sprout from the rachis. The first three
// branches are seen from above, the next three droop below the branch.
// The older pines have exposed bark and needles gathered near their tips.
function bough() {
  const droop=slot>2 && slot<6, open=slot>=6;
  const green=[[83,117,86],[52,92,74],[77,98,62],[74,99,63],
               [67,101,73],[64,111,88],[97,129,69],[85,108,62]][slot];
  const wood=[95,72,57];
  const crook=range(-34,29);
  function axis(t) {
    const y=droop ? 169 : 252;
    return [9+t*455, y+Math.sin(3.9*t)*crook+19*t*t+Math.sin(7.6*t)*11];
  }
  const arms=open?19:31+Math.floor(5*random());
  for(let i=0;i<arms;i++){
    const t=i/arms, root=axis(t);
    const w=1+6.45*(1-t);
    stroke(root,axis((i+1)/arms),w,w-.05,tint(wood,range(.82,1.14)));
    if (i<2) continue;
    const sign=droop && i%4<3 ? 1 : (i%2?1:-1);
    const angle=sign*range(.53,1.39)*(1-.324*t);
    const length=range(129,204)*(1-.699*t)*(droop && sign<0?.612:1);
    const elbow=add(root,turn(angle*1.176,length*.589));
    const tip=add(elbow,turn(angle*.73,length*.44));
    const k=range(.716,1.233)*(sign<0?1.066:.926);
    stroke(root,elbow,3.52,1.9,tint(wood,k));
    stroke(elbow,tip,2.3,.9,tint(wood,k));
    const density=open?7:11;
    for(let j=0;j<density;j++){
      const f=range(.08,.96)*(open?.393:1)+(open?.582:0);
      const p=f<.59?lerp(root,elbow,f/.59):lerp(elbow,tip,(f-.59)/.41);
      const lean=angle+(j%2?1:-1)*range(.23,1.41);
      const n=Math.min(range(32,84),485-p[0]);
      shoot(p,lean,n,tint(green,k*range(.779,1.129)),range(-11,12),open?1.427:1.181);
    }
    shoot(tip,angle*.61,Math.min(489-tip[0],range(29,57)),tint(green,k),4,1.38);
    if(!open) shoot(root,range(-.59,.59),range(29,82),tint(green,k*.711),7,1.41);
  }
  shoot(axis(.917),.079,69,tint(green,1.16),1,1.39);
}

function grass() {
  const flowers=slot===13||slot===14;
  const seeds=slot===11||slot===12;
  const blade=[[80,104,51],[101,129,55],[113,116,68],[148,135,77],
    [142,133,68],[103,133,73],[88,102,49],[58,103,53]][slot-8];
  const lean=range(-63,62);
  function leaf(root,h,span,color,w) {
    let p=root;
    for(let j=1;j<=9;j++){
      const u=j/9;
      const q=[root[0]+span*(u*.364+u*u*.636)+lean*u*u,
        root[1]-h*(1.39*u-.39*u*u)+Math.abs(span)*u*u*.775];
      stroke(p,q,w*(1.13-.88*u),w*(1-u)+.19,tint(color,.743+u*.51));
      p=q;
    }
    return p;
  }
  for(let i=0;i<129;i++) {
    const root=[range(171,345),range(487,505)];
    const span=range(-1,1), wind=span*(span>0?471-root[0]-lean:root[0]-39+lean);
    const h=range(151,seeds?359:467)*(flowers?.689:1);
    leaf(root,h,wind,tint(blade,range(.539,1.198)),range(1.38,4.18));
  }
  if (flowers||seeds) for(let i=0;i<(flowers?14:31);i++) {
    const p=leaf([range(198,332),503],range(317,427),range(-111,114),blade,1.938);
    if(seeds) {
      const q=add(p,turn(-1.571+lean*.0045,range(36,82)));
      for(let j=0;j<26;j++){
        const stem=lerp(p,q,random());
        const tip=add(stem,turn(-1.571+lean*.0045+range(-.94,.94),range(8,21)));
        stroke(stem,tip,2.6,.638,tint([208,168,94],range(.589,1.21)));
      }
    } else {
      const c=slot===13?[219,119,142]:[246,220,161];
      const radius=range(11,24);
      for(let j=0;j<54;j++){
        const a=random()*6.283;
        const tip=add(p,turn(a,Math.sqrt(random())*radius));
        stroke(tip,add(tip,turn(a,3)),3.1,3.66,tint(c,range(.632,1.18)-Math.sin(a)*.146));
      }
    }
  }
  if(slot===15) for(let i=0;i<13;i++){
    const root=[range(210,290),499], a=range(-2.16,-.88);
    const end=add(root,turn(a,range(241,439)));
    const k=range(.7,1.35);
    stroke(root,end,4.7,1.38,tint(blade,.91));
    for(let j=2;j<32;j++) {
      const f=j/32;
      const tip=lerp(root,end,f);
      const length=range(36,82)*(1-.73*f);
      stroke(tip,add(tip,turn(a+(j%2?1:-1)*1.12,length)),8.93*(1-.619*f),.7,tint(blade,k*range(.668,1.26)));
    }
  }
}

for(;slot<16;slot++) {
  if(slot<8) bough();
  else grass();
}

// Dilation of the RGB border keeps filtered foliage clear of black seams.
for(let i=0;i<pixels.length;i+=4) {
  if(pixels[i+3]) continue;
  let edge=-1;
  for(const delta of [4,-4,width*4,-width*4]) if(pixels[i+delta+3]) edge=i+delta;
  for(let c=0;c<3;c++) pixels[i+c]=edge<0?[63,81,43][c]:pixels[edge+c];
}
execFileSync('magick',['-size',width+'x'+width,'-depth','8','rgba:-','-strip',
  'png32:games/foreshore/assets/flora.png'],{input:pixels});
