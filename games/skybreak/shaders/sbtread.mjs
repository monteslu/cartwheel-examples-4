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
  const lanes = attribute('lanes', 'vec2');
  const q = land.xy;
  const noise = (st) => texture(p.field, st.div(256)).sub(0.5).toVar();
  const broad = noise(q.mul(vec2(0.69, 0.36)));
  const folds = noise(q.mul(vec2(3.4, 2.7)).add(broad.xy));
  const scuffs = noise(q.mul(vec2(16, 11)).add(folds.yw));
  const sand = noise(q.mul(71.5));
  const drift = noise(vec2(q.x.mul(.81), q.y.mul(.17)));
  const wash = noise(vec2(q.x.mul(6.83), q.y.mul(1.14)).add(drift.xz.mul(1.32)));
  const warp = drift.xw.mul(.42).add(broad.zw.mul(.15)).add(folds.xy.mul(.019));
  // Blend rock flour with disturbed gravel. The two projections have
  // different directions, scales and displacement fields.
  const dirtA = texture(p.earth, q.mul(vec2(.54, .48)).add(warp)).rgb;
  const dirtB = texture(p.earth, vec2(q.x.mul(.89).add(q.y.mul(.45)),
    q.y.mul(.83).sub(q.x.mul(.45))).add(drift.yz.mul(.67)).add(broad.yx.mul(.19))).rgb;
  const chips = texture(p.earth, vec2(q.y.mul(.337).add(q.x.mul(.158)),
    q.x.mul(.337).sub(q.y.mul(.158))).add(drift.zx.mul(.54))).rgb;
  // Select patches of each grade of aggregate. Bleached seams run
  // through the clay and break up on the scale of the coarse gravel.
  const quarry = smoothstep(.12, .55, wash.y.add(drift.z.mul(.87)).add(scuffs.x.mul(.32)));
  const base = mix(dirtA, dirtB, smoothstep(-.22, .36, folds.w.add(broad.x.mul(.84))));
  const grit = mix(base, chips, quarry.mul(.88)).toVar();
  const { grass: cover, stems } = meadow(ctx);
  // One pair of surveyed wheel lines per station, including the
  // merge. Signed distance to either channel remains continuous as
  // a second one opens. Smooth only their influence on the dirt.
  const { dot, dFdx, dFdy, max, min, abs, floor, fract, clamp } = TSL;
  const edge = vec2(q.x).sub(lanes).add(wash.w.mul(.033)).add(scuffs.z.mul(.018));
  const gap = min(abs(edge.x),abs(edge.y)).toVar();
  const line = gap.add(sand.x.mul(.012)).toVar();
  const pinch = drift.x.mul(.043).add(wash.y.mul(.058)).add(.117);
  const press = smoothstep(.017, pinch, line).oneMinus().toVar();
  const lip = smoothstep(.013,.087,abs(line.sub(pinch))).oneMinus().toVar();
  const packed = smoothstep(.049,.231,line.add(scuffs.x.mul(.062))).oneMinus().toVar();
  // Strands of moss break up the margin between clay and grass.
  const boundary = land.z.add(broad.x.mul(.177)).add(folds.y.mul(.29))
    .add(scuffs.z.mul(.17)).add(sand.x.mul(.103)).add(land.w.mul(.129)).sub(.031)
    .add(stems.g.mul(.339)).sub(grit.r.mul(.29))
    .sub(press.mul(.128)).sub(packed.mul(.027));
  const veil = smoothstep(-.189,.068,boundary).toVar();
  const grass = smoothstep(-.055,.035,boundary).toVar();
  const wear = smoothstep(-.31,.072,land.z.add(scuffs.w.mul(.15))).toVar();
  // Rain opens the clay where a rear tyre has skidded. Sand and
  // tiny flakes of mica settle between the lips of the channel.
  const silt = smoothstep(-.27,.39,wash.z.add(drift.y.mul(1.38)).add(scuffs.y.mul(.44))
    .sub(grit.r.mul(1.36)).add(press.mul(.32))).toVar();
  const scratch = x => noise(vec2(x.mul(96), q.y.mul(5.87)).add(scuffs.xy.mul(.28)).add(folds.zy.mul(.32)));
  const score = mix(scratch(edge.x), scratch(edge.y),
    smoothstep(-.036, .036, abs(edge.x).sub(abs(edge.y))));
  const furrow = score.x.add(score.y.mul(.38)).mul(packed).toVar();
  const ridges = smoothstep(.062,.37, score.z.add(furrow.mul(.32)))
    .mul(lip).mul(smoothstep(-.25,.27,wash.z.add(folds.x)));
  const bleached = smoothstep(-.28,.43,drift.w.add(broad.x.mul(.71)).sub(silt.mul(.34)));
  const chalk = mix(vec3(1.29,1.51,1.81), vec3(1.88,2.33,2.65), bleached);
  const damp = mix(vec3(1,1,1), vec3(.46,.55,.61), silt);
  const earth = grit.mul(mix(chalk,vec3(.59,.77,.67),wear));
  // Shadows deepen inside the rut. The raised, crumbling lip dries
  // first. Leave earth exposed on top of the moss at the margin.
  const dust = sand.z.mul(.46).add(scuffs.x.mul(.38)).add(folds.z.mul(.33)).add(broad.y.mul(.38));
  // Fine grains settle in the deepest part of a wet rut. Mix
  // the two samples in course metres so even a long sight down
  // the channel never reveals a repeating patch of sand.
  const granules = noise(vec2(q.x.mul(265).add(q.y.mul(102)), q.y.mul(192).sub(q.x.mul(87)))
    .add(scuffs.wz.mul(3.6)).add(sand.xz.mul(.47)));
  const powder = noise(vec2(q.y.mul(516).sub(q.x.mul(126)), q.x.mul(488).add(q.y.mul(314)))
    .add(folds.zx.mul(17.3)).add(sand.yx.mul(1.97)));
  const speck = granules.x.add(powder.y.mul(.73)).add(sand.y.mul(.18)).toVar();
  const exposed = smoothstep(.16, .48, speck.add(scuffs.w.mul(.21))
    .sub(silt.mul(.077))).toVar();
  const cleft = smoothstep(.19,.51,granules.w.sub(powder.x.mul(.43)).sub(sand.x.mul(.38)));
  const crust = speck.mul(.43).add(exposed.mul(.51)).sub(cleft.mul(.24)).add(1);
  const compact = mix(earth,earth.mul(.62).add(vec3(.071,.039,.023)),press.mul(.71));
  const bed = compact.mul(crust).mul(mix(vec3(1,1,1),vec3(.62,1.03,.53),veil)).mul(damp)
    .mul(dust.add(1.023)).mul(furrow.mul(.49).add(ridges.mul(.57))
      .add(lip.mul(.093)).sub(press.mul(.23)).add(1)).toVar();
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
    const radius = r.z.mul(.131).add(.056).mul(folds.x.mul(.61).add(1)).mul(lip.mul(.29).add(1));
    const edge = radius.sub(bevel).add(sand.y.mul(.048)).toVar();
    const visible = smoothstep(.093, .34, footprint.mul(scale)).oneMinus()
      .mul(smoothstep(.26,.52,r.w.add(wash.y.mul(.73)).add(lip.mul(.17)).sub(packed.mul(scale > 10 ? .19 : .52)))).toVar();
    const area = smoothstep(-.03, .036, edge).mul(visible).toVar();
    const crevice = smoothstep(-.11, -.01, edge).mul(visible).sub(area).toVar();
    const height = clamp(edge.mul(.89).add(.019), 0, .118).mul(visible).div(scale);
    const hue = mix(vec3(.086, .058, .039), vec3(.431,.359,.287), r.x.mul(r.y).add(r.z.mul(.29)));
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

  const reliefClay = grit.r.mul(.034).add(sand.w.mul(.0031)).add(scuffs.x.mul(.012))
    .mul(press.mul(-.55).add(1)).add(folds.z.mul(.021)).add(furrow.mul(.0071))
    .add(ridges.mul(.007)).add(lip.mul(.009)).sub(press.mul(.015))
    .add(coarse.height).add(fines.height).sub(silt.mul(.005))
    .add(exposed.mul(.0009)).add(granules.z.mul(.0018)).add(powder.w.mul(.00083)).sub(cleft.mul(.0011));
  const specular = mix(silt.mul(press.mul(.065).add(.039)).add(.018), .033, grass);
  return relief(ctx, albedo, mix(reliefClay, stems.g.mul(.051), grass), specular);
}
