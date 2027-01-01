import { crossHill } from './sbwind.mjs';
// Flexible grass and rigid debris share each patch. The root has zero
// travel, the knee bends less than the tip, and stones stay anchored.
export const name = 'sbblade';
const mask = { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: false };
export const params = {
  sun: 'vec3', wind: 'float', focus:'float', axisU: 'vec3', axisV: 'vec3',
  player: 'vec4', other: 'vec4', bike: mask, rival: mask,
  third: 'vec4', fourth: 'vec4', aqua: mask, gold: mask,
};

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { attribute, positionWorld, cameraPosition, dot, normalize, vec2, vec3, vec4,
    texture, smoothstep, max, clamp, pow, length } = TSL;
  const blade = attribute('plume', 'vec4');
  const at = base.position;
  const { gust, crosswind } = crossHill(TSL, at, p.wind);
  // Sink the tips into the distant sward before new strips enter view.
  // The fixed terrain mesh supplies the colour behind those tufts.
  const far = smoothstep(37, 62, length(cameraPosition.sub(at)));
  const position = at.add(vec3(gust, gust.mul(gust).mul(-.51), crosswind).mul(blade.w))
    .sub(vec3(0, far.mul(blade.w).mul(1.27), 0));
  // The same normalized shadow footprint falls on the strands and
  // the ground between them. Clamp to a clear border on the mask.
  function cast(origin, map) {
    const delta = positionWorld.sub(origin.xyz);
    const uv = vec2(dot(delta, p.axisU), dot(delta, p.axisV)).mul(0.22).add(0.5);
    const alpha = texture(map, clamp(uv, 0.003, 0.997)).w;
    return alpha.mul(origin.w).mul(smoothstep(4, 25, dot(delta, delta)).oneMinus());
  }
  const occlusion = (a) => vec3(1, 0.94, 0.63).mul(a).oneMinus();
  const shade = occlusion(cast(p.player, p.bike)).mul(occlusion(cast(p.other, p.rival)))
    .mul(occlusion(cast(p.third, p.aqua))).mul(occlusion(cast(p.fourth, p.gold)));
  const eye = normalize(cameraPosition.sub(positionWorld));
  const rim = pow(max(0, dot(eye.negate(), p.sun)), 4);
  const transmission = smoothstep(0, 0.13, blade.w).mul(rim);
  const edge = vec3(1, 0.88, 0.34).mul(transmission).add(1);
  const color = blade.xyz.mul(edge).mul(shade);
  const range = length(cameraPosition.sub(positionWorld));
  const mask = p.focus.mul(smoothstep(0, 25, range).oneMinus()).oneMinus();
  return { position, output: vec4(color.mul(base.color.rgb).add(base.emissive), mask) };
}
