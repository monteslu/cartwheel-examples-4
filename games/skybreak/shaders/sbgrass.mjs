import { windOffset } from './sbwind.mjs';
import { covered } from './sbsample.mjs';
import { leafSurface, params as leafParams } from './sbblade.mjs';

export const name = 'sbgrass';
export const params = { ...leafParams };

// Each crown has its own inclination, spread, root height and light.
// Vary the blades independently within that frame. In particular the
// longest shoot and the windward leaf differ from one clump to the next.
export function rosette(TSL, p, base) {
  const { attribute, fract, dot, vec3, vec4 } = TSL;
  const leaf = attribute('leaf', 'vec4');
  const tuft = attribute('plant', 'vec4');
  const sweep = attribute('sweep', 'vec4');
  const salt = dot(tuft, vec4(73.04, 92.7, 41.1, 237.8));
  const seed = fract(salt).mul(leaf.w.mul(9.71).add(1.36)).add(leaf.w.mul(14.7));
  const change = fract(vec3(1.889, 2.173, 3.529).mul(seed)).sub(0.5);
  const flex = tuft.w.mul(leaf.z);
  const give = sweep.w.mul(0.91).oneMinus();
  const offset = change
    .mul(vec3(0.76, 0.52, 0.84))
    .mul(give)
    .add(sweep.xyz.mul(sweep.w));
  const at = base.position.add(offset.mul(flex));
  const position = at.add(windOffset(TSL, at, p.wind, flex.mul(0.82).mul(give)));
  const tips = change.x.mul(0.61).add(1).mul(leaf.y.mul(0.91).add(0.156));
  const hue = vec3(1, 0.97, 0.81).add(vec3(0.22, 0.093, -0.087).mul(change.y));
  const blade = vec4(tuft.rgb.mul(hue).mul(tips), flex);
  return { position, blade, side: leaf.x };
}

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { position, blade, side } = rosette(TSL, p, base);
  const { vec2, vec3, length, smoothstep, cameraPosition } = TSL;
  const far = smoothstep(26, 48, length(cameraPosition.sub(position)));
  const lowered = position.sub(vec3(0, far.mul(blade.w).mul(1.8), 0));
  return leafSurface(TSL, p, base, lowered, covered(TSL, blade), covered(TSL, vec2(side, 1)));
}
