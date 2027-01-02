import { covered } from './sbsample.mjs';
// Project stone along all three world axes. The local blend follows the
// rock face as it turns around a buttress, including overhangs and gullies.
import { districtLight } from './sbvalley.mjs';
import { meadow, relief } from './sbground.mjs';
export { params } from './sbground.mjs';
export const name = 'sbcrag';

export function surface(ctx) { return paintCrag(ctx, false); }

export function paintCrag(ctx, park) {
  const { TSL, p, caster } = ctx;
  if (caster) return {};
  const { attribute, positionWorld, dot, mix, smoothstep, vec2, vec3, texture } = TSL;
  const cover = covered(TSL, attribute('shelf', park ? 'vec4' : 'vec2'));
  const { raw, slope, block, chips, triplanar, noise, q, grass, stems, turf } = meadow(ctx);
  const point = positionWorld;
  const lichen = noise(q.mul(13.7));
  // The slant and the layer thickness vary independently. A second
  // exposure at a different scale breaks up the large slabs.
  const folded = point.mul(cover.y).add(slope.xyz.mul(3.7)).add(block.yzw.mul(0.47));
  const rockA = triplanar(p.earth, folded.mul(0.107));
  const rockB = triplanar(p.earth, folded.mul(vec3(0.29, -0.341, 0.383)).add(slope.zwx));
  const stone = mix(rockA, rockB, smoothstep(-0.32, 0.38, slope.x.add(block.y.mul(0.81)))).toVar();
  const mineral = smoothstep(-0.38, 0.38, block.z.add(slope.w).add(lichen.y.mul(0.24)));
  const gneiss = stone.mul(mix(vec3(0.68, 0.77, 0.86), vec3(1.26, 1.15, 0.95), mineral))
    .mul(chips.x.mul(0.44).add(block.x.mul(0.31)).add(1));
  const growth = cover.x.add(block.z.mul(0.46)).add(chips.y.mul(0.39)).add(lichen.z.mul(0.26))
    .add(raw.y.sub(0.67).mul(0.24)).sub(dot(stone, vec3(0.13, 0.23, 0.07)));
  let living = smoothstep(0.27, 0.56, growth).mul(smoothstep(0, 0.16, cover.x)).toVar();
  let albedo = mix(gneiss, grass, living).toVar();
  let ledges;
  let turfRelief = turf;
  if (park) {
    // A branching network of footpaths across the high meadows. Clip
    // the margins with the same erosion field that cuts the turf.
    const mark = texture(p.paths, cover.zw).toVar();
    const worn = smoothstep(-.23, .41, block.x.add(slope.x.mul(.85)).add(chips.w.mul(.55)));
    // Foot traffic cuts through the turf to pale chips in compacted
    // soil. Resolve both the broken lip and centimetre grains in the
    // binoculars. Keep the gravel irregular on oblique surfaces too.
    const clinker = noise(point.xz.mul(vec2(21.6,-18.7)).add(point.y.mul(8.4)).add(chips.xy));
    const sand = noise(vec2(point.y.add(point.x.mul(.62)), point.z.sub(point.x.mul(.41)))
      .mul(vec2(85.3, 111.9)).add(lichen.yw));
    const scored = mark.r.add(chips.z.mul(.31)).add(block.w.mul(.27))
      .add(slope.y.mul(.18)).add(lichen.x.mul(.29)).sub(stems.g.mul(.68)).add(clinker.y.mul(.32)).add(sand.w.mul(.24));
    const tread = smoothstep(.263,.59,scored).mul(smoothstep(.025,.29,mark.r));
    const kaolin = smoothstep(.15,.71,block.z.add(worn.mul(.482)).add(chips.y.mul(.47)));
    const clay = mix(vec3(.167,.112,.067),vec3(.347,.242,.148),kaolin)
      .mul(chips.y.mul(.87).add(slope.z.mul(.33)).add(lichen.w.mul(.46)).add(worn.mul(.42)).add(.78));
    const pebble = smoothstep(.166,.349,clinker.x.add(sand.y.mul(.38)).add(lichen.y.mul(.23)));
    const grit = mix(clay,vec3(.397,.358,.306),pebble.mul(.81))
      .mul(sand.x.mul(.89).add(clinker.z.mul(.68)).add(lichen.x.mul(.47)).add(1));
    const depth = pebble.mul(.013).add(clinker.z.mul(.0081)).add(sand.x.mul(.0035));
    turfRelief = mix(turfRelief,depth.sub(.023),tread);
    const debris = smoothstep(.079,.56,mark.b.add(chips.w.mul(.23)).add(block.x.mul(.24))
      .add(lichen.z.mul(.16))).mul(smoothstep(.04,.28,mark.b));
    const bits = mix(grit,stone.mul(vec3(1.28,1.253,1.16)),smoothstep(-.13,.23,block.y.add(chips.x)));
    const margin = mix(grass,grass.mul(vec3(1.19,.97,.81)),smoothstep(.024,.24,mark.r));
    const tawny = mix(margin, bits, debris);
    const field = mix(tawny,grit,tread).mul(mark.g.mul(-0.67).add(1));
    // Each set of beds has two oblique projections. A single horizontal
    // coordinate collapses into long streaks where a wall turns across it.
    const band = dot(point, vec3(.137, 1, -.083));
    const a = dot(point, vec3(.871, -.029, .491));
    const b = dot(point, vec3(-.491, .093, .871));
    const strata = (width, dip, warp) => {
      const west = noise(vec2(a.mul(width), band.mul(dip)).add(warp));
      const east = noise(vec2(b.mul(width * 1.18), band.mul(dip * .846)).add(warp.yx).add(93.76));
      return west.add(east).mul(.709).toVar();
    };
    const mass = strata(.0032, .0046, vec2(0));
    const beds = strata(.0069, .029, mass.wz.mul(1.44));
    const fold = strata(.016, .022, mass.xy.mul(.72).add(beds.wy.mul(.29)));
    const twist = fold.xz.mul(.94).add(slope.xz.mul(.23));
    const planes = strata(.038, .157, twist);
    const seam = strata(.179, .74, planes.xw.mul(.85).add(block.yz.mul(.38)));
    const pillars = strata(.063, .014, mass.xw.mul(1.9).add(fold.zy.mul(.51)));
    const fractures = strata(.225, .057, twist.add(pillars.wy.mul(.76)));
    // Angular blocks break along weaker joints. Stain the lower surface
    // of each lip and bleach exposed stone above the shadow.
    const joint = pillars.x.add(fractures.z.mul(.43)).add(planes.y.mul(.22)).toVar();
    // Splitting planes meet in a broken zigzag. Shade their open
    // lips in world metres and soften lines smaller than a pixel.
    const split = smoothstep(.12, .4, joint);
    const step = joint.add(fractures.w.mul(.17)).add(seam.x.mul(.09));
    const cleavage = TSL.abs(step.sub(.063)).toVar();
    const gate = smoothstep(-.19,.18,fractures.y.add(beds.z.mul(.49)));
    const flaw = smoothstep(.004,.041,cleavage).oneMinus().mul(gate);
    const salt = smoothstep(.006,.076,cleavage).oneMinus().mul(smoothstep(.06,.11,step)).mul(gate);
    const dark = smoothstep(.006, .084, TSL.abs(joint.sub(.195))).oneMinus()
      .mul(smoothstep(-.16, .18, pillars.w.add(seam.w.mul(.34))));
    const soft = planes.y.add(planes.z.mul(.42)).add(seam.y.mul(.31));
    const hollow = smoothstep(.13, .37, soft);
    const warm = smoothstep(-.27, .27, fold.z.add(planes.y.mul(.65)));
    const minerals = mix(vec3(.81, .91, 1.05), vec3(1.14, 1.106, .963), warm);
    const vein = seam.w.mul(.64).add(planes.x.mul(.69)).add(fold.w.mul(.31))
      .sub(split.mul(.27)).sub(hollow.mul(.31)).sub(dark.mul(.43)).add(1.14).max(.15);
    const wash = beds.w.mul(.89).add(mass.x.mul(.44)).add(fold.y.mul(.68));
    const pale = smoothstep(-.26, .31, wash);
    const chalkFace = mix(vec3(.56, .67, .74), vec3(1.45, 1.33, 1.21), pale);
    const soil = beds.z.add(fold.x.mul(.62)).add(planes.x.mul(.72)).add(fractures.y.mul(.32));
    const ledge = raw.y.mul(.43).add(planes.w.mul(.47)).add(block.z.mul(.31))
      .add(seam.y.mul(.22)).add(pillars.x.mul(.26)).add(.06);
    const bushes = smoothstep(.11, .49, soil).mul(smoothstep(.15, .62, ledge));
    // Massive horizontal beds weather back at the shale layers.
    // The dip varies between tilted blocks of the same formation.
    const marl = beds.y.add(fold.w.mul(.34)).add(planes.x.mul(.137)).add(seam.w.mul(.087));
    const line = smoothstep(.016,.104,TSL.abs(marl.sub(.084))).oneMinus();
    const coal = line.mul(smoothstep(-.24,.32,beds.w.add(fractures.y.mul(.24))));
    const knuckle = smoothstep(-.036,.094,marl).mul(smoothstep(.123,.32,marl).oneMinus());
    const cap = mix(vec3(.77,.82,.905),vec3(1.12,1.116,1.04),smoothstep(-.32,.01,marl));
    const shade = coal.mul(.56).add(flaw.mul(.49)).mul(-1).add(1).max(.21);
    const patina = cap.mul(shade).mul(salt.mul(.95).add(knuckle.mul(.13)).add(1));
    const limestone = mix(gneiss.mul(vein).mul(minerals).mul(chalkFace).mul(patina),
      grass.mul(vec3(.39, .62, .59)).mul(fractures.y.mul(.62).add(1)), bushes);
    const face = beds.x.mul(1.59).add(pillars.z.mul(3.92)).sub(hollow.mul(.46))
      .add(planes.w.mul(1.74)).add(fractures.x.mul(.69)).add(seam.z.mul(.127))
      .sub(split.mul(.86)).sub(dark.mul(.23)).sub(coal.mul(.47)).sub(flaw.mul(.19)).toVar();
    // Erosion exposes angular limestone in steep meadows. Protect
    // the running surface and the worn path across a switchback.
    const scar = fold.y.add(slope.z.mul(.81)).add(pillars.w.mul(.46)).add(planes.y.mul(.54));
    const caps = smoothstep(.54,.79,raw.y.add(scar.mul(.28)));
    const frost = smoothstep(.027, .31, mark.r);
    living = living.mul(mix(caps, 1, frost)).toVar();
    ledges = { height: face, amount: living.oneMinus() };
    // Use the same projected height field as the buildings below.
    // A lip can shadow the opposing cliff hundreds of metres away.
    // Keep indirect skylight under the overhang and let the bias grow
    // beyond the high-resolution central survey.
    const h = point.y.sub(p.mapBox.z);
    const ground = point.xz.sub(p.mapBox.xy).sub(p.sun.xz.mul(h.div(p.sun.y))).div(p.mapBox.w);
    const { ceiling } = districtLight(TSL, p.shade, ground);
    const eaves = smoothstep(6, 28, ceiling.sub(h));
    const bright = smoothstep(.21, 1.04, covered(TSL, attribute('sunfall', 'vec3')).r);
    const occlusion = eaves.mul(bright).mul(vec3(.79, .72, .53)).oneMinus();
    // Shadow beneath jointed plates and the green-black mineral
    // stains left by water seeping down their vertical edges.
    const cleft = dark.mul(.43).add(hollow.mul(.28)).add(split.mul(.18));
    const damp = smoothstep(.19, .56, pillars.w.add(beds.x.mul(.71)).add(fractures.y.mul(.32)));
    const streaks = mix(vec3(1.09,1.045,.98), vec3(.49,.627,.614), damp);
    // Bounced light in the shadow of the valley comes from the
    // opposite banks. Strata facing the sky receive most of it.
    const shelf = smoothstep(-.26,.29,fold.w.add(beds.x.mul(.52)).sub(dark.mul(.33)));
    const bounce = vec3(.63, .47, .294).mul(shelf.mul(.8).add(.39)).mul(bright.oneMinus()).add(1);
    const blocks = limestone.mul(bounce).mul(occlusion).mul(streaks).mul(cleft.mul(.63).oneMinus());
    albedo = mix(blocks, field, living).toVar();
  }
  const height = mix(stone.g.mul(0.38).div(cover.y).add(chips.w.mul(0.041)), turfRelief, living);
  // Wet stone and turf share the same exposure as the path. Freshly
  // exposed edges hold a thin sky reflection, with darker fissures.
  const darken = mix(vec3(.31,.29,.24),vec3(.38,.223,.125),living);
  const glaze = (dry, face, normal, eye, sunlit, metres) => {
    const tint = dry.mul(darken.mul(p.moisture).oneMinus());
    const incidence = TSL.clamp(dot(normal,eye),0,1);
    const sky = smoothstep(-.05,.64, normal.y.mul(incidence).mul(2).sub(eye.y));
    const gloss = TSL.pow(incidence.oneMinus(),4.6).mul(.19).add(.017);
    const sheen = sky.mul(gloss).mul(smoothstep(46,282,metres).oneMinus()).mul(p.moisture);
    return tint.add(vec3(.152,.311,.531).mul(sheen));
  };
  return relief(ctx, albedo, height, 0.023, ledges, null, glaze);
}
