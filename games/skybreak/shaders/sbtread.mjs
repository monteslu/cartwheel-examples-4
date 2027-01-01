// One surface for the track and its shoulders. The same lateral and
// longitudinal distances meet on both sides of a worn edge, even in
// a switchback. All distances passed by the mesh are in metres.
export const name = 'sbtread';
import { meadow, relief } from './sbground.mjs';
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
  const { grass: cover, stems } = meadow(ctx);
  // Moss spreads unevenly across exposed ground. Bright overlapping
  // blades and the larger pieces of aggregate survive the blend last.
  const boundary = land.z.add(broad.x.mul(0.17)).add(folds.y.mul(0.25))
    .add(scuffs.z.mul(0.18)).add(sand.x.mul(0.084)).add(land.w.mul(0.13)).sub(0.045)
    .add(stems.g.mul(0.31)).sub(grit.r.mul(0.25));
  const veil = smoothstep(-0.205, 0.09, boundary).toVar();
  const grass = smoothstep(-0.065, 0.047, boundary).toVar();
  const wear = smoothstep(-0.29, 0.035, land.z.add(scuffs.w.mul(0.15)));
  const clay = grit.mul(mix(vec3(1.79, 1.85, 1.77), vec3(0.86, 0.94, 0.74), wear))
    .mul(mix(vec3(1, 1, 1), vec3(0.65, 1.23, 0.6), veil))
    .mul(folds.z.mul(0.27).add(broad.y.mul(0.41)).add(sand.z.mul(0.29)).add(1.04));
  const albedo = mix(clay, cover, grass).toVar();

  const reliefClay = grit.r.mul(.029).add(sand.w.mul(.0024)).add(scuffs.x.mul(.009)).add(folds.z.mul(.021));
  return relief(ctx, albedo, mix(reliefClay, stems.g.mul(.051), grass), .033);
}
