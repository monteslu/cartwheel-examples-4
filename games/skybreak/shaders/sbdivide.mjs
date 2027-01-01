import { cloudLight, aerial, streetMaps } from './sbvalley.mjs';

// Vertex positions are scaled about the eye to sit inside the sky pass.
// Recover physical distance before integrating the light from each ridge.
export const name = 'sbdivide';
const page = { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true, srgb: true };
export const params = {
  sun: 'vec3',
  mapBox: 'vec4',
  slopes: page,
  valley: page,
  beds: { ...page, wrap: 'repeat' },
};
export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const {
    vec2,
    abs,
    max,
    vec3,
    vec4,
    attribute,
    positionWorld,
    cameraPosition,
    dot,
    texture,
    smoothstep,
    normalize,
    length,
    exp,
    pow,
    clamp,
    mix,
  } = TSL;
  const delta = positionWorld.sub(cameraPosition).mul(p.mapBox.w).toVar();
  const point = cameraPosition.add(delta);
  const h = point.y.sub(p.mapBox.z).toVar();
  const ground = point.xz.sub(p.mapBox.xy).toVar();
  const d = length(delta).toVar();
  const cosine = clamp(dot(normalize(delta), p.sun), 0, 1).toVar();
  const rock = texture(p.slopes, attribute('relief', 'vec2'))
    .rgb.mul(1 / 0.592)
    .toVar();
  // The first contour follows the same aerial survey as the outer districts.
  const { valley } = streetMaps(TSL, ground.div(3900));
  const sun = cloudLight(TSL, ground);
  const tint = vec3(1.27, 1.14, 0.867)
    .mul(sun)
    .add(vec3(0.371, 0.427, 0.52));
  const map = texture(p.valley, valley).rgb.toVar();
  const water = smoothstep(0.003, 0.021, map.b.sub(map.r))
    .mul(smoothstep(0.018, 0.033, abs(map.g.sub(map.b))).oneMinus())
    .mul(smoothstep(0.028, 0.081, map.r).oneMinus());
  const bed = vec3(0.012, 0.067, 0.078).mul(tint).add(map.mul(0.31));
  const down = clamp(delta.y.negate().div(d), 0, 1);
  const fresnel = pow(down.oneMinus(), 4).mul(0.57).add(0.169);
  const sky = mix(vec3(0.42, 0.628, 0.837), vec3(0.117, 0.27, 0.457), down);
  const river = mix(bed, sky, fresnel);
  const floor = aerial(TSL, mix(map.mul(0.943).mul(tint), river, water), d, cosine);
  const edge = abs(valley.sub(0.5));
  const rising = smoothstep(29, 236, h);
  const blend = mix(rising, 1, smoothstep(mix(0.442, 0.488, water), 0.502, max(edge.x, edge.y)));
  // Project the bedrock along two oblique sets of faults. The steepest
  // cut lies across the slope so a vertical wall keeps its fissures.
  const a = ground.mul(vec2(0.731, -0.694)).add(ground.yx.mul(vec2(0.676, 0.724)));
  const g = vec2(a.x.add(h.mul(0.167)), a.y.mul(0.38).sub(h));
  const layer = texture(p.beds, g.mul(0.000243)).rgb;
  const f = vec2(a.y.sub(h.mul(0.35)), a.x.mul(0.73).add(h.mul(1.24)));
  const vein = texture(p.beds, f.mul(0.000417).add(layer.rg.mul(0.106))).rgb;
  const luma = dot(layer.add(vein), vec3(0.136, 0.284, 0.08));
  const chips = clamp(luma.sub(0.171).mul(3.4), -0.45, 0.69).toVar();
  const snow = smoothstep(0.17, 0.74, rock.b).mul(smoothstep(1710, 2670, h));
  const ridge = rock.mul(chips.add(1)).mul(mix(1, 1.31, snow));
  // Sunlight clears the upper valleys but cuts through a deep, blue
  // atmospheric layer along the plain. Linger in that layer at the foot.
  const transmission = exp(d.mul(-0.000064).mul(exp(h.mul(-0.00022))));
  const blue = mix(vec3(0.107, 0.183, 0.283), vec3(0.193, 0.318, 0.459), smoothstep(8900, 37400, d));
  const evening = smoothstep(0.344, 0.574, p.sun.y).oneMinus().toVar();
  const haze = blue.add(mix(vec3(0.141,0.112,0.074), vec3(.298,.175,.076), evening).mul(pow(cosine, 4)));
  const slopes = mix(haze, ridge, transmission);
  const color = mix(floor, slopes, blend)
    .mul(vec3(0.97, 1, 1.02))
    .add(vec3(1, 0.89, 0.61).mul(pow(cosine, 13).mul(0.165)));
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
