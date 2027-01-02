export const name = 'fsshadow';
export const params = { sun: 'vec3', lightAt: 'vec3' };
export const localLight = {
  ...params, crossU: 'vec3', crossV: 'vec3', squall: 'vec2',
  depths: { texture: true, wrap:'clamp', filter:'linear', mipmaps:false },
};
export const lighting = {
  ...localLight, skyline: { texture: true, wrap:'clamp', filter:'linear', mipmaps:false },
};

// Linear depth in two colour channels keeps sub-centimetre detail on
// targets without filterable floating-point render textures. At a
// silhouette the linear combination of both channels still interpolates.
export function surface({ TSL, p, caster }) {
  if (caster) return {};
  const { dot, vec4, positionWorld, floor, fract, clamp } = TSL;
  const z = clamp(dot(positionWorld.sub(p.lightAt),p.sun).div(96).add(.5),0,1).mul(255);
  return { output: vec4(floor(z).div(255), fract(z), 0, 1) };
}

export function sunlight({ TSL, p }, bias, penumbra = false, reach = 96, height = 1536) {
  const { positionWorld, clamp, dot, texture, abs, vec2, max, smoothstep } = TSL;
  const w = positionWorld.sub(p.lightAt).toVar();
  const depth = dot(w,p.sun).div(reach).add(.5);
  const x = dot(w,p.crossU);
  const y = dot(w,p.crossV);
  const uv = vec2(x,y).add(.5).toVar();
  const shade = (u,v,radius=1) => {
    const light = texture(p.depths,uv.add(vec2(u/3072,v/height).mul(radius))).toVar();
    // Outside a silhouette the clear texels carry neither depth nor
    // coverage. Undo the filtering by coverage before the depth test.
    const z = light.r.add(light.g.div(255)).div(max(.001,light.a));
    const distance = z.sub(depth).mul(reach).toVar();
    const amount = smoothstep(bias,bias+.042,distance).mul(light.a).toVar();
    return {amount, distance};
  };
  let blocked;
  if(penumbra) {
    // The sun subtends half a degree. In the road receiver, sample a
    // neighbourhood for blocker distance before filtering the edge.
    // A wheel touching the seal stays sharp and a long rail shadow
    // falls out of focus a little further down the slope.
    const middle=shade(0,0);
    let weight=middle.amount;
    let stretch=middle.amount.mul(clamp(middle.distance,0,9));
    for (const [x,y] of [[-1.72,-1],[1,-1.72],[1.72,1],[-1,1.72]]) {
      const tap=shade(x,y);
      weight=weight.add(tap.amount);
      stretch=stretch.add(tap.amount.mul(clamp(tap.distance,0,9)));
    }
    const span=stretch.div(weight.add(.32)).mul(.509).add(.943).toVar();
    let sum=middle.amount.mul(1.5);
    for(let i=0;i<14;i++){
      const a=i*2.39996323, r=Math.sqrt((i+.45)/14);
      sum=sum.add(shade(Math.cos(a)*r,Math.sin(a)*r,span).amount);
    }
    blocked=sum.div(15.5);
  } else {
    blocked=shade(-.47,-.31).amount.add(shade(.47,.31).amount)
      .add(shade(.31,-.47).amount).add(shade(-.31,.47).amount).mul(.25);
  }
  const edge = max(abs(x),abs(y));
  const fade = smoothstep(.383,.498,edge).oneMinus();
  // The harbour has a fixed light volume. On the road, keep contact
  // detail in the near map and blend into a second map that reaches
  // the tops of the suspension towers and the opposite cut face.
  if (reach === 96) {
    const z = dot(w,p.sun).div(320).add(.5);
    const coord = vec2(x,y).div(5).add(.5).toVar();
    const taps=[[-.63,.2],[.59,-.23],[.16,.68],[-.18,-.71],
      [1.22,.5],[-1.28,-.55],[-.52,1.26],[.56,-1.25]];
    let soft=TSL.float(0),distant=TSL.float(0);
    for(const [a,b] of taps) {
      const tap=texture(p.skyline,coord.add(vec2(a/3072,b/1536))).toVar();
      const d=tap.r.add(tap.g.div(255)).div(max(.001,tap.a)).sub(z).mul(320).toVar();
      soft=soft.add(smoothstep(.159,.326,d).mul(tap.a));
      distant=distant.add(smoothstep(39,47,d).mul(tap.a));
    }
    const horizon=smoothstep(1.87,2.48,edge).oneMinus()
      .mul(smoothstep(.411,.492,abs(z.sub(.5))).oneMinus()).div(taps.length);
    const centre=fade.mul(smoothstep(.394,.492,abs(depth.sub(.5))).oneMinus());
    const near=max(blocked,distant.mul(horizon));
    const shadow=TSL.mix(soft.mul(horizon),near,centre);
    return shadow.oneMinus().mul(p.squall.x.mul(.811).oneMinus());
  }
  return blocked.mul(fade).oneMinus().mul(p.squall.x.mul(.811).oneMinus());
}
