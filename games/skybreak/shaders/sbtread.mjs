// One surface for the track and its shoulders. The same lateral and
// longitudinal distances meet on both sides of a worn edge, even in
// a switchback. All distances passed by the mesh are in metres.
import { rainFinish } from './sbrainfilm.mjs';
export const name = 'sbtread';
import { strata } from './sbsoil.mjs';
import { meadow, relief, albedo as scan } from './sbground.mjs';
import { params as landParams } from './sbground.mjs';
export const params = {
  gravel: scan, fringe: scan, scree: scan,
  ...landParams, contact: 'vec4', roll: 'vec4', runoff: 'vec3',
  marks: 'vec2',
  ruts: { texture: true, wrap: 'clamp', filter: 'nearest', mipmaps: false },
  ponds: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
  deck: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
};

// Interpolate the rear contact, not a picture of the wheel. R/G
// encode a signed lateral position in millimetres, B the contact load,
// A the slide. The main tread and alternating side knobs cut different
// depths. A locked tyre pushes displaced dirt along both shoulders.
function treadRelief({ TSL, p }, q, sampleSize, grit, stones, bare) {
  const { Fn, vec2, vec3, texture, floor, fract, float, If, Loop, abs, max, min, mix, smoothstep } = TSL;
  return Fn(() => {
    const impression = vec3(0).toVar();
    const along = q.y.sub(p.marks.x).mul(64).sub(.5).toVar();
    const visible = sampleSize.lessThan(.14).and(along.greaterThanEqual(0)).and(along.lessThan(4095));
    If(visible, () => {
      const here = floor(along).add(.5).div(4096).toVar();
      const sub = fract(along).toVar();
      const fade = smoothstep(.053,.14,sampleSize).oneMinus()
        .mul(smoothstep(0,95,min(along,along.oneMinus().add(4094)))).toVar();
      const resolve = smoothstep(.009,.049,sampleSize).oneMinus().toVar();
      Loop(4, ({ i }) => {
        If(float(i).lessThan(p.marks.y), () => {
          const row = float(i).add(.5).mul(.25);
          const a = texture(p.ruts, vec2(here, row)).level(0).toVar();
          const b = texture(p.ruts, vec2(here.add(1/4096), row)).level(0).toVar();
          If(min(a.b, b.b).greaterThan(0), () => {
            const stamp = mix(a, b, sub).toVar();
            const x = stamp.r.mul(256).add(stamp.g).mul(255/1024).sub(32);
            const load = stamp.b.toVar(), slide = stamp.a.toVar();
            const across = q.x.sub(x).add(grit.x.mul(.005)).toVar();
            const radius = load.mul(.016).add(slide.mul(.083)).add(.029).toVar();
            const d = abs(across).div(radius).toVar();
            If(d.lessThan(2.4), () => {
              const phase = q.y.mul(14.3).add(d.mul(.26))
                .add(smoothstep(-.002,.002,across).mul(.5)).add(float(i).mul(.37));
              const side = smoothstep(.55,.77,d);
              const groove = abs(fract(phase.add(side.mul(.43))).sub(.5));
              const knob = smoothstep(.118,.23,groove.add(stones.y.mul(.034))).oneMinus()
                .mul(smoothstep(.48,.59,d).mul(smoothstep(.6,.71,d).oneMinus()).mul(-.8).add(1));
              const tooth = mix(mix(.39,knob,resolve), .91, slide);
              const pad = min(.86,sampleSize.mul(.42).div(radius));
              const r = d.add(stones.z.mul(.184)).toVar();
              const imprint = smoothstep(pad.negate().add(.76),pad.add(1.07),r).oneMinus();
              const lip = smoothstep(.03,pad.add(.40),abs(r.sub(1.13))).oneMinus();
              const press = load.mul(.83).add(.265).mul(fade)
                .mul(grit.y.mul(.39).add(stones.x.mul(.32)).add(.88)).mul(bare.mul(.75).add(.25));
              const bite = imprint.mul(tooth.mul(.68).add(.32)).mul(press);
              const ridge = lip.mul(press).mul(slide.mul(.62).add(.21));
              impression.assign(max(impression,vec3(bite,ridge,bite.mul(slide))));
            });
          });
        });
      });
    });
    return impression;
  })().toVar();
}

export function surface(ctx) {
  const { TSL, p, caster } = ctx;
  if (caster) return {};
  const { attribute, vec2, vec3, mix, smoothstep, texture } = TSL;
  const land = attribute('tread', 'vec4');
  const lanes = attribute('lanes', 'vec2');
  const q = land.xy;
  // The relief normal differentiates these samples. A linear ramp
  // changes slope abruptly at a texel centre, especially under the
  // 7x lens. Ease across the join on resolved grains. Retain the
  // original derivatives at distance for the anisotropic sampler.
  const sampleSize = TSL.max(TSL.length(TSL.dFdx(q)), TSL.length(TSL.dFdy(q))).toVar();
  const smoothGrain = smoothstep(.00067,.0043,sampleSize).oneMinus().toVar();
  const noise = (st) => {
    const part = TSL.fract(st.sub(.5)).toVar();
    const delta = smoothstep(0,1,part).sub(part);
    return texture(p.field, st.add(delta.mul(smoothGrain)).div(256)).sub(.5).toVar();
  };
  const broad = noise(q.mul(vec2(0.69, 0.36)));
  const folds = noise(q.mul(vec2(3.4, 2.7)).add(broad.xy));
  const scuffs = noise(q.mul(vec2(16, 11)).add(folds.yw));
  const sand = noise(vec2(q.x.mul(62.71).sub(q.y.mul(29.34)),q.x.mul(29.34).add(q.y.mul(62.71)))
    .add(folds.wy.mul(1.56)).add(scuffs.yz.mul(.18)));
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
  const { grass: cover, stems, turf } = meadow(ctx);
  // One pair of surveyed wheel lines per station, including the
  // merge. Signed distance to either channel remains continuous as
  // a second one opens. Smooth only their influence on the dirt.
  const { max, min, abs, floor, fract, clamp } = TSL;
  const edge = vec2(q.x).sub(lanes).add(wash.w.mul(.033)).add(scuffs.z.mul(.018));
  const gap = min(abs(edge.x),abs(edge.y)).toVar();
  const line = gap.add(sand.x.mul(.012)).toVar();
  const pinch = drift.x.mul(.043).add(wash.y.mul(.058)).add(.117);
  const drainage = noise(vec2(q.x.mul(.79),q.y.mul(.069)).add(drift.zw.mul(.14)));
  // A long-lived rut collects grit in dry hollows. Water and traffic
  // deepen the centre in exposed sections, leaving short interruptions.
  const traffic = smoothstep(-.43,.37,drainage.x.add(drift.y.mul(.91))
    .add(wash.y.mul(.49)).sub(land.w.mul(.16))).toVar();
  const press = smoothstep(.017, pinch, line).oneMinus().mul(traffic.mul(.58).add(.42)).toVar();
  const lip = smoothstep(.013,.087,abs(line.sub(pinch))).oneMinus().toVar();
  const packed = smoothstep(.049,.231,line.add(scuffs.x.mul(.062))).oneMinus().toVar();
  // Gravel banks up along the shoulder. In the softer cut, scattered
  // loose stones give way to fine clay pressed down by the rear wheel.
  // The path scan contains debris caught in grass, laid across the lip.
  const cut = strata(ctx, p.gravel, vec2(q.x.mul(.471).sub(q.y.mul(.164)),
    q.y.mul(.471).add(q.x.mul(.164))).add(broad.xy.mul(.039)));
  const flake = strata(ctx, p.scree, vec2(q.x.mul(.551).add(q.y.mul(.399)),
    q.y.mul(.551).sub(q.x.mul(.399))).add(drift.zw.mul(.093)));
  const verge = strata(ctx, p.fringe, vec2(q.x.mul(.944).sub(q.y.mul(.271)),
    q.y.mul(.944).add(q.x.mul(.271))).add(broad.wz.mul(.146)));
  const face = cut.patch, fall = flake.patch, edgeMat = verge.patch;
  const intrusion = edgeMat.a.sub(.411).mul(.45).add(edgeMat.g.sub(edgeMat.r).mul(.37));
  // Strands of moss break up the margin between clay and grass.
  const sod = smoothstep(1.42,3.87,land.w);
  const boundary = land.z.add(broad.x.mul(.213)).add(folds.y.mul(.32))
    .add(scuffs.z.mul(.17)).add(sand.x.mul(.103)).add(land.w.mul(.129)).sub(.031)
    .add(intrusion).add(stems.g.mul(.339)).sub(grit.r.mul(.29))
    .add(sod.mul(scuffs.x.mul(.22).add(stems.r.mul(.24)).sub(.024)))
    .add(drainage.z.mul(.107)).sub(press.mul(.102)).sub(packed.mul(.019));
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
  const mineral = noise(vec2(q.x.mul(1179).add(q.y.mul(358)),q.x.mul(387).sub(q.y.mul(1240)))
    .add(scuffs.wz.mul(7.1)).add(sand.xz.mul(.86)));
  const grain = mineral.x.mul(.48).add(mineral.w.mul(.81)).mul(smoothstep(.0004,.0016,sampleSize).oneMinus());
  const granules = noise(vec2(q.x.mul(265).add(q.y.mul(102)), q.y.mul(192).sub(q.x.mul(87)))
    .add(scuffs.wz.mul(3.6)).add(sand.xz.mul(.47)));
  const powder = noise(vec2(q.y.mul(516).sub(q.x.mul(126)), q.x.mul(488).add(q.y.mul(314)))
    .add(folds.zx.mul(17.3)).add(sand.yx.mul(1.97)));
  const speck = granules.x.add(powder.y.mul(.73)).add(sand.y.mul(.18)).toVar();
  const exposed = smoothstep(.16, .48, speck.add(scuffs.w.mul(.21))
    .sub(silt.mul(.077))).toVar();
  const cleft = smoothstep(.19,.51,granules.w.sub(powder.x.mul(.43)).sub(sand.x.mul(.38)));
  // Under a stopped rider's long lens the small chips become visible
  // as separate crystals. Use an oblique, finer projection at that
  // footprint, displacing it with the worn sides of the rut.
  const macro = smoothstep(.00028,.0016,sampleSize).oneMinus().toVar();
  const facets = texture(p.earth,vec2(q.x.mul(2.17).sub(q.y.mul(1.43)),
    q.y.mul(2.47).add(q.x.mul(1.25))).add(sand.zw.mul(.026)).add(scuffs.xy.mul(.061))).rgb.toVar();
  const crystal = clamp(facets.r.sub(.23).mul(1.62),-.34,.74).mul(macro);
  const crust = speck.mul(.44).add(exposed.mul(.53)).sub(cleft.mul(.32)).add(1)
    .add(grain.mul(.39)).add(crystal);
  const compact = mix(earth,earth.mul(.62).add(vec3(.071,.039,.023)),press.mul(.71));
  const bed = compact.mul(crust).mul(mix(vec3(1,1,1),vec3(.62,1.03,.53),veil)).mul(damp)
    .mul(dust.add(1.023)).mul(furrow.mul(.49).add(ridges.mul(.57))
      .add(lip.mul(.093)).sub(press.mul(.23)).add(1)).toVar();
  // Two populations of angular, partially buried chips. The field
  // gives each piece its shape, offset, orientation and mineral.
  // Shrink the relief with the pixel footprint as it recedes.
  const footprint = sampleSize;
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
  // The tyre sorts grit. A compact running surface sheds fines into
  // elongated fans on either side. Use a sheared basis for the flakes
  // so the grain follows the runoff across a patch of bare ground.
  const channel = mix(edge.x, edge.y, smoothstep(-.04, .04, abs(edge.x).sub(abs(edge.y)))).toVar();
  const cast = clamp(channel.mul(6.9), -1, 1);
  const flow = vec2(channel.add(cast.mul(wash.y).mul(.08)).add(wash.x.mul(.026)),
    q.y.sub(abs(channel).mul(.83)).add(drift.w.mul(.14)));
  const aggregate = noise(flow.mul(vec2(129.7, 38.91)).add(folds.zy.mul(3.12)).add(scuffs.xy.mul(1.17)));
  const gouge = noise(vec2(flow.x.mul(26.7).add(flow.y.mul(2.83)),
    flow.y.mul(9.84).sub(flow.x.mul(12.7))).add(sand.xy.mul(.21)));
  const loose = smoothstep(.03,.31, gap).mul(veil.oneMinus()).toVar();
  const ridge = smoothstep(.15,.55, gouge.w.add(wash.y.mul(.91)).add(folds.z.mul(.59)));
  const dustBed = smoothstep(-.12,.42, drift.y.add(broad.x.mul(.49)).sub(silt.mul(.39))
    .add(gouge.z.mul(.41)).add(folds.x.mul(.53))).toVar();
  const shale = fracture(flow, 29.7);
  const sandMix = mix(vec3(.21,.144,.097),vec3(.478,.392,.291),aggregate.w.mul(.72).add(.41));
  const mica = mix(sandMix, shale.hue, .48);
  const bedrock = mix(stone, coarse.hue, coarse.area.mul(.84))
    .mul(coarse.crevice.mul(-.53).add(1)).toVar();
  const crack = smoothstep(.019,.092, abs(gouge.y.add(wash.z.mul(.38)).add(scuffs.x.mul(.28))))
    .oneMinus().mul(loose).mul(ridge).mul(smoothstep(.005,.028,footprint).oneMinus()).toVar();
  const sandy = mix(bedrock, mica, shale.area.mul(.37).mul(loose.add(.29)))
    .mul(shale.crevice.mul(-.23).add(1)).mul(crack.mul(-.63).add(1));
  const abrasion = dustBed.mul(press.mul(.34).add(.47)).add(ridge.mul(.22).mul(loose));
  const spread = aggregate.y.mul(.57).add(gouge.z.mul(.41)).mul(loose.mul(.47).add(.23));
  // The mineral scatter washes out the red iron oxide in exposed
  // clay. Retain its warmer undertone in the cooler sky-lit hollows.
  const exposure = smoothstep(.67,1.43,attribute('sunfall','vec3').r);
  const pigment = mix(vec3(1.15,1.065,.99),vec3(.965,1.018,1.057),exposure);
  const talus = smoothstep(-.11,.29,drift.z.add(broad.y.mul(.91)).add(wash.z.mul(.46))
    .add(fall.a.sub(face.a).mul(1.17)).add(loose.mul(.44)).sub(packed.mul(.35))).toVar();
  const margin = smoothstep(-.27,-.027,boundary.add(intrusion.mul(.39)))
    .mul(press.oneMinus()).toVar();
  const rubble = mix(face.rgb.mul(vec3(.95,.96,.91)),fall.rgb.mul(vec3(1.13,1.43,1.68)),talus);
  const oxygen = mix(vec3(.87,.893,.924),vec3(1.16,1.14,1.04),
    smoothstep(-.32,.41,drainage.w.add(folds.y.mul(.73)).add(face.a.sub(.51))));
  const ground = mix(rubble,edgeMat.rgb.mul(vec3(.54,.66,.41)),margin).mul(oxygen)
    .mul(mix(vec3(1),vec3(.72,.69,.63),silt))
    .mul(furrow.mul(.48).add(lip.mul(.07)).sub(press.mul(.15)).add(.99));
  // At inspection distance the pale chips break up into tiny facets.
  // Reuse the scan at a finer scale, with an independent rotation.
  const crystals = texture(p.gravel, vec2(q.x.mul(2.045).add(q.y.mul(1.317)),
    q.y.mul(2.045).sub(q.x.mul(1.317))).add(folds.xw.mul(.311)).add(scuffs.xy.mul(.039)));
  const inclusions = clamp(crystals.r.sub(.24).mul(1.24).add(crystals.a.sub(.462).mul(.69))
    .add(grain.mul(.32)), -.48,.92).mul(macro.mul(.69));
  const clay = mix(sandy,ground,packed.mul(-.17).add(.834)).mul(inclusions.add(1))
    .mul(spread.mul(.58).add(.996)).mul(pigment)
    .add(vec3(.074,.046,.022).mul(abrasion)).toVar();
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
  // Below the water line the fines wash out. Expose dark rounded
  // aggregate and leave the edges of the channel damp with spray.
  const flood = smoothstep(.57, 3.13, land.w.negate().add(sand.b.mul(.31))).toVar();
  const ballast = mix(clay, bedrock, .68).mul(vec3(.26,.34,.42));
  const soil = mix(clay, ballast, flood);
  const print = treadRelief(ctx, q, sampleSize, scuffs, sand, grass.oneMinus());
  const cutDepth = print.y.mul(.0057).sub(print.x.mul(.0081)).sub(print.z.mul(.003)).toVar();
  const albedo = mix(soil, cover, grass).mul(TSL.max(.094, ambient.oneMinus()))
    .mul(max(.34,print.x.mul(-.71).add(1).add(print.y.mul(.42)))).toVar();

  const reliefClay = grit.r.mul(.034).add(sand.w.mul(.0031)).add(scuffs.x.mul(.012))
    .mul(press.mul(-.55).add(1)).add(folds.z.mul(.021)).add(furrow.mul(.0071))
    .add(ridges.mul(.007)).add(lip.mul(.009)).sub(press.mul(.015))
    .add(coarse.height).add(fines.height).sub(silt.mul(.005))
    .add(shale.height.mul(.83)).add(aggregate.x.mul(.0021)).sub(crack.mul(.0057)).add(grain.mul(.00056))
    .add(gouge.w.mul(loose).mul(.0073))
    .add(exposed.mul(.0009)).add(granules.z.mul(.0018)).add(powder.w.mul(.00083)).sub(cleft.mul(.0011));
  // Once the optical footprint is smaller than one grain, screen
  // derivatives of the sampled height would expose individual quads.
  // Switch the smallest scale to albedo and mineral glints instead.
  const stones = mix(face.a.sub(.449).mul(.041),fall.a.sub(.29).mul(.063),talus);
  const heights = mix(stones,edgeMat.a.sub(.441).mul(.033),margin)
    .mul(packed.mul(-.42).sub(press.mul(.23)).add(1));
  const measured = heights.add(reliefClay.mul(.42)).add(lip.mul(.0032)).sub(press.mul(.007));
  const microRelief = mix(measured, coarse.height.add(fines.height).mul(.72)
    .add(shale.height.mul(.49)).sub(press.mul(.012)).add(furrow.mul(.0068)),macro).add(cutDepth);
  const closeSlope = delta => TSL.Fn(() => {
    const gradient = delta.toVar();
    const magnify = smoothstep(.0016, .0067, sampleSize).oneMinus().toVar();
    const recess = press.mul(-.009).add(lip.mul(.003)).sub(silt.mul(.0021))
      .add(folds.z.mul(.008)).add(coarse.height.mul(.59)).add(fines.height.mul(.52))
      .add(furrow.mul(.0023)).sub(crack.mul(.0016)).add(scuffs.x.mul(.0027)).add(cutDepth);
    const grooves = vec2(TSL.dFdx(recess),TSL.dFdy(recess)).toVar();
    // Blend the two slopes themselves through the moss. Taking a
    // difference of unrelated heights across a millimetre of colour
    // change would leave a black, block-shaped rim on every leaflet.
    const lawn = turf.mul(.38);
    const sodSlope = vec2(TSL.dFdx(lawn),TSL.dFdy(lawn)).toVar();
    TSL.If(magnify.greaterThan(0), () => {
      const edges = mix(cut.slope(.033,.00103),flake.slope(.043,.00187),talus);
      const pebbles = mix(edges,verge.slope(.024,.00144),margin);
      const soil = pebbles.mul(packed.mul(-.31).sub(press.mul(.19)).add(1)).add(grooves);
      gradient.assign(mix(gradient,mix(soil,sodSlope,grass),magnify));
    });
    return gradient;
  })().toVar();
  const specular = mix(silt.mul(press.mul(.065).add(.039)).add(.018)
    .add(smoothstep(.16,.54,crystal).mul(.12)), .033, grass);
  const basin = smoothstep(.095,.61,silt.add(press.mul(.27)).sub(lip.mul(.18)));
  const moisture = grass.oneMinus().mul(basin).mul(packed.mul(.57).add(.36));
  return relief(ctx, albedo, mix(microRelief, turf, grass),
    specular.add(flood.mul(.16)).add(print.x.mul(.046)), null, max(moisture, flood),
    rainFinish(ctx, q, grass, microRelief, wash, folds), closeSlope);
}
