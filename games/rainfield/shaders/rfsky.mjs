// rainfield: the dusk round the island. The dome is a sphere far out; this surface gives its every pixel the colour of
// the sky in that direction, lit by nothing else: above the horizon a gradient from the amber horizon to indigo with
// the sun's glow, below it the sea of cloud the island floats over, a layer of soft cloud far under it whose tops
// take the low sun on the side that faces it and whose hollows sink into violet shadow, drifting slowly.
//   sun     xyz toward the sun (world, unit), w the time in seconds (the drift)
//   noise   a tiling noise (red), the cloud's shapes
export const name = 'rfsky';
export const params = { sun: 'vec4', noise: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true } };

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { positionWorld, cameraPosition, normalize, dot, max, min, pow, mix, smoothstep, vec2, vec3, vec4, float, texture, exp, clamp, select, length } = TSL;
  const d = normalize(positionWorld.sub(cameraPosition)).toVar();
  const sun = p.sun.xyz;
  const g = max(dot(d, sun), 0).toVar();
  // the horizon: warm toward the sun's side, lilac away from it
  const hsun = normalize(vec2(p.sun.x, p.sun.z)); // (from the parameter: a swizzle of a swizzle stops Tint)
  const dh = d.xz.div(max(length(d.xz), 0.0001));
  const side = max(dot(dh, hsun), 0).toVar();
  const horizon = mix(vec3(0.42, 0.27, 0.46), vec3(1.25, 0.56, 0.26), pow(side, 1.6));
  const glow = vec3(1.1, 0.5, 0.2).mul(pow(g, 5).mul(0.9)).add(vec3(2.4, 1.3, 0.6).mul(pow(g, 60)));
  // above: horizon, violet, indigo, the sun's disc
  const up = d.y;
  const sky = mix(mix(horizon, vec3(0.20, 0.13, 0.34), smoothstep(0.0, 0.22, up)), vec3(0.035, 0.04, 0.12), smoothstep(0.18, 0.75, up))
    .add(glow).add(vec3(12, 8, 4).mul(smoothstep(0.9993, 0.9997, g)));
  // below: the cloud layer, a plane far under the island, read where this ray meets it
  const down = max(up.negate(), 0.02);
  const t = min(cameraPosition.y.add(70).div(down), 4000).toVar();
  const q = cameraPosition.xz.add(d.xz.mul(t)).add(vec2(p.sun.w.mul(0.9), p.sun.w.mul(0.35)));
  // Wind bends large banks. A faster, finer layer breaks their sunlit rim.
  const curl = texture(p.noise, q.mul(0.0016)).yz.sub(0.5);
  const uv = q.mul(0.0032).add(curl.mul(0.032));
  const n1 = texture(p.noise, uv).x;
  const n2 = texture(p.noise, uv.mul(2.6).add(vec2(0.37, 0.61))).x;
  const wisps = texture(p.noise, uv.mul(5.93).add(curl).sub(p.sun.w.mul(0.003))).x;
  const dens = n1.mul(0.61).add(n2.mul(0.29)).add(wisps.mul(0.10)).toVar();
  // the light on the tops: the cloud thins toward the sun on the lit side
  const lit = texture(p.noise, uv.add(hsun.mul(0.018))).x.mul(0.68).add(texture(p.noise, uv.mul(2.6).add(vec2(0.37, 0.61)).add(hsun.mul(0.05))).x.mul(0.32));
  const light = clamp(dens.sub(lit).mul(7).add(0.45), 0, 1);
  const cover = smoothstep(0.375, 0.61, dens);
  const shade = vec3(0.104, 0.068, 0.32), tops = vec3(1.25, 0.55, 0.34);
  const cloud = mix(shade, tops, light).mul(float(0.75).add(side.mul(0.5)));
  const gap = vec3(0.013, 0.022, 0.106);
  // the low sun's light scattered in the haze over the cloud on its side
  const warm = vec3(0.44, 0.155, 0.045).mul(pow(side, 1.8)).mul(smoothstep(0.15, 0.85, down).oneMinus());
  let sea = mix(gap, cloud, cover).add(glow.mul(0.6)).add(warm);
  // haze with distance: the far clouds melt into the horizon
  const haze = float(1).sub(exp(t.mul(-0.00065)));
  sea = mix(sea, horizon.add(glow.mul(0.5)), clamp(haze, 0, 1));
  const c = select(up.greaterThan(0), sky, sea);
  // (the material is white and dark: its colour and glow keep their places in the program)
  return { output: vec4(c.mul(base.color.rgb).add(base.emissive), 1) };
}
