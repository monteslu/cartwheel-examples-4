import { sprig, windOffset } from './sbwind.mjs';
import { solarDepth } from './sbpost.mjs';

// A depth pass for the living surfaces and the chips at their feet.
export const name = 'sbcanopy';
export const params = { sun: 'vec3', wind: 'float', grove: 'vec4' };

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const blade = sprig(TSL, true);
  const position = base.position.add(windOffset(TSL, base.position, p.wind, blade.w));
  return { position, output: solarDepth(TSL, p) };
}
