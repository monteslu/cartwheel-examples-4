// rainfield: the island's ground and rock. One surface for the plot's land, its cliff sides and the rock hanging
// under it, from world position and normal (no uv layout): moss and grass on the flats, patchy (deep moss, bright
// young grass, dry straw, a fine grain of tufts); rock on every steep face in strata, bands of warm sandstone and
// blue slate warped along the cliff, darker the deeper under the island; water's caustics on wet ground.
// The vertex colour carries the shading the land works out per vertex (crevices, wet ground, the terraces' banding);
// the geometry's `lw` attribute (x: glow of a coming tremor, y: how wet) adds the ember glow and the caustics.
//   noise   a tiling noise (red)
//   time    seconds (the caustics' drift)
export const name = 'rfland';
export const params = { noise: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true }, time: 'float' };

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { positionWorld, normalWorld, attribute, texture, mix, smoothstep, vec2, vec3, vec4, float, clamp, abs, pow, max } = TSL;
  const P = positionWorld;
  const up = normalWorld.y;
  const flat = smoothstep(0.72, 0.92, up).toVar();
  const lw = attribute('lw', 'vec2');
  const plot = P.xz.mul(1 / 16).add(0.5);
  const field = texture(p.noise, plot).yz.toVar();
  const nA = field.x, nB = field.y;
  const warpUV = field.sub(0.5);
  const nC = texture(p.noise, P.xz.mul(2.9).add(warpUV.mul(0.7))).x;
  // grass and moss
  let grass = mix(vec3(0.018, 0.14, 0.063), vec3(0.33, 0.63, 0.072), smoothstep(0.28, 0.74, nA));
  grass = mix(grass, vec3(0.70, 0.52, 0.089), smoothstep(0.62, 0.82, nB).mul(0.35));
  grass = grass.mul(nC.mul(0.68).add(0.68));
  // rock in strata: bands by height, warped along the face
  const h = P.x.add(P.z).add(warpUV.y.mul(0.68));
  const warp = texture(p.noise, vec2(h.mul(0.05), P.y.mul(0.03))).x;
  // A bed can pinch out entirely. Sample several heights along a broken
  // seam rather than cycling the same bands down every cliff.
  const seam = P.y.add(warp.mul(1.5)).add(nB.mul(0.7));
  const bed = texture(p.noise, vec2(h.mul(0.042), seam.mul(0.127))).x;
  const b1 = smoothstep(0.31, 0.68, bed);
  const b2 = texture(p.noise, vec2(h.mul(0.165), seam.mul(0.83))).x;
  const streak = texture(p.noise, vec2(h.mul(0.62), P.y.mul(0.39)).add(warpUV)).x;
  let rock = mix(vec3(0.57, 0.315, 0.176), vec3(0.13, 0.125, 0.22), b1);
  rock = rock.mul(b2.mul(0.46).add(0.77)).mul(streak.mul(0.76).add(0.63));
  // under the island: darker and bluer the deeper it hangs
  const deep = clamp(P.y.negate().mul(0.11), 0, 1);
  rock = mix(rock, rock.mul(vec3(0.45, 0.45, 0.6)), deep);
  // moss creeping over the tops of the cliffs
  const creep = smoothstep(0.55, 0.75, texture(p.noise, vec2(h.mul(0.21), P.y.mul(0.5)).add(warpUV.mul(0.35))).x).mul(smoothstep(0.05, 0.52, up)).mul(0.8);
  rock = mix(rock, vec3(0.095, 0.38, 0.045), creep);
  // a coming tremor's cells: the ground darkens to scorched red and glows from within (lw.x swells and fades)
  const col = mix(mix(rock, grass, flat).mul(base.color.rgb), vec3(0.20, 0.035, 0.015), clamp(lw.x.mul(0.75), 0, 0.75));
  // caustics on wet ground (the water above shows them through its refraction)
  const c1 = texture(p.noise, P.xz.mul(0.85).add(warpUV).add(vec2(p.time.mul(0.031), p.time.mul(0.017)))).x;
  const c2 = texture(p.noise, vec2(P.x.sub(P.z.mul(0.6)), P.z.add(P.x.mul(0.6))).add(warpUV.yx).add(vec2(p.time.mul(-0.022), p.time.mul(0.027)))).x;
  const caust = pow(clamp(float(1).sub(abs(c1.sub(c2)).mul(7)), 0, 1), 5).mul(lw.y).mul(flat);
  const emissive = base.emissive.add(vec3(0.9, 0.16, 0.025).mul(lw.x.mul(0.5))).add(vec3(0.35, 0.65, 0.7).mul(caust.mul(0.35)));
  const rough = mix(mix(base.roughness.mul(0.93), base.roughness, flat), float(0.38), lw.y);
  return { color: vec4(col, 1), emissive, roughness: rough };
}
