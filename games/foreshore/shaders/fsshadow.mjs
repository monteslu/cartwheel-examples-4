export const name = 'fsshadow';
export const params = { sun: 'vec3', lightAt: 'vec3' };
export const lighting = {
  ...params, crossU: 'vec3', crossV: 'vec3',
  depths: { texture: true, wrap:'clamp', filter:'linear', mipmaps:false },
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

export function sunlight({ TSL, p }, bias) {
  const { positionWorld, dot, texture, abs, vec2, max, smoothstep } = TSL;
  const w = positionWorld.sub(p.lightAt).toVar();
  const depth = dot(w,p.sun).div(96).add(.5);
  const x = dot(w,p.crossU);
  const y = dot(w,p.crossV);
  const uv = vec2(x,y).add(.5).toVar();
  const shade = (u,v) => {
    const light = texture(p.depths,uv.add(vec2(u/3072,v/1536)));
    const delta = light.r.add(light.g.div(255)).sub(depth).mul(96);
    return smoothstep(bias,bias+.056,delta).mul(light.a);
  };
  const blocked = shade(-.47,-.31).add(shade(.47,.31))
    .add(shade(.31,-.47)).add(shade(-.31,.47)).mul(.25);
  const fade = smoothstep(.383,.498,max(abs(x),abs(y))).oneMinus();
  return blocked.mul(fade).oneMinus();
}
