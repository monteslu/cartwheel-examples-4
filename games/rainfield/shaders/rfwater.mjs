// rainfield: the lakes. The water is a MeshPhysicalMaterial with transmission (it refracts the land under it); this
// surface tints what it lets through by how deep the water is at each point (the geometry's `depth` attribute, metres,
// written by src/view.c): clear teal over the shallows, then a deep blue-green that hides the bottom. It mirrors the
// dusk (a gradient from the warm horizon to the violet overhead, the sun's glow, stronger at grazing angles and
// rippled by the normal map), and draws a broken line of bright foam where the water meets the shore (the `shore`
// attribute: metres to the nearest dry ground).
//   shallow, deep   the tints; foam: its colour, foam.a how wide the line is (m)
//   sun             xyz toward the sun (world, unit), w the time in seconds
//   noise           a tiling noise (red): the foam's breaks
export const name = 'rfwater';
export const params = { shallow: 'color', deep: 'color', foam: 'color', sun: 'vec4', noise: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true } };

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { normalView, attribute, smoothstep, mix, vec2, vec3, vec4, float, normalize, dot, max, pow, reflect, positionView, positionWorld, cameraWorldMatrix, texture, clamp } = TSL;
  const depth = attribute('depth', 'float');
  const shore = attribute('shore', 'float');
  const k = smoothstep(0.0, 0.8, depth).toVar();
  const tint = mix(p.shallow.rgb, p.deep.rgb, k);
  // the sky in the water
  const V = normalize(positionView.negate());
  const n = normalize(mix(normalView, base.normal, 0.55)); // the ripples move the mirror, a little
  const ndv = max(dot(n, V), 0);
  const fres = float(0.2).add(pow(float(1).sub(ndv), 2).mul(0.6));
  const R = normalize(cameraWorldMatrix.mul(vec4(reflect(V.negate(), n), 0)).xyz).toVar();
  const sun = p.sun.xyz;
  const g = max(dot(R, sun), 0);
  const hs = max(dot(normalize(vec2(R.x, R.z)), normalize(vec2(p.sun.x, p.sun.z))), 0);
  const sky = mix(mix(vec3(0.42, 0.27, 0.46), vec3(1.2, 0.55, 0.26), pow(hs, 2.5)), vec3(0.16, 0.12, 0.32), smoothstep(0.05, 0.7, R.y))
    .add(vec3(1.2, 0.55, 0.22).mul(pow(g, 6))).add(vec3(3.0, 1.7, 0.8).mul(pow(g, 120)));
  // foam: a line along the shore, broken and drifting
  const t = p.sun.w;
  const fn = texture(p.noise, positionWorld.xz.mul(1.3).add(vec2(t.mul(0.05), t.mul(0.03)))).x;
  
  const line = float(1).sub(smoothstep(p.foam.a.mul(0.25), p.foam.a, shore));
  const foam = clamp(line.mul(fn.mul(0.5).add(0.55)), 0, 1).toVar();
  const body = p.deep.rgb.mul(k.mul(0.22));
  return {
    color: vec4(mix(tint.mul(base.color.rgb), vec3(1, 1, 1), foam), 1),
    emissive: base.emissive.add(sky.mul(fres).mul(float(1).sub(foam))).add(body).add(p.foam.rgb.mul(foam)),
    roughness: mix(base.roughness, float(0.6), foam),
  };
}
