// Project stone along all three world axes. The local blend follows the
// rock face as it turns around a buttress, including overhangs and gullies.
import { relief } from './sbground.mjs';
export { params } from './sbground.mjs';
export const name = 'sbcrag';

export function surface(ctx) { return paintCrag(ctx, false); }

export function paintCrag(ctx, park) {
  const { TSL, p, caster } = ctx;
  if (caster) return {};
  const { attribute, positionWorld, normalize, cross, dFdx, dFdy, abs, max, dot, mix, smoothstep,
    vec2, vec3, texture } = TSL;
  const cover = attribute('shelf', park ? 'vec4' : 'vec2');
  const point = positionWorld;
  const raw = abs(normalize(cross(dFdx(point), dFdy(point)))).toVar();
  const planes = raw.mul(raw).mul(raw).toVar();
  const weights = planes.div(max(0.001, planes.x.add(planes.y).add(planes.z))).toVar();
  const noise = (st) => texture(p.field, st.div(256)).sub(0.5).toVar();
  const q = vec2(point.x.add(point.z.mul(0.57)), point.y.sub(point.z.mul(0.73)));
  const slope = noise(q.mul(vec2(0.048, 0.096)));
  const block = noise(q.mul(vec2(0.39, 0.6)).add(slope.wy));
  const chips = noise(q.mul(3.83).add(block.xz));
  const lichen = noise(q.mul(13.7));
  // The slant and the layer thickness vary independently. A second
  // exposure at a different scale breaks up the large slabs.
  const folded = point.mul(cover.y).add(slope.xyz.mul(3.7)).add(block.yzw.mul(0.47));
  const triplanar = (map, a) => texture(map, a.yz).rgb.mul(weights.x)
    .add(texture(map, a.zx).rgb.mul(weights.y)).add(texture(map, a.xy).rgb.mul(weights.z));
  const rockA = triplanar(p.earth, folded.mul(0.107));
  const rockB = triplanar(p.earth, folded.mul(vec3(0.29, -0.341, 0.383)).add(slope.zwx));
  const stone = mix(rockA, rockB, smoothstep(-0.32, 0.38, slope.x.add(block.y.mul(0.81)))).toVar();
  const mineral = smoothstep(-0.38, 0.38, block.z.add(slope.w).add(lichen.y.mul(0.24)));
  const gneiss = stone.mul(mix(vec3(0.68, 0.77, 0.86), vec3(1.26, 1.15, 0.95), mineral))
    .mul(chips.x.mul(0.44).add(block.x.mul(0.31)).add(1));
  const stems = triplanar(p.sod, point.mul(0.236).add(slope.zxy).add(block.xyz.mul(0.099)));
  const grass = stems.mul(mix(vec3(0.69, 0.83, 0.58), vec3(1.29, 1.12, 0.63),
    smoothstep(-0.33, 0.34, block.x.add(slope.y)))).mul(p.grass);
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
    albedo = mix(gneiss, field, living).toVar();
  }
  const height = mix(stone.g.mul(0.38).div(cover.y).add(chips.w.mul(0.041)), stems.g.mul(0.051), living);
  return relief(ctx, albedo, height, 0.023);
}
