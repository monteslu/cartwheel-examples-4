// One surface for the track and its shoulders. The same lateral and
// longitudinal distances meet on both sides of a worn edge, even in
// a switchback. All distances passed by the mesh are in metres.
export const name = 'sbtread';
import { meadow, relief } from './sbground.mjs';
import { params as landParams } from './sbground.mjs';
export const params = { ...landParams, contact: 'vec4', roll: 'vec4' };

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
  // Clay dries from the edges of the channel inwards. Drainage
  // changes direction and width independently of the high spots.
  const { dot, dFdx, dFdy, max, abs, floor, fract, clamp } = TSL;
  const drift = noise(vec2(q.x.mul(.81), q.y.mul(.17))).toVar();
  const wash = noise(vec2(q.x.mul(6.83), q.y.mul(1.14)).add(drift.xz.mul(1.32)));
  const line = q.x.add(drift.w.mul(.25)).add(folds.y.mul(.081)).add(scuffs.z.mul(.024));
  const press = smoothstep(.012, .107, abs(line)).oneMinus().toVar();
  const silt = smoothstep(-.26, .41, wash.z.add(broad.x.mul(1.3)).add(scuffs.y.mul(.44))
    .sub(grit.r.mul(1.33)).add(press.mul(.31))).toVar();
  const streak = noise(vec2(line.mul(74), q.y.mul(7.61)).add(scuffs.xy.mul(.23)));
  const furrow = streak.x.add(streak.y.mul(.47)).mul(press).toVar();
  const bed = grit.mul(mix(vec3(1.61, 1.92, 2.17), vec3(.74, .92, .78), wear))
    .mul(mix(vec3(1, 1, 1), vec3(.65, 1.23, .6), veil))
    .mul(folds.z.mul(.27).add(broad.y.mul(.41)).add(sand.z.mul(.29)).add(1.1))
    .mul(mix(vec3(1.1, 1.08, 1), vec3(.63, .71, .81), silt))
    .mul(furrow.mul(.39).add(1)).toVar();
  // Two populations of angular, partially buried chips. The field
  // gives each piece its shape, offset, orientation and mineral.
  // Shrink the relief with the pixel footprint as it recedes.
  const dx = dFdx(q), dy = dFdy(q);
  const footprint = TSL.sqrt(max(dot(dx, dx), dot(dy, dy))).toVar();
  const fracture = (st, scale) => {
    const pos = st.mul(scale).add(folds.zx.mul(.53)).add(scuffs.yw.mul(.19)).toVar();
    const r = texture(p.field, floor(pos).add(.5).div(256)).level(0).toVar();
    const local = fract(pos).sub(.5).sub(r.xy.sub(.5).mul(.48)).toVar();
    const a = r.w.mul(2).sub(1);
    const u = local.x.add(a.mul(local.y).mul(.71)).toVar();
    const v = local.y.sub(a.mul(local.x).mul(.64)).mul(r.z.mul(.76).add(1)).toVar();
    const bevel = max(max(abs(u), abs(v)), abs(u).mul(.79).add(abs(v).mul(.66)));
    const radius = r.z.mul(.127).add(.066).mul(folds.x.mul(.62).add(1));
    const edge = radius.sub(bevel).add(sand.y.mul(.048)).toVar();
    const visible = smoothstep(.093, .34, footprint.mul(scale)).oneMinus()
      .mul(smoothstep(.21, .43, r.w.add(wash.y.mul(.66)).sub(press.mul(.29)))).toVar();
    const area = smoothstep(-.03, .036, edge).mul(visible).toVar();
    const crevice = smoothstep(-.11, -.01, edge).mul(visible).sub(area).toVar();
    const height = clamp(edge.mul(.89).add(.019), 0, .118).mul(visible).div(scale);
    const hue = mix(vec3(.086, .058, .039), vec3(.54, .453, .347), r.x.mul(r.y).add(r.z.mul(.29)));
    return { area, crevice, height, hue };
  };
  const coarse = fracture(vec2(q.x.sub(q.y.mul(.27)), q.y.add(q.x.mul(.27))), 6.13);
  const fines = fracture(vec2(q.x.add(q.y.mul(.83)), q.y.sub(q.x.mul(.83))), 13.61);
  const stone = mix(bed, fines.hue, fines.area.mul(.74)).mul(fines.crevice.mul(-.34).add(1));
  const clay = mix(stone, coarse.hue, coarse.area.mul(.82))
    .mul(coarse.crevice.mul(-.53).add(1)).toVar();
  // Ambient occlusion belongs to the rut itself, even in a banked
  // turn or on a slope too steep for a floating transparent decal.
  const r = q.sub(p.contact.xy);
  const cross = r.x.mul(p.roll.y).sub(r.y.mul(p.roll.x));
  const along = r.x.mul(p.roll.x).add(r.y.mul(p.roll.y));
  const tread = cross.mul(cross).mul(147);
  const tyre = (offset) => {
    const d = along.sub(offset);
    return TSL.exp(tread.add(d.mul(d).mul(28)).negate());
  };
  const centre = along.sub(.17);
  const occlude = TSL.exp(cross.mul(cross).mul(-6.1).sub(centre.mul(centre).mul(1.47)));
  const near = tyre(-.433).add(tyre(p.roll.z).mul(p.contact.w));
  const ambient = occlude.mul(.385).add(near.mul(.664)).mul(p.contact.z);
  const albedo = mix(clay, cover, grass).mul(TSL.max(.094, ambient.oneMinus())).toVar();

  const reliefClay = grit.r.mul(.026).add(sand.w.mul(.0024)).add(scuffs.x.mul(.009))
    .add(folds.z.mul(.021)).add(furrow.mul(.006)).sub(press.mul(.013))
    .add(coarse.height).add(fines.height).sub(silt.mul(.005));
  const specular = mix(silt.mul(.045).add(.021), .033, grass);
  return relief(ctx, albedo, mix(reliefClay, stems.g.mul(.051), grass), specular);
}
