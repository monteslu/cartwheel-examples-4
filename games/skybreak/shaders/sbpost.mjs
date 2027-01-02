// The wind and impacts have already displaced these vertices.
export const name = 'sbpost';
export const params = { sun: 'vec3', grove: 'vec4' };

// Split the distance along the sun ray into coarse and fine parts.
// Linear reconstruction also works across a bilinear sample.
export function solarDepth(TSL, p) {
  const { positionWorld, vec4, dot, floor, fract } = TSL;
  const range = dot(positionWorld.sub(p.grove.xyz), p.sun)
    .mul(1 / 64)
    .add(0.5)
    .mul(255);
  return vec4(floor(range).div(255), fract(range), 0, 1);
}

export function surface({ TSL, p, caster }) {
  if (caster) return {};
  return { output: solarDepth(TSL, p) };
}
