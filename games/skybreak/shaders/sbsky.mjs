import { districtLight, cloudLight, aerial } from './sbvalley.mjs';
// A fixed world horizon above a map of the valley floor. Intersecting
// the view ray with the quays keeps streets and buildings together as
// the camera travels along either side of the bend.
export const name = 'sbsky';
const page = { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true, srgb: true };
export const params = {
  estuary: page, lowlands: page, quays: page, county: page, valley: page,
  shadow: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
  mapBox: 'vec4', sun: 'vec3',
};
export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { cameraPosition, positionWorld, normalize, clamp, dot, atan, asin, max, abs, texture,
    smoothstep, mix, pow, vec2, vec3, vec4, length } = TSL;
  const ray = normalize(positionWorld.sub(cameraPosition)).toVar();
  const distance = cameraPosition.y.sub(p.mapBox.z).div(max(0.001, ray.y.negate())).toVar();
  const hit = cameraPosition.xz.add(ray.xz.mul(distance));
  // Project the distant districts back to a common reference point.
  // A tower or bridge thousands of metres away stays fixed to the river
  // during a turn. Above the horizon the projection follows direction.
  const point = hit.sub(p.mapBox.xy);
  const down = max(0, ray.y.negate());
  // Distant streets share the same vanishing point as the near
  // survey. Project both from a fixed elevation, so fields stay put
  // as the course loses over a kilometre of altitude. Continue into
  // the clouds by angular elevation above the true horizon.
  const altitude = max(1, cameraPosition.y.sub(p.mapBox.z));
  const offset = cameraPosition.xz.sub(p.mapBox.xy);
  const dir = ray.xz.add(offset.mul(down.div(altitude)));
  const radius = max(length(dir), .0001);
  const level = dir.div(radius).toVar();
  const lat = asin(clamp(max(0, ray.y), 0, .99999));
  const dip = atan(down.mul(1250), altitude.mul(radius));
  const h = clamp(dip.mul(1.086).add(.409).sub(lat.mul(.855)), .006, .978);
  const u = atan(level.x, level.y.negate()).mul(0.282).add(0.5);
  const v = atan(level.x.negate(), level.y).mul(0.282).add(0.5);
  const city = texture(p.estuary, vec2(u, h)).rgb;
  const fields = texture(p.lowlands, vec2(v, h)).rgb;
  const horizon = mix(city, fields, smoothstep(-0.145, 0.145, level.y));
  const zenith = mix(vec3(0.08, 0.325, 0.66), vec3(0.014, 0.146, 0.36), smoothstep(0.25, 0.98, ray.y));
  // Between cloud shadows and full sun the haze over the upland
  // catches enough light to lift the lower sky above the blue of the river.
  const daylight = mix(horizon, zenith, smoothstep(0.29, 0.49, ray.y));
  const vapour = vec3(.165, .284, .424).mul(smoothstep(-.014, .084, ray.y)).mul(smoothstep(.133, .54, ray.y).oneMinus());
  const clear = daylight.mul(vec3(.698, .766, .829)).add(vapour.mul(.27));
  const tintFar = vec3(0.07, 0.129, 0.197);
  const terrain = horizon.mul(vec3(.254, .269, .284)).add(tintFar.mul(.541));
  const sky = mix(clear, terrain, smoothstep(-.023, .088, dip.sub(lat))).toVar();
  // Register the three aerial surveys by the bridges, stadium, park
  // and railway. There is only one coordinate for each address.
  const uv = point.div(p.mapBox.w).toVar();
  const grid = uv.add(0.5);
  const rural = vec2(dot(uv, vec2(0.45074, 0.00065)), dot(uv, vec2(0.00084, 0.44792)))
    .add(vec2(0.49413, 0.50314)).toVar();
  const edge = max(abs(uv.x), abs(uv.y));
  const outer = abs(rural.sub(0.5));
  const far = max(outer.x, outer.y);
  const county = rural.sub(0.5);
  const valley = vec2(dot(county, vec2(0.47347, 0.00057)), dot(county, vec2(0.00026, 0.47123)))
    .add(vec2(0.50257, 0.50643));
  const extent = abs(valley.sub(0.5));
  const hills = texture(p.valley, valley).rgb;
  const blend = smoothstep(0.331, 0.49, max(extent.x, extent.y)).oneMinus().mul(smoothstep(0.003, 0.025, down));
  const districts = texture(p.county, rural).rgb;
  const core = texture(p.quays, grid).rgb;
  const blocks = mix(core, districts, smoothstep(0.36, 0.478, edge));
  const floor = mix(blocks, hills, smoothstep(0.364, 0.48, far));
  // The shadow spans both surveys, including the outer station district.
  const { shade } = districtLight(TSL, p.shadow, uv);
  const cloud = cloudLight(TSL, point);
  const sun = shade.oneMinus().mul(cloud);
  const tint = vec3(.99, .92, .737).mul(sun).add(vec3(.316, .36, .402));
  const cosine = max(0, dot(ray, p.sun));
  // The deep green-blue river is present on both maps. Water
  // reflects a colder sky when looking out along the valley.
  const water = smoothstep(.003, .021, floor.b.sub(floor.r))
    .mul(smoothstep(.018, .033, abs(floor.g.sub(floor.b))).oneMinus())
    .mul(smoothstep(.028, .081, floor.r).oneMinus());
  const reflected = vec3(.035, .097, .123).mul(down.oneMinus()).add(floor.mul(.52));
  const surface = mix(floor.mul(.916), reflected, water);
  const houses = aerial(TSL, surface.mul(tint), distance, cosine);
  const view = mix(sky, houses, blend).toVar();
  const halo = pow(cosine, 13).mul(0.165).add(pow(cosine, 275).mul(1.6))
    .add(smoothstep(0.99994, 0.99999, cosine).mul(4.2));
  const color = view.mul(vec3(0.97, 1, 1.02)).add(vec3(1, 0.89, 0.61).mul(halo));
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
