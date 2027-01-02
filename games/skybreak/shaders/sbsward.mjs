import { covered } from './sbsample.mjs';
// Long grass on the far folds. At a grazing angle the lens sees
// successive tips and stems even when the ground is a pixel wide.
import { crossHill, sprig } from './sbwind.mjs';
export const name = 'sbsward';
export const params = { sun: 'vec3', wind: 'float', focus: 'float', station: 'float', moisture: 'float' };

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { attribute, vec3, vec4, smoothstep, length, cameraPosition, positionWorld, normalize, dot, max, pow } = TSL;
  const leaf = covered(TSL, sprig(TSL));
  const stem = attribute('shoot', 'vec2');
  const at = base.position;
  const { gust, crosswind } = crossHill(TSL, at, p.wind);
  const offset = stem.x.sub(p.station);
  const view = length(cameraPosition.sub(at));
  // Each tile is nine stations long. Fade across two full tiles
  // at the horizon and blend into the fine grass beside the wheel.
  const far = smoothstep(57, 80, offset).oneMinus();
  const back = smoothstep(-26, -14, offset);
  const close = smoothstep(11, 28, view);
  const rise = far.mul(back).mul(close).mul(smoothstep(168, 224, view).oneMinus());
  const h = leaf.w.mul(rise);
  const sway = vec3(gust, gust.mul(gust).mul(-.62), crosswind);
  const position = at.add(sway.mul(h)).sub(vec3(0, rise.oneMinus().mul(leaf.w).mul(1.55), 0));
  const eye = normalize(cameraPosition.sub(positionWorld));
  const rim = pow(max(0,dot(eye.negate(),p.sun)), 3);
  const tint = vec3(.71,.65,.25).mul(rim.mul(stem.y).mul(smoothstep(0,.19,leaf.w))).add(1);
  const wash = vec3(.38,.223,.125).mul(p.moisture).oneMinus();
  const range = length(cameraPosition.sub(positionWorld));
  const mask = p.focus.mul(smoothstep(0, 25, range).oneMinus()).oneMinus();
  return { position, output: vec4(leaf.rgb.mul(tint).mul(wash).mul(base.color.rgb).add(base.emissive), mask) };
}
