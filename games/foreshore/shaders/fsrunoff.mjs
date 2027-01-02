// Match race.c's runoff profile at every station. Fine variations
// from aggregate and paint only perturb the edge of the wet area.
function depth(TSL, q, bend) {
  const { abs, sin, smoothstep, clamp } = TSL;
  const s = q.y,
    x = q.x;
  const a = s
    .mul(0.081)
    .add(sin(s.mul(0.053)).mul(1.63))
    .add(x.mul(0.32));
  const b = s
    .mul(0.239)
    .sub(x.mul(0.72))
    .add(sin(s.mul(0.119).add(x)).mul(0.837));
  const c = s.mul(0.493).add(x.mul(1.73));
  const pocket = sin(a).mul(0.213).add(sin(b).mul(0.181)).add(sin(c).mul(0.127)).add(0.448);
  const edge = smoothstep(1.47, 1.47 + 1 / 0.413, abs(x));
  const line = abs(abs(x.sub(bend.mul(0.362))).sub(2.014));
  const swept = smoothstep(0.059, 0.429, abs(line.sub(0.798))).oneMinus();
  return clamp(
    smoothstep(0.17, 0.79, pocket)
      .mul(edge.mul(0.187).add(0.641))
      .add(0.117)
      .add(edge.mul(0.148))
      .sub(swept.mul(0.217)),
    0.028,
    1,
  ).toVar();
}

// World-space drop arrivals. Each patch of road has its own clock
// and each impact lands somewhere new. A leading ring refracts the
// bright reflection, then a weaker trough follows it outwards.
function impacts(TSL, p, q, pixel) {
  const { vec2, texture, fract, floor, length, abs, smoothstep, max } = TSL;
  const patches = vec2(q.x.mul(2.832).add(q.y.mul(0.918)), q.y.mul(2.832).sub(q.x.mul(0.918))).toVar();
  const id = floor(patches);
  const random = texture(p.grain, id.add(0.5).div(256)).level(0).toVar();
  const storm = p.squall.y.mul(random.w.mul(1.19).add(0.754)).add(random.z);
  const location = fract(random.xy.add(floor(storm).mul(vec2(0.6431, 0.3723))));
  const v = fract(patches).sub(0.5).sub(location.sub(0.5).mul(0.429)).toVar();
  const age = fract(storm).toVar();
  const radius = length(v).toVar();
  const phase = radius.sub(age.mul(0.402)).sub(0.014);
  const width = pixel.mul(1.63).add(0.021);
  const crest = smoothstep(0.001, width, abs(phase)).oneMinus();
  const trough = smoothstep(0.001, width.mul(1.343), abs(phase.add(0.045))).oneMinus();
  const fade = smoothstep(0.021, 0.511, age)
    .oneMinus()
    .mul(smoothstep(0.003, 0.028, pixel).oneMinus());
  const impulse = crest.sub(trough.mul(0.471)).mul(fade).toVar();
  return {
    normal: v.div(max(radius, 0.024)).mul(impulse),
    highlight: crest.mul(fade),
  };
}

export function wetSeal(
  { TSL, p },
  q,
  bend,
  face,
  albedo,
  stone,
  stencil,
  grain,
  street,
  sun,
  light,
  slide,
  pixel,
) {
  const { positionWorld, vec2, vec3, dot, clamp, texture, max, smoothstep, mix, abs, pow } = TSL;
  const water = depth(TSL, q, bend).mul(slide.mul(0.754).oneMinus());
  const disturbed = water.add(grain.x.mul(0.27)).add(grain.z.mul(0.16)).sub(stone.mul(0.29));
  const pool = smoothstep(0.26, 0.534, disturbed).toVar();
  const gloss = clamp(pool.mul(0.743).add(stencil.mul(0.173)).add(water.mul(0.311)), 0, 1);
  const at = positionWorld.sub(p.puddleEye.xyz).toVar();
  const z = dot(at, p.puddleF).toVar();
  const focus = smoothstep(0.061, 0.337, z)
    .mul(smoothstep(12, 41, z).oneMinus())
    .mul(p.puddleEye.w);
  const delta = vec2(dot(at, p.puddleR), dot(at, p.puddleU)).div(max(0.01, z)).toVar();
  const clip = smoothstep(0.422, 0.498, max(abs(delta.x), abs(delta.y))).oneMinus();
  const slope = q.mul(vec2(3.711, 0.793)).add(vec2(p.squall.y.mul(0.103), p.squall.y.mul(0.892)));
  const flow = texture(p.grain, slope.div(256)).rg.sub(0.5);
  const pulses = impacts(TSL, p, q, pixel);
  const wind = vec2(q.x.mul(0.217).add(q.y.mul(0.067)), q.y.mul(0.217).sub(q.x.mul(0.067)));
  const ripples = texture(p.grain, wind.add(flow.mul(0.143)).add(vec2(0, p.squall.y.mul(0.29)))).ba.sub(0.5);
  const rough = gloss.mul(0.82).oneMinus();
  const roughness = grain.xy
    .mul(0.039)
    .add(ripples.mul(0.022))
    .mul(rough)
    .add(ripples.mul(0.002))
    .add(flow.mul(0.0045))
    .add(pulses.normal.mul(pool).mul(0.021));
  const uv = delta
    .add(0.5)
    .add(roughness.mul(vec2(0.64, 1.274)))
    .toVar();
  const width = rough.mul(0.017).add(0.0011);
  const a = vec2(0.311, 1.05).mul(width);
  const b = vec2(0.755, -0.436).mul(width);
  const mirror = texture(p.puddle, uv)
    .rgb.mul(0.412)
    .add(texture(p.puddle, uv.add(a)).rgb.mul(0.171))
    .add(texture(p.puddle, uv.sub(a)).rgb.mul(0.171))
    .add(texture(p.puddle, uv.add(b)).rgb.mul(0.123))
    .add(texture(p.puddle, uv.sub(b)).rgb.mul(0.123));
  const evening = vec3(0.109, 0.157, 0.204).add(vec3(0.142, 0.091, 0.054).mul(sun));
  const reflected = mix(evening, mirror, focus.mul(clip)).toVar();
  const fresnel = pow(clamp(face, 0, 1).oneMinus(), 4.67)
    .mul(0.91)
    .add(0.053);
  const clearCoat = gloss.mul(0.627).add(0.281).mul(fresnel.mul(0.799).add(0.265));
  const colour = albedo.mul(light).mul(stencil.mul(0.54).add(0.639)).mul(water.mul(0.353).oneMinus());
  const crossing = mix(colour, reflected, clamp(clearCoat, 0, 0.822));
  const ring = pulses.highlight.mul(pool);
  const spray = vec3(0.035, 0.044, 0.056).add(street.mul(0.32)).mul(ring);
  return crossing.add(street.mul(gloss.mul(1.673).add(0.547))).add(spray);
}
