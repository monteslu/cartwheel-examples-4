import { sprig, windOffset } from './sbwind.mjs';

// A depth pass for the living surfaces and the chips at their feet.
// Split the distance along the sun ray into coarse and fine parts.
// Their linear reconstruction also works across a bilinear sample.
export const name = 'sbcanopy';
export const params = { sun: 'vec3', wind: 'float', grove: 'vec4' };

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { positionWorld, vec4, dot, floor, fract } = TSL;
  const blade = sprig(TSL);
  const position = base.position.add(windOffset(TSL, base.position, p.wind, blade.w));
  const range = dot(positionWorld.sub(p.grove.xyz), p.sun)
    .mul(1 / 64)
    .add(0.5)
    .mul(255);
  return { position, output: vec4(floor(range).div(255), fract(range), 0, 1) };
}
