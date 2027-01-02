import { rosette } from './sbgrass.mjs';
import { solarDepth } from './sbpost.mjs';
export const name = 'sbgrassz';
export const params = { sun: 'vec3', wind: 'float', grove: 'vec4' };
export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { position } = rosette(TSL, p, base);
  return { position, output: solarDepth(TSL, p) };
}
