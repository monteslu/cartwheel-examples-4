export const name = 'fsstock';
export const params = { still: {texture:true,wrap:'clamp',filter:'linear',mipmaps:false}, shutter:'vec4' };

// The window target sees one exposure. The scene target stores linear
// colour, including highlights above 1. The display and all HUD text
// remain sharp. Only the approach of nearby ground opens the shutter.
export function surface({ TSL, p, caster }) {
  if(caster) return {};
  const { vec2, vec3, vec4, positionGeometry, varying, texture, dot, abs,
    max, min, clamp, smoothstep, mix } = TSL;
  const xy=varying(positionGeometry).xy.toVar();
  const uv=xy.mul(vec2(.5,-.5)).add(.5).toVar();
  const frame=texture(p.still,uv).toVar();
  const d=uv.sub(p.shutter.xy);
  const side=smoothstep(.04,.406,abs(d.x));
  const ground=smoothstep(.015,.518,d.y);
  const mask=max(ground.mul(.378),side.mul(.812)).mul(ground.mul(.724).add(.276));
  const motion=d.mul(mask).mul(p.shutter.z).mul(frame.a).toVar();
  let total=frame.rgb;
  let count=TSL.float(1);
  for(let k=1;k<=5;k++) {
    const u=motion.mul(k/5);
    const a=texture(p.still,uv.add(u)).toVar();
    const b=texture(p.still,uv.sub(u)).toVar();
    const w=1-.32*(k/5)**2;
    total=total.add(a.rgb.mul(a.a).add(b.rgb.mul(b.a)).mul(w));
    count=count.add(a.a.add(b.a).mul(w));
  }
  // Light scatters around the solar disc and the twin headlamps. Sample
  // two staggered radii, keeping the low-contrast verge out of the halo.
  const ring=(x,y) => {
    const sample=texture(p.still,uv.add(vec2(x/1920,y/1080))).rgb;
    return max(0,sample.sub(.693));
  };
  const near=ring(-3,2).add(ring(3,-2)).add(ring(-2,-3)).add(ring(2,3));
  const far=ring(1,-8).add(ring(-1,8)).add(ring(-8,-1)).add(ring(8,1));
  const light=total.div(count).add(near.mul(.047)).add(far.mul(.017)).mul(p.shutter.w);
  const luma=dot(light,vec3(.2126,.7152,.0722));
  const grade=mix(vec3(.862,.949,1.071),vec3(1.058,1.031,.978),smoothstep(.023,.22,luma));
  const corner=dot(xy,xy).mul(.091).oneMinus();
  const exposed=max(0,light.mul(grade).sub(.0013)).mul(corner);
  const high=max(0,exposed.sub(.712));
  const rolled=exposed.sub(high).add(high.div(high.mul(3.37).add(1)));
  return { output:vec4(rolled,1) };
}
