import { lamps } from './fslamps.mjs';
export const name = 'fsdrizzle';
export const params = { ...lamps };

// A falling drop is a short exposure, the spray behind a tyre a plume
// of smaller drops. Both scatter the actual pair of oncoming beams.
export function surface({ TSL, p, caster }) {
  if (caster) return {};
  const {
    vec3,
    vec4,
    attribute,
    positionWorld,
    cameraPosition,
    abs,
    length,
    smoothstep,
    mix,
    max,
    cross,
    dot,
    clamp,
    normalize,
    pow,
  } = TSL;
  const drop = attribute('droplet', 'vec4');
  const mist = smoothstep(0.42, 0.93, drop.w);
  const radial = dot(drop.xy, drop.xy);
  const falloff = smoothstep(0.027, 0.99, radial).oneMinus();
  const arc = falloff.mul(falloff.mul(0.63).add(0.37));
  const cone = positionWorld.sub(p.bulb.xyz).toVar();
  const up = cross(p.forward, p.lateral);
  const ahead = max(0, dot(cone, p.forward));
  const lateral = abs(abs(dot(cone, p.lateral)).sub(p.bulb.w));
  const height = dot(cone, up).add(ahead.mul(0.061));
  const near = smoothstep(0.05, 1.24, ahead).mul(smoothstep(13, 32, ahead).oneMinus());
  const beam = smoothstep(0.06, 1.04, lateral.div(ahead.mul(0.273).add(0.241)))
    .oneMinus()
    .mul(smoothstep(0.13, 1, abs(height).div(ahead.mul(0.194).add(0.22))).oneMinus());
  const view = normalize(cameraPosition.sub(positionWorld));
  const facing = pow(max(0, dot(p.forward, view)), 5);
  const direct = beam.mul(near).mul(facing.mul(1.36).add(0.43)).mul(mist.mul(0.767).oneMinus());
  const cool = mix(vec3(0.59, 0.765, 0.914), vec3(0.373, 0.479, 0.564), mist);
  const glow = cool.add(vec3(1, 0.647, 0.28).mul(direct));
  const alpha = clamp(drop.z.mul(mix(falloff, arc, mist)).mul(direct.mul(0.23).add(1)), 0, 0.53);
  return { output: vec4(glow, alpha) };
}
