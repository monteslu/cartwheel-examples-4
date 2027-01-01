// Project stone along all three world axes. The local blend follows the
// rock face as it turns around a buttress, including overhangs and gullies.
import { meadow, relief } from './sbground.mjs';
export { params } from './sbground.mjs';
export const name = 'sbcrag';

export function surface(ctx) { return paintCrag(ctx, false); }

export function paintCrag(ctx, park) {
  const { TSL, p, caster } = ctx;
  if (caster) return {};
  const { attribute, positionWorld, dot, mix, smoothstep, vec2, vec3, texture } = TSL;
  const cover = attribute('shelf', park ? 'vec4' : 'vec2');
  const { raw, slope, block, chips, triplanar, noise, q, grass, stems } = meadow(ctx);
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
  const living = smoothstep(0.27, 0.56, growth).mul(smoothstep(0, 0.16, cover.x)).toVar();
  let albedo = mix(gneiss, grass, living).toVar();
  if (park) {
    // A branching network of footpaths across the high meadows. Clip
    // the margins with the same erosion field that cuts the turf.
    const mark = texture(p.paths, cover.zw).toVar();
    const tread = mark.r.mul(chips.z.mul(0.6).add(block.w.mul(0.36)).add(0.98));
    const chalk = vec3(0.41, 0.283, 0.14).mul(chips.y.mul(0.61).add(slope.z.mul(0.38)).add(1));
    const tawny = mix(grass.mul(vec3(1.22, 1.04, 0.89)), chalk, smoothstep(0.06, 0.8, tread));
    const field = mix(grass, tawny, smoothstep(0, 0.18, mark.r)).mul(mark.g.mul(-0.61).add(1));
    // At hundreds of metres a single sample spans an entire boulder.
    // Keep bedding, seepage and fractures in metres so the shaded side
    // of a bluff still shows the scale of the escarpment.
    const band = dot(point, vec3(.18, 1, -.095));
    const course = dot(point, vec3(.809, 0, .528));
    // On the far side of the valley entire cliff bands share the same
    // tide line. Fold them across the smaller joints and let evergreens
    // colonise broken ledges where there is enough soil to take root.
    const mass = noise(vec2(course.mul(.0034), band.mul(.0041)));
    const beds = noise(vec2(course.mul(.0069), band.mul(.028)).add(mass.wz.mul(1.65)));
    const fold = noise(vec2(course.mul(.016), band.mul(.021)).add(mass.xy.mul(.42)));
    const planes = noise(vec2(course.mul(.041), band.mul(.185)).add(fold.xz.mul(1.38)).add(slope.xz.mul(.46)));
    const seam = noise(vec2(course.mul(.172), band.mul(.92)).add(planes.xw.mul(1.04)).add(block.yz.mul(.31)));
    const fractures = noise(vec2(course.mul(.192).add(fold.w), band.mul(.027)).add(planes.xy.mul(.43)));
    const split = smoothstep(.12, .38, fractures.y.add(seam.z.mul(.47)));
    const warm = smoothstep(-.22, .22, fold.z.add(planes.y.mul(.71)));
    const minerals = mix(vec3(.84, .93, 1.13), vec3(1.21, 1.13, .93), warm);
    const vein = seam.w.mul(.49).add(planes.x.mul(.84)).add(fold.w.mul(.48))
      .sub(split.mul(.39)).add(1.08).max(.22);
    const wash = beds.w.mul(.91).add(mass.x.mul(.54)).add(fold.y.mul(.51)).add(1);
    const pale = smoothstep(.65, 1.24, wash);
    const chalkFace = mix(vec3(.64, .73, .83), vec3(1.45, 1.36, 1.29), pale);
    const soil = beds.z.add(fold.x.mul(.72)).add(planes.x.mul(.68)).add(chips.y.mul(.21));
    const bushes = smoothstep(.22, .51, soil).mul(smoothstep(.18, .72, raw.y));
    const limestone = mix(gneiss.mul(vein).mul(minerals).mul(chalkFace),
      grass.mul(vec3(.5, .71, .75)), bushes);
    albedo = mix(limestone, field, living).toVar();
  }
  const height = mix(stone.g.mul(0.38).div(cover.y).add(chips.w.mul(0.041)), stems.g.mul(0.051), living);
  return relief(ctx, albedo, height, 0.023);
}
