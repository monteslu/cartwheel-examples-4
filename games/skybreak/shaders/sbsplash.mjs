// A sunward rim and a second caustic on the opposite side of the drop.
// The same batch carries soft clouds of much smaller suspended droplets.
export const name = 'sbsplash';
export const params = {
  field: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  light: 'vec2',
};

export function surface({ TSL, p, caster }) {
  if (caster) return {};
  const { attribute, vec4, dot, smoothstep, mix, texture, max, pow } = TSL;
  const shade = attribute('droplet', 'vec4');
  const radial = attribute('kernel', 'vec4');
  const d = dot(radial.xy, radial.xy).toVar();
  const reflect = dot(radial.xy, p.light);
  const rim = smoothstep(0.064, 0.86, d);
  const sun = pow(max(0, reflect), 4).mul(2.8);
  const glint = rim.mul(0.29).add(0.71).add(sun).sub(reflect.mul(0.67));
  const grains = texture(p.field, radial.xy.mul(0.009).add(radial.ww)).r;
  const mist = smoothstep(0.01, 1, d).oneMinus().mul(grains.mul(0.59).add(0.71));
  const drop = smoothstep(0.35, 1, d).oneMinus();
  const opacity = mix(drop, mist, radial.z).mul(shade.a);
  const lit = shade.rgb.mul(mix(glint, TSL.float(1), radial.z));
  return { output: vec4(lit, opacity) };
}
