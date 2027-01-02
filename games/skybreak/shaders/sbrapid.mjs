import { silhouettes, riderShade } from './sbshade.mjs';
// A thin, moving layer over the exposed streambed. The first coordinate
// follows a parcel of water in seconds. The second is its lane through
// the section so a filament of air narrows as the flow accelerates.
export const name = 'sbrapid';
export const params = {
  ...silhouettes,
  field: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  sun: 'vec3',
  sky: 'vec3',
  beam: 'vec3',
  bank: 'vec3',
  phase: 'float',
  rear: 'vec4',
  front: 'vec4',
  lead: 'vec4',
};

export function surface({ TSL, base, p, caster }) {
  if (caster) return {};
  const {
    attribute,
    positionWorld,
    cameraPosition,
    vec2,
    vec3,
    vec4,
    texture,
    mix,
    smoothstep,
    pow,
    normalize,
    length,
    dot,
    clamp,
    max,
    abs,
    sin,
    exp,
  } = TSL;
  const flow = attribute('rapids', 'vec4');
  const bed = attribute('bottom', 'vec4');
  const veil = attribute('veil', 'vec2');
  // The bed uses non-positive values. Fade the thin layer at both ends of flight so
  // that its first and last triangles never cut a seam across the pool.
  const stone = max(0, veil.y.negate());
  const jet = TSL.step(0.5, veil.y);
  const arch = max(0, veil.y.sub(1));
  const arc = smoothstep(0.14, 0.74, arch);
  const normal = vec3(0, 1, 0).sub(p.bank.mul(bed.x));
  const across = vec3(p.bank.z, 0, p.bank.x.negate());
  const dt = flow.z.sub(p.phase);
  const side = flow.y;
  const pulse = sin(dt.mul(19.3).add(side.mul(3)).add(bed.w)).add(
    sin(dt.mul(32.6).sub(side.mul(5.3))).mul(0.58),
  );
  const tongue = sin(side.mul(35.63).add(dt.mul(11.2)).add(bed.w.mul(3.14)));
  const height = pulse
    .mul(flow.w.mul(0.014).add(0.0038))
    .mul(smoothstep(0.64, 1.12, abs(side)).oneMinus())
    .add(tongue.mul(0.034).mul(arch));
  const position = base.position.add(normalize(normal).mul(height));
  const eye = cameraPosition.sub(positionWorld).toVar();
  const distance = length(eye).toVar();
  const view = normalize(eye);
  function grain(uv) {
    return texture(p.field, uv.div(256)).sub(0.5).toVar();
  }
  const turbulence = flow.w.toVar();
  const lane = side.add(bed.w.mul(0.14));
  const sheet = grain(vec2(dt.mul(4.28), lane.mul(3.65)));
  const slip = flow.z.sub(p.phase.mul(0.827));
  const waves = grain(vec2(slip.mul(13.7), lane.mul(8.32)).add(sheet.yz.mul(1.41)));
  const ripples = grain(vec2(dt.mul(32.2), lane.mul(18.73)).add(waves.xy.mul(1.5)).add(sheet.zw.mul(3.76)));
  const lace = grain(vec2(slip.mul(71.3), lane.mul(43.51)).add(ripples.yz.mul(1.34)).add(waves.zw.mul(4.71)));
  const sparks = grain(vec2(dt.mul(153.12), side.mul(116.61)).add(lace.xz));
  // Waves reflected by the upstream side of a boulder stay in place.
  // The trough downstream is streaked with entrained air.
  const wake = axle => {
    const offset = positionWorld.sub(axle.xyz);
    const x = dot(offset, p.bank),
      z = dot(offset, across);
    const behind = smoothstep(-0.21, 0.29, z.negate());
    const v = abs(x).sub(behind.mul(0.23));
    return exp(v.mul(v).mul(-86).sub(z.mul(z).mul(5.3))).mul(axle.w);
  };
  const bow = wake(p.rear).add(wake(p.front)).add(wake(p.lead)).toVar();
  const falling = smoothstep(3.41, 9.8, flow.x.negate());
  const swell = smoothstep(0.015, 0.37, bed.z).toVar();
  const rough = turbulence.mul(0.69).add(0.214).add(bow.mul(0.36)).toVar();
  const chop = waves.xy
    .add(sheet.zw.mul(0.58))
    .add(ripples.xz.mul(0.83))
    .add(lace.yw.mul(0.62))
    .add(sparks.xw.mul(0.27));
  const N = normalize(
    normal
      .add(across.mul(bed.y))
      .add(p.bank.mul(chop.x.mul(rough)))
      .add(across.mul(chop.y.mul(rough))),
  ).toVar();
  const mu = clamp(dot(view, N), 0.001, 1);
  const reflected = N.mul(mu.mul(2)).sub(view).toVar();
  const incline = max(0, dot(reflected, p.bank)).mul(0.483);
  const horizon = reflected.y.sub(incline).add(sheet.x.mul(0.047));
  const shadow = riderShade(TSL, p, positionWorld).toVar();
  const transmission = bed.z.mul(shadow.r);
  const direct = max(0, dot(N, p.sun)).mul(transmission);
  const cloud = mix(vec3(0.71, 0.83, 0.94), p.sky.mul(1.61), smoothstep(0, 0.88, horizon));
  const hillside = mix(vec3(0.041, 0.057, 0.022), vec3(0.124, 0.157, 0.067), waves.y.add(0.5));
  const sky = mix(hillside, cloud, smoothstep(-0.14, 0.17, horizon)).mul(swell.mul(0.34).add(0.66));
  const sun = pow(clamp(dot(reflected, p.sun), 0, 1), 269).mul(transmission);
  const fresnel = pow(mu.oneMinus(), 5).mul(0.979).add(0.021);
  const depth = vec3(0.016, 0.056, 0.052).mul(sheet.x.mul(0.7).add(0.91)).mul(direct.mul(1.8).add(0.75));
  const water = mix(depth, sky, fresnel.mul(0.92).add(0.156));
  const head = turbulence.add(bow.mul(0.81)).add(falling.mul(0.18)).sub(stone.mul(0.62));
  const air = sheet.w
    .mul(0.24)
    .add(waves.w.mul(0.47))
    .add(ripples.w.mul(0.52))
    .add(lace.x.mul(0.65))
    .add(sparks.b.mul(0.52))
    .toVar();
  // Air is concentrated in filaments. Cross-currents pull holes into
  // the sheet as it leaves the bed. Keep a wet, dark core in the falls.
  const strands = grain(
    vec2(dt.mul(8.073).add(waves.y), lane.mul(57.12).add(ripples.g.mul(4.22).add(lace.b.mul(0.56)))),
  );
  const streak = strands.x.mul(0.67).add(waves.z.mul(0.64)).add(sheet.r.mul(0.39));
  const broken = smoothstep(0.18, 0.71, bed.x).mul(smoothstep(0.8, 1.22, flow.x).add(arc).min(1));
  const airLoad = air.add(head).add(broken.mul(streak.sub(0.147)));
  const foam = smoothstep(0.37, 1.12, airLoad).toVar();
  const bubbles = p.sky
    .mul(0.89)
    .add(p.beam.mul(direct.mul(0.46).add(0.065)))
    .mul(0.85)
    .mul(ripples.g.mul(0.16).add(1))
    .mul(streak.mul(broken).mul(0.47).add(1));
  const shade = mix(water, bubbles, foam)
    .mul(shadow.mul(0.43).add(0.57))
    .mul(stone.mul(0.56).oneMinus())
    .add(p.beam.mul(sun.mul(2.23)));
  const torn = waves.z.mul(0.129).add(ripples.y.mul(0.11)).add(lace.b.mul(0.069));
  const edge = smoothstep(0.79, 1.079, abs(side).add(torn)).oneMinus();
  const fade = smoothstep(6.72, 7.65, flow.x)
    .oneMinus()
    .mul(smoothstep(30.2, 45.6, flow.x.negate()).oneMinus());
  const cover = clamp(fresnel.add(foam.mul(0.54)).add(sun).add(0.51), 0, 0.979);
  const spray = smoothstep(-0.41, 0.23, air.add(sheet.g.mul(0.77)));
  const feather = smoothstep(0.49, 0.943, abs(veil.x).add(torn.mul(1.37))).oneMinus();
  const holes = smoothstep(-0.61, 0.44, air.add(streak.mul(0.79)));
  const loose = feather.mul(holes.mul(0.81).add(0.19)).mul(arc);
  const tornSheet = mix(TSL.float(1), spray, falling).mul(mix(TSL.float(1), loose, jet));
  const fog = smoothstep(18, 138, distance);
  return {
    position,
    output: vec4(mix(shade, vec3(0.57, 0.69, 0.81), fog.mul(0.37)), cover.mul(edge).mul(fade).mul(tornSheet)),
  };
}
