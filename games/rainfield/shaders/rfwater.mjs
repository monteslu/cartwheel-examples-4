// rainfield: the lakes. The water is a MeshPhysicalMaterial with transmission (it refracts the land under it); this
// surface makes it one smooth, continuous sheet:
//  - the tint follows how deep the water is (the geometry's `depth` attribute, metres, which src/view.c smooths across
//    the cells so a lake shades from its shallows to its middle with no step at a cell's edge): clear teal over the
//    shallows, then a deep blue-green that hides the bottom;
//  - the ripples are the same in every direction: two layers of the ripple normal map read in world metres, one
//    turned against the other and drifting the other way, gentle enough that the surface never streaks;
//  - the dusk sky is mirrored in it (a gradient from the warm horizon to the violet overhead and the sun's glow), soft
//    and weighted by a fresnel term, so it shows most where the eye meets the water at a slant;
//  - a broken line of bright foam runs where the water meets the shore (the `shore` attribute: metres to the nearest
//    dry ground).
//   shallow, deep   the tints; foam: its colour, foam.a how wide the line is (m)
//   sun             xyz toward the sun (world, unit), w the time in seconds
//   noise           a tiling noise (red): the foam's breaks
//   ripples         a tiling normal map of soft wavelets
export const name = 'rfwater';
export const params = {
  shallow: 'color', deep: 'color', foam: 'color', sun: 'vec4',
  noise: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  ripples: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
};

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { attribute, smoothstep, mix, vec2, vec3, vec4, float, normalize, dot, max, pow, reflect, positionView, positionWorld,
    cameraWorldMatrix, cameraViewMatrix, texture, clamp } = TSL;
  const motion = attribute('motion', 'vec4');
  const frost = smoothstep(0.06, 0.8, motion.z);
  const speed = clamp(TSL.length(motion.xy).mul(1.65).add(motion.w), 0, 1);
  const depth = attribute('depth', 'float');
  const shore = attribute('shore', 'float');
  const t = p.sun.w;
  const k = smoothstep(0.0, 0.9, depth).toVar();
  const tint = mix(p.shallow.rgb, p.deep.rgb, k);
  // the ripples: two layers in world metres, the second turned about 37 degrees and drifting against the first
  const xz = positionWorld.xz;
  // Crossfade two drifting samples so changing currents never stretch a ripple indefinitely.
  const phase = TSL.fract(t.mul(0.72));
  const slip = motion.xy.mul(0.45);
  const a = xz.sub(slip.mul(phase));
  const b = xz.sub(slip.mul(TSL.fract(phase.add(0.5))));
  const blend = TSL.abs(phase.mul(2).sub(1));
  // The patch mask covers the island once. Its two channels move
  // independently even when the boiled lake has no horizontal current.
  const drift = vec2(TSL.sin(t.mul(0.91)), TSL.sin(t.mul(1.27))).mul(0.021);
  const field = texture(p.noise, xz.mul(1 / 16).add(0.5).add(drift)).yz.toVar();
  const warp = field.sub(0.5);
  const bubbles = q => texture(p.noise, q.mul(1.17).add(warp.mul(0.86)).sub(drift.mul(3))).x;
  const flecks = mix(bubbles(a), bubbles(b), blend);
  const patches = smoothstep(0.34, 0.71, field.x.mul(0.46).add(field.y.mul(0.54)));
  const froth = smoothstep(0.53, 0.92, flecks).mul(patches);
  const veins = float(1).sub(smoothstep(0.004,0.038,TSL.abs(texture(p.noise,xz.mul(0.75)
    .add(texture(p.noise,xz.mul(1 / 16).add(0.5)).yz)).x.sub(0.5))));
  const uv1 = xz.mul(0.16).add(vec2(t.mul(0.011), t.mul(0.006)));
  const uv2 = vec2(xz.x.mul(0.8).sub(xz.y.mul(0.6)), xz.x.mul(0.6).add(xz.y.mul(0.8))).mul(0.29).sub(vec2(t.mul(0.007), t.mul(0.012)));
  const r1 = texture(p.ripples, uv1.add(warp.mul(0.16))).xy.mul(2).sub(1);
  const r2 = texture(p.ripples, uv2.sub(warp.mul(0.13))).xy.mul(2).sub(1);
  const surge = mix(texture(p.ripples,a.mul(0.48).add(warp.mul(0.24))).xy,texture(p.ripples,b.mul(0.48).add(warp.mul(0.24))).xy,blend);
  const slope = r1.add(r2).mul(0.235).add(surge.sub(0.5).mul(speed).mul(0.56)).mul(frost.oneMinus());
  const nW = normalize(vec3(slope.x, float(1), slope.y));
  const n = normalize(cameraViewMatrix.mul(vec4(nW, 0)).xyz).toVar();
  // the sky in the water, soft, by fresnel
  const V = normalize(positionView.negate());
  const ndv = clamp(dot(n, V), 0, 1);
  const fres = float(0.12).add(pow(float(1).sub(ndv), 3).mul(0.9));
  const R = normalize(cameraWorldMatrix.mul(vec4(reflect(V.negate(), n), 0)).xyz).toVar();
  const sun = p.sun.xyz;
  const g = max(dot(R, sun), 0);
  const hs = max(dot(normalize(vec2(R.x, R.z)), normalize(vec2(p.sun.x, p.sun.z))), 0);
  const sky = mix(mix(vec3(0.46, 0.30, 0.50), vec3(1.15, 0.58, 0.30), pow(hs, 2.0)), vec3(0.20, 0.16, 0.38), smoothstep(0.0, 0.75, R.y))
    .add(vec3(1.0, 0.50, 0.22).mul(pow(g, 5))).add(vec3(2.2, 1.3, 0.6).mul(pow(g, 60)));
  // foam: a line along the shore, broken and drifting
  const fn = texture(p.noise, xz.mul(1.3).add(warp).add(vec2(t.mul(0.05), t.mul(0.03)))).x;
  const line = float(1).sub(smoothstep(p.foam.a.mul(0.06), p.foam.a.mul(fn.mul(1.25).add(0.45)), shore));
  const foam = clamp(line.mul(fn.mul(0.94).add(0.22)).add(speed.mul(froth).mul(0.54)), 0, 1).toVar();
  // Sample banks of sunset cloud along the reflected ray. Break the highlights
  // with the surface slope, then fade them near the lip and under ice.
  const mirror = R.xz.div(max(R.y, 0.24)).mul(0.37).add(vec2(t.mul(0.002),0));
  const bank = smoothstep(0.49, 0.71, texture(p.noise, mirror).x);
  const glint = vec3(0.91, 0.56, 0.32).mul(bank).mul(smoothstep(0.12, 0.65, shore));
  const body = p.deep.rgb.mul(k.mul(0.42));
  const ice = vec3(0.26,0.68,0.87).add(veins.mul(0.47));
  return {
    color: vec4(mix(mix(tint.mul(base.color.rgb), vec3(1, 1, 1), foam),ice,frost), 1),
    normal: n,
    emissive: base.emissive.add(sky.add(glint.mul(frost.oneMinus())).mul(fres).mul(float(1).sub(foam))).add(body).add(p.foam.rgb.mul(foam)).add(ice.mul(frost).mul(0.52)),
    roughness: mix(base.roughness, float(0.6), max(foam,frost)),
  };
}
