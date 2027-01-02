import { cloudLight, aerial, streetMaps } from './sbvalley.mjs';

// Vertex positions are scaled about the eye to sit inside the sky pass.
// Recover physical distance before integrating the light from each ridge.
export const name = 'sbdivide';
const page = { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true, srgb: true };
export const params = {
  sun: 'vec3',
  mapBox: 'vec4',
  slopes: { ...page, srgb: false, wrap: 'repeat' },
  valley: page,
  beds: { ...page, wrap: 'repeat' },
  field: { ...page, wrap: 'repeat', srgb: false },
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
  const survey = texture(p.slopes, attribute('relief', 'vec2')).toVar();
  // The first contour follows the same aerial survey as the outer districts.
  const { valley } = streetMaps(TSL, ground.div(3900));
  const sun = cloudLight(TSL, ground, p.field);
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
  const layer = texture(p.beds, g.mul(0.000243)).toVar();
  const f = vec2(a.y.sub(h.mul(0.35)), a.x.mul(0.73).add(h.mul(1.24)));
  const vein = texture(p.beds, f.mul(0.000417).add(layer.rg.mul(0.106))).toVar();
  const luma = dot(layer.rgb.add(vein.rgb), vec3(0.136, 0.284, 0.08));
  const chips = clamp(luma.sub(0.171).mul(3.4), -0.45, 0.69).toVar();
  // Both illuminations occupy the same surveyed surface. The shadow
  // samples include their own sun angle and occlusion by the facing ridge.
  const evening = smoothstep(0.344, 0.574, p.sun.y).oneMinus().toVar();
  const grain = chips.mul(0.46);
  // A clump of trees covers several survey texels. Resolve the
  // broken edges of each stand in metres, keeping an independent
  // projection along the fall line on steeper slopes.
  const clump = texture(p.field, a.add(vein.rg.mul(208)).mul(0.0000298))
    .sub(0.5)
    .toVar();
  const hollow = texture(p.field, f.add(clump.xy.mul(93)).mul(0.000108))
    .sub(0.5)
    .toVar();
  const crowns = texture(p.field, ground.add(hollow.zw.mul(23)).mul(0.000397))
    .sub(0.5)
    .toVar();
  const trees = clump.x.mul(0.132).add(hollow.a.mul(0.132)).add(crowns.g.mul(0.143));
  const low = survey.a.add(grain.mul(0.11));
  const field = smoothstep(0.268, 0.432, low.add(trees));
  const scree = low.add(clump.z.mul(0.061)).add(hollow.r.mul(0.052)).add(crowns.b.mul(0.046));
  const stone = smoothstep(0.51, 0.674, scree);
  // Snow settles on shelves. Exposed granite interrupts the ice
  // across steep chutes, even along a distant white outline.
  const drift = scree.add(hollow.g.mul(0.121)).add(crowns.r.mul(0.058));
  const snow = smoothstep(0.693, 0.834, drift);
  const lake = smoothstep(0.026, 0.125, survey.a).oneMinus();
  const bark = crowns.x.mul(0.98).add(hollow.z.mul(0.7)).add(clump.y.mul(0.54)).add(0.86);
  const fir = vec3(0.022, 0.067, 0.057).mul(max(0.31, bark));
  const pasture = vec3(0.151, 0.209, 0.065).mul(crowns.g.mul(0.35).add(clump.y.mul(0.48)).add(1));
  const rock = mix(vec3(0.124, 0.127, 0.139), vec3(0.239, 0.218, 0.188), clump.y.add(0.5));
  const ice = vec3(0.859, 0.913, 0.989);
  const biome = mix(mix(mix(fir, pasture, field), rock, stone), ice, snow);
  const footprint = ground.sub(p.sun.xz.mul(h.div(p.sun.y)));
  const cloud = cloudLight(TSL, footprint.mul(.53), p.field).mul(.83).add(.17);
  const clear = smoothstep(1870, 3240, h);
  const intensity = mix(survey.r, survey.g, evening).mul(mix(cloud, 1, clear));
  const morning = vec3(2.28, 1.946, 1.541);
  const late = vec3(3.02, 1.977, 1.059);
  const fill = mix(vec3(0.156, 0.251, 0.422), vec3(0.164, 0.212, 0.386), evening);
  const diffuse = mix(morning, late, evening).mul(intensity).add(fill.mul(survey.b));
  const relief = grain.mul(0.77).add(hollow.z.mul(0.219)).add(crowns.b.mul(0.18));
  const ridge = biome.mul(relief.mul(snow.mul(-0.61).add(1)).add(1)).mul(diffuse);
  // Wind breaks the reflection into patches of smooth and rough water
  // in the lee of the many islands. The reflection lightens toward the sky.
  const glass = mix(vec3(0.044, 0.113, 0.162), vec3(0.253, 0.421, 0.568), fresnel)
    .mul(vein.b.mul(0.29).add(grain.mul(0.32)).add(0.792))
    .mul(mix(vec3(1), vec3(1.02, 0.86, 0.83), evening));
  const land = mix(ridge, glass, lake);
  // Integrate the lower haze over the ray. A snowfield above the
  // inversion remains visible past a foothill lost in the valley air.
  const eye = cameraPosition.y.sub(p.mapBox.z);
  const density = y => exp(max(0, y).mul(-0.00056));
  const bank = density(eye)
    .add(density(h))
    .add(density(eye.add(h).mul(0.5)).mul(4))
    .div(6);
  // The dense layer continues over the foothills. Above it, clear
  // high passes and snow peaks keep their local contrast for longer.
  const thickness = bank.mul(mix(0.000093, 0.000098, evening)).add(0.000013);
  const transmission = exp(d.mul(thickness).negate());
  const range = smoothstep(9700, 39400, d);
  const blue = mix(vec3(0.053, 0.096, 0.157), vec3(0.126, 0.248, 0.423), range);
  const forward = pow(cosine, 5).mul(0.272);
  const veil = mix(blue, blue.mul(vec3(1.073, 0.907, 0.839)), evening);
  const haze = veil.add(mix(vec3(0.73, 0.642, 0.48), vec3(1.43, 0.77, 0.402), evening).mul(forward));
  const slopes = mix(haze, land, transmission);
  const color = mix(floor, slopes, blend)
    .mul(vec3(0.97, 1, 1.02))
    .add(vec3(1, 0.89, 0.61).mul(pow(cosine, 13).mul(0.165)));
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
