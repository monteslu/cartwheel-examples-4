// Broad light panels reflected in the curved lacquer and polished brass.
// Work in view space so the specular edges move as the knights turn.
export const name = 'enamel';
export const params = { studio: 'vec4' };
export function surface({TSL, p, base, caster}) {
  if (caster) return {};
  const {attribute, normalize, reflect, positionView, normalView, abs, dot, vec3, smoothstep, pow, max, mix} = TSL;
  const color = attribute('color','vec3');
  const v = normalize(positionView.negate()).toVar();
  const n = normalize(normalView).toVar();
  const r = reflect(v.negate(), n).toVar();
  const edge = pow(abs(dot(n, v)).clamp(0,1).oneMinus(), 3);
  const key = smoothstep(.72,.98,dot(r,normalize(p.studio.xyz)));
  const strip = smoothstep(.035,.12,abs(r.x.add(.70).add(r.y.mul(.18)))).oneMinus()
    .mul(smoothstep(-.26,.42,r.y));
  const rim = smoothstep(.68,.96,r.x).mul(smoothstep(-.9,.2,r.y));
  const light = vec3(1,.82,.54).mul(key.mul(.78).add(strip.mul(1.58)))
    .add(vec3(.38,.74,1).mul(rim.mul(1.2).add(edge.mul(.65))));
  const intensity = max(color.x,max(color.y,color.z));
  const sheen = light.mul(mix(vec3(.22),color,.70)).mul(smoothstep(.03,.42,intensity));
  const radiance = color.mul(smoothstep(1.65,3.1,intensity)).mul(.85);
  return {emissive:base.emissive.add(sheen).add(radiance)};
}
