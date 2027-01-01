import { districtLight, cloudLight, aerial } from './sbvalley.mjs';
// A fixed world horizon above a map of the valley floor. Intersecting
// the view ray with the quays keeps streets and buildings together as
// the camera travels along either side of the bend.
export const name = 'sbsky';
const page = { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true, srgb: true };
export const params = {
  estuary: page, lowlands: page, quays: page, county: page, valley: page,
  rooftops: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
  shadow: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
  mapBox: 'vec4', sun: 'vec3', wind: 'float',
  clouds: {texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true},
};
// The bright side of the moon faces the same sun as the cliffs.
// Tangent coordinates keep the disc round through bank and pitch.
function moon(TSL, ray, sun, atlas) {
  const { normalize, dot, cross, clamp, max, smoothstep, sqrt, vec3 } = TSL;
  const centre = normalize(vec3(-.265, .271, -1));
  const east = normalize(cross(centre, vec3(0, 1, 0)));
  const north = cross(east, centre);
  const point = ray.sub(centre).mul(46.2).toVar();
  const radius = dot(point, point).toVar();
  const z = sqrt(max(0, radius.oneMinus()));
  const normal = point.sub(centre.mul(z));
  const phase = max(0, dot(normal, sun));
  // A 240-pixel lunar disc in the centre of the cloud map's alpha
  // channel keeps both the phase and the fine texture at wide angles.
  const offset = TSL.vec2(dot(point, east), dot(point, north).negate());
  const lunar = offset.mul(TSL.vec2(120 / 6144, 120 / 640)).add(.5);
  const dust = TSL.texture(atlas, clamp(lunar, .04, .96)).a;
  const rim = smoothstep(.87, 1.04, radius).oneMinus();
  return vec3(.477, .434, .358).mul(rim).mul(dust).mul(sqrt(phase));
}
// The high orbit is seen nearly edge-on. Intersect the view ray with
// the inclined plane so the far rim foreshortens in a banked turn.
// Both rails and the wider docking bays fade under the cloud layer.
function orbital(TSL, ray, sun) {
  const { vec2, vec3, dot, cross, normalize, abs, max, min, length, dFdx, dFdy, smoothstep } = TSL;
  const centre = normalize(vec3(.448, .335, -.881));
  const east = normalize(cross(centre, vec3(0, 1, 0)));
  const north = cross(east, centre);
  const major = normalize(east.add(north.mul(.317)));
  const minor = cross(major, centre);
  const z = dot(ray, centre);
  const m = dot(ray, minor);
  const inv = max(.23, z.sub(m.mul(3.663)));
  const x = dot(ray, major).mul(9.16).div(inv).toVar();
  const y = m.mul(34.79).div(inv).toVar();
  const radius = length(vec2(x, y)).toVar();
  // Preserve the sun-facing lip even as its coverage drops below a pixel.
  const pixel = max(.005, abs(dFdx(radius)).add(abs(dFdy(radius))).mul(.62)).toVar();
  const rail = (r, width) => {
    const half = max(pixel, width);
    return smoothstep(half.sub(pixel), half.add(pixel), abs(radius.sub(r))).oneMinus()
      .mul(min(1, TSL.float(width).div(pixel)));
  };
  const face = major.mul(x).add(minor.mul(y.mul(.263))).add(centre.mul(y.mul(.965)));
  const side = dot(face, sun);
  const lit = smoothstep(-.39, .85, side).mul(.69).add(.31);
  const bay = smoothstep(.11, .19, abs(y.add(.32))).oneMinus().mul(smoothstep(.2, .8, x));
  const dock = smoothstep(.037, .13, abs(x.add(.71))).oneMinus().mul(smoothstep(.2, .55, y));
  const hull = rail(1, .027).mul(.84).add(rail(.898, .012).mul(.68))
    .add(rail(.954, .092).mul(bay.add(dock).mul(.79)));
  const glow = hull.mul(lit).mul(smoothstep(.972, .988, z));
  return vec3(.249, .218, .177).mul(glow);
}
export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { Fn, If, Loop, float, fract, cameraPosition, positionWorld, normalize, clamp, dot, atan, asin, max, abs, texture,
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
  // Higher elevations see the nearer, faster-moving cells. An
  // explicit footprint keeps the azimuth seam out of the mip chain.
  const drift = p.wind.mul(.0000509).mul(lat.mul(1.73).add(.42));
  const cloudUV = vec2(az.sub(drift), clamp(lat.mul(1.52789).oneMinus(), .004, .996));
  const deck = texture(p.clouds, cloudUV).level(.23).rgb.toVar();
  const column = smoothstep(.004, .127, lat).mul(smoothstep(.59,.644,lat).oneMinus());
  const extinction = column.mul(.76).add(.24).mul(smoothstep(.002, .021, lat));
  const direct = vec3(1.08, .91, .703).mul(deck.g);
  const diffuse = vec3(.19, .211, .243).mul(deck.b);
  const shaded = vec3(.073, .127, .195).mul(deck.r);
  const lining = pow(cosine, 16).mul(.74).add(1);
  const upper = mix(vec3(.033, .207, .43), vec3(.018, .125, .313), smoothstep(.15, .985, ray.y));
  const blue = mix(vec3(.209,.399,.522), upper, smoothstep(-.118, .341, ray.y));
  const scatter = direct.mul(lining).add(diffuse).add(shaded);
  const open = blue.add(moon(TSL,ray,p.sun,p.clouds)).add(orbital(TSL,ray,p.sun));
  const clear = open.mul(deck.r.mul(extinction).oneMinus()).add(scatter.mul(extinction));
  const tintFar = vec3(0.07, 0.129, 0.197);
  // Coloured haze over the last rows of fields. The air is deeper
  // where we see along the plane, thinning above the distant hills.
  const terrain = horizon.mul(vec3(.301, .314, .32)).add(tintFar.mul(.487));
  // The skyline must remain continuous across the texture seam. A
  // broad chain has many smaller folds, all in angular coordinates.
  const fold = (x, z) => TSL.sin(dot(level, vec2(x, z)));
  const sweep = fold(9.44, -3.12).add(fold(6.9, 11.12).mul(.65)).toVar();
  const crest = fold(19.8, 23.33).add(fold(32.6, -16).mul(.57)).add(fold(-77, 85).mul(.27));
  const ridge = sweep.mul(.0032).add(crest.mul(.00179)).add(fold(216, -139).mul(.00032)).add(.002);
  const veil = smoothstep(-.002, .046, dip.sub(lat)).oneMinus();
  const haze = mix(tintFar, blue, cosine.mul(.38).add(.394));
  const hillsFar = mix(terrain, haze, veil.mul(.76));
  const sky = mix(clear, hillsFar, smoothstep(-.0025, .005, dip.sub(lat).add(ridge))).toVar();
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
  const tint = vec3(1.27, 1.14, .867).mul(sun).add(vec3(.371, .427, .52));
  // The deep green-blue river is present on both maps. Water
  // reflects a colder sky when looking out along the valley.
  const water = smoothstep(.003, .021, floor.b.sub(floor.r))
    .mul(smoothstep(.018, .033, abs(floor.g.sub(floor.b))).oneMinus())
    .mul(smoothstep(.028, .081, floor.r).oneMinus());
  // Walk a reflected ray up through the height map of the actual
  // waterfront. Only water in the central survey needs this work.
  // A filtered hit near the edge of a roof leaves the next bank
  // partly visible. The stride widens as the reflection gets rougher.
  const reflection = Fn(() => {
    const skyLight = mix(vec3(.42, .628, .837), vec3(.117, .27, .457), down).toVar();
    const result = vec3(0).toVar();
    const pass = float(1).toVar();
    // Disturb the surface only on the river. Warp the short capillary
    // waves by a longer wind field so no constant spacing survives
    // between the banks. Fade them out as their footprint shrinks.
    const ripple = float(0).toVar();
    const noise = q => {
      const seed = cell => {
        const h = fract(vec3(cell.xyx).mul(vec3(.1271, .1136, .0973))).toVar();
        const k = h.add(dot(h, h.yzx.add(31.71))).toVar();
        return fract(k.x.add(k.z).mul(k.y));
      };
      const st = TSL.floor(q).toVar();
      const f = smoothstep(0, 1, fract(q)).toVar();
      return mix(mix(seed(st), seed(st.add(vec2(1, 0))), f.x),
        mix(seed(st.add(vec2(0, 1))), seed(st.add(1)), f.x), f.y).sub(.5);
    };
    If(water.greaterThan(.06).and(edge.lessThan(.5)), () => {
      const drift = noise(point.mul(.043)).toVar();
      const short = vec2(dot(point, vec2(.113, .027)), dot(point, vec2(-.053, .326)));
      const chop = noise(short.add(drift.mul(2.1))).toVar();
      ripple.assign(chop.mul(smoothstep(1050, 4050, distance).oneMinus()).mul(2.35)
        .add(drift.mul(.69)).mul(smoothstep(2390, 6610, distance).oneMinus()));
      const start = grid.toVar();
      const direction = ray.xz.add(vec2(ripple.mul(.024), ripple.mul(-.011))).div(p.mapBox.w).toVar();
      const at = float(7).toVar();
      const stride = float(5).toVar();
      Loop(16, () => {
        const tap = start.add(direction.mul(at)).toVar();
        const sample = texture(p.rooftops, tap).level(.35).toVar();
        const height = sample.r.mul(sample.r).mul(255*255/32);
        const inside = abs(tap.sub(.5));
        const coverage = smoothstep(.486, .5, max(inside.x, inside.y)).oneMinus();
        const hit = smoothstep(-3, 7, height.sub(at.mul(down))).mul(coverage).toVar();
        const stone = sample.gba.mul(vec3(.39,.46,.52)).add(vec3(.026,.045,.071));
        result.addAssign(stone.mul(pass).mul(hit));
        pass.mulAssign(hit.oneMinus());
        at.addAssign(stride);
        stride.mulAssign(1.239);
      });
    });
    const fresnel = pow(down.oneMinus(), 4).mul(.57).add(.169);
    const mirror = result.add(skyLight.mul(pass));
    const incoming = vec3(ray.x, down, ray.z);
    const alignment = max(0, dot(incoming, p.sun));
    const glitter = pow(alignment, 61).mul(sun).mul(ripple.mul(.41).add(.83));
    const bed = vec3(.012, .067, .078).mul(tint).add(floor.mul(.31));
    return mix(bed, mirror, fresnel).mul(ripple.mul(.106).add(1))
      .add(vec3(2.37, 1.95, 1.34).mul(glitter));
  });
  const surface = mix(floor.mul(.943).mul(tint), reflection(), water);
  const houses = aerial(TSL, surface, distance, cosine);
  const view = mix(sky, houses, blend).toVar();
  const halo = pow(cosine, 13).mul(0.165).add(pow(cosine, 275).mul(1.6))
    .add(smoothstep(0.99994, 0.99999, cosine).mul(4.2));
  const beam = halo.mul(deck.r.mul(extinction).mul(.76).oneMinus());
  const color = view.mul(vec3(0.97, 1, 1.02)).add(vec3(1, 0.89, 0.61).mul(beam));
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
