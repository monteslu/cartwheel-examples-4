export const albedo = { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true, srgb: true };
export const params = {
  earth: albedo,
  sod: albedo,
  field: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  sun: 'vec3',
  grass: 'vec3',
  haze: 'vec4', focus: 'float',
};

// Convert a displacement in metres into a gradient on the actual
// triangle. The derivative footprint softens the relief at a distance.
// Orient towards the lens on both backends regardless of screen origin.
export function relief({ TSL, p, base }, albedo, height, specular, ledges = null) {
  const { attribute, cameraPosition, positionWorld, dot, cross, normalize, length, dFdx, dFdy,
    vec4, mix, abs, smoothstep, clamp, max, pow, select } = TSL;
  const light = attribute('sunfall', 'vec3');
  const ray = cameraPosition.sub(positionWorld).toVar();
  const distance = length(ray).toVar();
  const dx = dFdx(positionWorld).toVar(), dy = dFdy(positionWorld).toVar();
  const raw = cross(dx, dy).toVar();
  const N = normalize(select(dot(raw, ray).lessThan(0), raw.negate(), raw)).toVar();
  const s = cross(dy, N), t = cross(N, dx);
  const det = dot(dx, s);
  const bound = max(abs(det), 0.0000001);
  const gradient = s.mul(dFdx(height)).add(t.mul(dFdy(height))).mul(det.div(bound.mul(bound)));
  // At a grazing angle a single pixel can cover metres of a cliff.
  // Attenuate subpixel relief before derivatives break into bright quads.
  const view = normalize(ray).toVar();
  const footprint = max(dot(dx, dx), dot(dy, dy));
  const detail = smoothstep(0.065, 0.31, dot(view, N))
    .mul(smoothstep(0.0016, 0.024, footprint).oneMinus());
  let relief = gradient.mul(detail.mul(.66));
  if (ledges) {
    // The fractures in a cliff are metres deep. Keep them lit after
    // grains and chips have disappeared into the texture footprint.
    const face = s.mul(dFdx(ledges.height)).add(t.mul(dFdy(ledges.height)))
      .mul(det.div(bound.mul(bound)));
    const weight = smoothstep(.11, .47, dot(view, N))
      .mul(smoothstep(2.2, 43, footprint).oneMinus()).mul(ledges.amount);
    relief = relief.add(face.mul(weight).mul(.79));
  }
  const normal = normalize(N.sub(relief)).toVar();
  const diffuse = dot(normal, p.sun).sub(dot(N, p.sun));
  const half = normalize(view.add(p.sun));
  const glint = pow(max(0, dot(normal, half)), 32).mul(specular);
  const sunlit = smoothstep(0.19, 0.92, light.r);
  const direct = clamp(diffuse.mul(0.92), -0.51, 0.62).mul(sunlit).add(1);
  const sky = ledges ? clamp(normal.y.sub(N.y).mul(.34).mul(ledges.amount).add(1), .71, 1.35) : 1;
  const color = albedo.mul(light).mul(direct).mul(sky).add(glint.mul(sunlit));
  // Slight aerial perspective on the far wall, before the cloud banks.
  const depth = distance.mul(p.haze.w);
  const mist = smoothstep(9, 580, depth).mul(0.21).add(smoothstep(100, 2080, depth).mul(0.79));
  const mask = p.focus.mul(smoothstep(0, 25, distance).oneMinus()).oneMinus();
  return { output: vec4(mix(color.mul(base.color.rgb).add(base.emissive), p.haze.rgb, mist), mask) };
}

// The edges of the moving tread and the hillside meet in world space.
// Keep the same projected leaves, surface height and tint on both meshes.
export function meadow({ TSL, p }) {
  const { positionWorld, normalize, cross, dFdx, dFdy, abs, max, dot, mix, smoothstep,
    vec2, vec3, texture } = TSL;
  const point = positionWorld;
  const raw = abs(normalize(cross(dFdx(point), dFdy(point)))).toVar();
  const planes = raw.mul(raw).mul(raw).toVar();
  const weights = planes.div(max(0.001, planes.x.add(planes.y).add(planes.z))).toVar();
  const noise = (st) => texture(p.field, st.div(256)).sub(0.5).toVar();
  const q = vec2(point.x.add(point.z.mul(0.57)), point.y.sub(point.z.mul(0.73)));
  const slope = noise(q.mul(vec2(0.048, 0.096)));
  const block = noise(q.mul(vec2(0.39, 0.6)).add(slope.wy));
  const chips = noise(q.mul(3.83).add(block.xz));
  const triplanar = (map, a) => texture(map, a.yz).rgb.mul(weights.x)
    .add(texture(map, a.zx).rgb.mul(weights.y)).add(texture(map, a.xy).rgb.mul(weights.z));
  // Close turf needs recognisable leaves. Once the footprint reaches a
  // clump, blend towards the measured mean of the grass under irregular
  // swathes of dried tips, fine undergrowth and wind-scoured swards.
  // Displace the second projection in an unrelated direction to the
  // bedding planes. The large banks do not inherit the grass tile.
  const pasture = vec2(point.x.mul(.802).sub(point.z.mul(.596)).add(point.y.mul(.31)),
    point.z.mul(.802).add(point.x.mul(.596)).sub(point.y.mul(.42)));
  const zone = noise(pasture.mul(.037).add(slope.zw.mul(.42)));
  const sweep = noise(pasture.mul(vec2(.17, .225)).add(zone.wy.mul(1.39)));
  const tuft = noise(pasture.mul(vec2(.92, 1.21)).add(sweep.zw.mul(1.73)));
  const fleck = noise(pasture.mul(vec2(3.2, 4.9)).add(tuft.xy.mul(.84)));
  // Keep the two turf samples well conditioned at a cliff edge. A
  // single oblique projection collapses into a streak on a steep bank,
  // especially where the low-frequency warp folds back on itself.
  const bed = triplanar(p.sod, point.mul(.236).add(sweep.zxy.mul(.39)).add(tuft.xyz.mul(.058)));
  const mat = triplanar(p.sod, point.mul(vec3(-.347, .397, .379))
    .add(zone.xzy).add(block.wzy.mul(.213)).add(sweep.yxz.mul(.52)));
  const sward = mix(bed, mat, smoothstep(-.52, .89, sweep.x.add(tuft.y.mul(.63)))).toVar();
  const drying = smoothstep(-.49, .52, zone.z.add(sweep.x.mul(.69)).add(tuft.z.mul(.38)));
  const variation = zone.y.mul(.24).add(sweep.y.mul(.37)).add(tuft.x.mul(.4)).add(fleck.y.mul(.46))
    .add(chips.z.mul(.39)).add(1);
  const broad = vec3(.078, .113, .014).mul(variation);
  const footprint = max(dot(dFdx(point), dFdx(point)), dot(dFdy(point), dFdy(point)));
  const meadow = smoothstep(.00048, .0076, footprint);
  const stems = mix(sward, broad, meadow).toVar();
  const grass = stems.mul(mix(vec3(.57, .77, .73), vec3(1.37, 1.15, .64), drying)).mul(p.grass);
  return { raw, slope, block, chips, triplanar, noise, q, grass: grass.toVar(), stems };
}
