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
  clouds: {texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true},
};
// The bright side of the moon faces the same sun as the cliffs.
// Tangent coordinates keep the disc round through bank and pitch.
function moon(TSL, ray, sun) {
  const { normalize, dot, cross, clamp, max, smoothstep, sqrt, vec3 } = TSL;
  const centre = normalize(vec3(-.265, .271, -1));
  const east = normalize(cross(centre, vec3(0, 1, 0)));
  const north = cross(east, centre);
  const point = ray.sub(centre).mul(46.2).toVar();
  const radius = dot(point, point).toVar();
  const z = sqrt(max(0, radius.oneMinus()));
  const normal = point.sub(centre.mul(z));
  const phase = max(0, dot(normal, sun));
  const basin = (x, y, r) => {
    const a = dot(point, east).sub(x);
    const b = dot(point, north).sub(y);
    return smoothstep(r*r*.65, r*r*1.24, a.mul(a).add(b.mul(b))).oneMinus();
  };
  const sea = basin(.24, .33, .31).add(basin(.61, .16, .22)).add(basin(-.18, .48, .355))
    .add(basin(.09, -.14, .24)).add(basin(.61, -.28, .177));
  const dust = clamp(sea.mul(.37).oneMinus(), .46, 1);
  const rim = smoothstep(.87, 1.04, radius).oneMinus();
  return vec3(.477, .434, .358).mul(rim).mul(dust).mul(sqrt(phase));
}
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
  // The cloud map holds integrated light, not painted sky colour.
  // Shade the sunlit shoulder and skylit belly independently. Air
  // between the mountain and the more distant banks softens both.
  const cosine = max(0, dot(ray, p.sun)).toVar();
  const az = atan(ray.x, ray.z.negate()).mul(.159154943).add(.5);
  const deck = texture(p.clouds, vec2(az, clamp(lat.mul(1.52789).oneMinus(), .004, .996))).rgb.toVar();
  const column = smoothstep(.007, .145, lat).mul(smoothstep(.59,.644,lat).oneMinus());
  const extinction = column.mul(.82).add(.18).mul(smoothstep(.002, .021, lat));
  const direct = vec3(.95, .843, .73).mul(deck.g);
  const diffuse = vec3(.183, .225, .262).mul(deck.b);
  const shaded = vec3(.12, .175, .247).mul(deck.r);
  const lining = pow(cosine, 16).mul(.74).add(1);
  const upper = mix(vec3(.057, .258, .545), vec3(.018, .125, .313), smoothstep(.15, .985, ray.y));
  const blue = mix(vec3(.228,.437,.615), upper, smoothstep(-.118, .341, ray.y));
  const scatter = direct.mul(lining).add(diffuse).add(shaded);
  const open = blue.add(moon(TSL,ray,p.sun));
  const clear = open.mul(deck.r.mul(extinction).oneMinus()).add(scatter.mul(extinction));
  const tintFar = vec3(0.07, 0.129, 0.197);
  const terrain = horizon.mul(vec3(.254, .269, .284)).add(tintFar.mul(.541));
  const sky = mix(clear, terrain, smoothstep(-.001, .006, dip.sub(lat))).toVar();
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
  const beam = halo.mul(deck.r.mul(extinction).mul(.76).oneMinus());
  const color = view.mul(vec3(0.97, 1, 1.02)).add(vec3(1, 0.89, 0.61).mul(beam));
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
