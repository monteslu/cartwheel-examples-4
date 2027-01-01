// One surface for the track and its shoulders. The same lateral and
// longitudinal distances meet on both sides of a worn edge, even in
// a switchback. All distances passed by the mesh are in metres.
export const name = 'sbtread';
import { relief } from './sbground.mjs';
export { params } from './sbground.mjs';

export function surface(ctx) {
  const { TSL, p, caster } = ctx;
  if (caster) return {};
  const { attribute, vec2, vec3, mix, smoothstep, texture } = TSL;
  const land = attribute('tread', 'vec4');
  const q = land.xy;
  const noise = (st) => texture(p.field, st.div(256)).sub(0.5).toVar();
  const broad = noise(q.mul(vec2(0.69, 0.36)));
  const folds = noise(q.mul(vec2(3.4, 2.7)).add(broad.xy));
  const scuffs = noise(q.mul(vec2(16, 11)).add(folds.yw));
  const sand = noise(q.mul(71.5));
  const warp = broad.zw.mul(0.34).add(folds.xy.mul(0.047));
  // Blend rock flour with disturbed gravel. The two projections have
  // different directions, scales and displacement fields.
  const dirtA = texture(p.earth, q.mul(vec2(0.49, 0.38)).add(warp)).rgb;
  const dirtB = texture(p.earth, vec2(q.x.mul(0.92).add(q.y.mul(0.34)),
    q.y.mul(0.96).sub(q.x.mul(0.34))).add(broad.yx.mul(0.46))).rgb;
  const grit = mix(dirtA, dirtB, smoothstep(-0.4, 0.52, folds.w.add(broad.x.mul(0.65)))).toVar();
  const leavesA = texture(p.sod, q.mul(vec2(0.235, 0.211)).add(warp.mul(0.64))).rgb;
  const leavesB = texture(p.sod, vec2(q.y.mul(0.36).sub(q.x.mul(0.28)),
    q.x.mul(0.36).add(q.y.mul(0.28))).add(broad.zy.mul(0.15))).rgb;
  const turf = mix(leavesA, leavesB, smoothstep(-0.38, 0.38, broad.y.add(folds.x))).toVar();
  // Moss spreads unevenly across exposed ground. Bright overlapping
  // blades and the larger pieces of aggregate survive the blend last.
  const boundary = land.z.add(broad.x.mul(0.17)).add(folds.y.mul(0.25))
    .add(scuffs.z.mul(0.18)).add(sand.x.mul(0.084)).add(land.w.mul(0.13)).sub(0.045)
    .add(turf.g.mul(0.31)).sub(grit.r.mul(0.25));
  const veil = smoothstep(-0.205, 0.09, boundary).toVar();
  const grass = smoothstep(-0.065, 0.047, boundary).toVar();
  const dry = smoothstep(-0.32, 0.4, broad.w.add(folds.x.mul(0.6))).toVar();
  const vegetation = turf.mul(mix(vec3(0.74, 0.88, 0.63), vec3(1.24, 1.08, 0.7), dry)).mul(p.grass);
  const wear = smoothstep(-0.29, 0.035, land.z.add(scuffs.w.mul(0.15)));
  const clay = grit.mul(mix(vec3(1.79, 1.85, 1.77), vec3(0.86, 0.94, 0.74), wear))
    .mul(mix(vec3(1, 1, 1), vec3(0.65, 1.23, 0.6), veil))
    .mul(folds.z.mul(0.27).add(broad.y.mul(0.41)).add(sand.z.mul(0.29)).add(1.04));
  const albedo = mix(clay, vegetation, grass).toVar();

  const height = mix(grit.r.mul(0.029), turf.g.mul(0.063), grass)
    .add(sand.w.mul(0.0024)).add(scuffs.x.mul(0.009)).add(folds.z.mul(0.021));
  return relief(ctx, albedo, height, 0.036);
}
