// The atlas holds horizontal sprays above upright sedges. Lock the
// base of each stem and all bark to the ground. Use exactly this same
// vertex motion when projecting the shadow from either light camera.
export function sway({TSL,p,worldPosition,base,toLocal}) {
  const { vec3,attribute,sin,cos,fract,smoothstep,mix,clamp }=TSL;
  const uv=attribute('spray','vec2');
  const upright=smoothstep(.4998,.5002,uv.y);
  const leaf=smoothstep(1.96,1.99,uv.x).oneMinus();
  const sedge=smoothstep(1.003,1.07,uv.x);
  const start=mix(fract(uv.x.mul(4)),fract(uv.y.mul(4)).oneMinus(),upright);
  const root=mix(start,uv.y,sedge);
  const reach=clamp(root.sub(.003).mul(1.006),0,1);
  const flex=reach.mul(reach).mul(leaf);
  const pos=worldPosition;
  const t=p.squall.y;
  const wind=p.squall.x.mul(1.6).add(1);
  const gust=sin(pos.x.mul(.264).add(pos.z.mul(.113)).add(t.mul(2.09)));
  const puff=sin(pos.x.mul(.31).sub(pos.z.mul(.472)).add(pos.y.mul(.497)).add(t.mul(3.726)));
  const twist=cos(pos.z.mul(1.623).add(pos.y.mul(1.037)).add(t.mul(5.63)).sub(pos.x.mul(.917)));
  const force=gust.mul(.616).add(puff.mul(.42)).add(twist.mul(.139)).add(.74);
  const heath=smoothstep(1.71,1.76,uv.x);
  const distance=flex.mul(wind).mul(mix(.022,.014,upright)).mul(heath.mul(.574).oneMinus());
  const travel=vec3(force.negate(),twist.mul(.163).sub(force.mul(.219)),puff.mul(.435).add(force.mul(.271)));
  return base.position.add(toLocal(travel.mul(distance)));
}

// Needles separate into sprays on either side of the woody rib. Use
// local shoot coordinates for the gaps so they travel with the twig.
// Colour and both shadow maps discard the same fragments.
export function frondCoverage(TSL,p,uv,alpha) {
  const { vec2,attribute,fract,texture,smoothstep,abs,floor }=TSL;
  const local=fract(uv.mul(4));
  const tile=floor(uv.x.mul(4)).add(floor(uv.y.mul(4)).mul(4));
  const hanging=smoothstep(2,3,tile).mul(smoothstep(5,6,tile).oneMinus());
  const rim=abs(local.y.sub(.5).add(hanging.mul(.168)));
  const family=attribute('larch','vec3').z;
  const stem=vec2(local.x.sub(rim.mul(.639)).mul(12.53),local.y.mul(4.81));
  const gap=texture(p.grain,stem.add(vec2(family.mul(11.61),family.mul(37.27))).div(256));
  // Finer gaps follow the angle of the needles. The mipped grain fades
  // them out over distance, before the tips can break into flicker.
  const bristle=vec2(local.x.sub(rim.mul(.657)).mul(57.13),local.y.mul(11.67));
  const space=texture(p.grain,bristle.add(gap.rg.mul(1.37)).add(family.mul(39.231)).div(256));
  const edge=smoothstep(.008,.328,rim);
  const gapMask=smoothstep(.416,.97,gap.r.add(gap.a.mul(.234)));
  const fine=smoothstep(.476,.873,space.z.add(space.w.mul(.143)));
  const split=gapMask.add(fine.mul(.786)).mul(edge);
  const open=smoothstep(.4998,.5002,uv.y).oneMinus();
  const woody=smoothstep(1.003,1.07,uv.x);
  return alpha.sub(open.mul(split).mul(.972).mul(woody.oneMinus())).add(woody);
}
