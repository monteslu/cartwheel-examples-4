// Carry the same projected silhouettes from the earth through the
// stems and onto a layer of moving water above the shadow receiver.
const mask = { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: false };
export const silhouettes = {
  axisU: 'vec3',
  axisV: 'vec3',
  player: 'vec4',
  other: 'vec4',
  bike: mask,
  rival: mask,
  third: 'vec4',
  fourth: 'vec4',
  aqua: mask,
  gold: mask,
};
export function riderShade(TSL, p, positionWorld) {
  const { dot, vec2, vec3, clamp, texture, smoothstep } = TSL;
  function cast(origin, map) {
    const delta = positionWorld.sub(origin.xyz);
    const uv = vec2(dot(delta, p.axisU), dot(delta, p.axisV)).mul(0.22).add(0.5);
    const alpha = texture(map, clamp(uv, 0.003, 0.997)).w;
    return alpha.mul(origin.w).mul(smoothstep(4, 25, dot(delta, delta)).oneMinus());
  }
  const occlusion = a => vec3(1, 0.94, 0.63).mul(a).oneMinus();
  return occlusion(cast(p.player, p.bike))
    .mul(occlusion(cast(p.other, p.rival)))
    .mul(occlusion(cast(p.third, p.aqua)))
    .mul(occlusion(cast(p.fourth, p.gold)));
}
