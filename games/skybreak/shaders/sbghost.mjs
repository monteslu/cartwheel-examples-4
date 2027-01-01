// The personal best uses the rider's actual mesh and pedal cycle.
// Keep the lighter silhouette visible against both shadows and sky.
import { pedalCycle, frames } from './sbride.mjs';
export const name = 'sbghost';
export const tint = { sun: 'vec3', veil: 'float' };
export const params = { ...frames, ...tint };

export function ghost(ctx, moving) {
  if (ctx.caster) return {};
  const { TSL, p, base } = ctx;
  const { attribute, vec3, vec4, cameraPosition, positionWorld, varying, modelWorldMatrix,
    normalize, abs, clamp, max, dot, mix, pow } = TSL;
  const rig = moving ? pedalCycle(ctx, true)
    : { position: base.position, normal: attribute('facet', 'vec3') };
  const n = normalize(varying(modelWorldMatrix.mul(vec4(rig.normal, 0)).xyz));
  const view = normalize(cameraPosition.sub(positionWorld));
  const light = max(0, dot(n, p.sun)).mul(.65).add(n.y.mul(.17).add(.28));
  const rim = pow(clamp(abs(dot(view, n)).oneMinus(), 0, 1), 2);
  const color = mix(vec3(.012, .078, .147), vec3(.026, .65, .84), light);
  const surface = mix(color, vec3(.67, 1.22, 1.37), rim);
  return { position: rig.position, output: vec4(surface, p.veil.mul(rim.mul(.29).add(.34))) };
}
export const surface = ctx => ghost(ctx, true);
