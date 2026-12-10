// rainfield: the lakes. The water is a MeshPhysicalMaterial with transmission (it refracts the land under it and
// reflects the dusk sky); this surface tints what it lets through by how deep the water is at each point (the
// geometry's `depth` attribute, metres, written by src/view.c): clear over the shallows, teal, then a deep blue-green
// that hides the bottom, and a pale edge of foam where it meets the shore.
export const name = 'rfwater';
export const params = { shallow: 'color', deep: 'color', foam: 'color' }; // foam.a: how thick the foam edge is (m)

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { attribute, smoothstep, mix, vec4, float } = TSL;
  const depth = attribute('depth', 'float');
  const k = smoothstep(0.0, 0.9, depth);
  const tint = mix(p.shallow.rgb, p.deep.rgb, k);
  const edge = float(1).sub(smoothstep(0.0, p.foam.a, depth));
  return {
    color: vec4(tint.mul(base.color.rgb), 1),
    emissive: base.emissive.add(p.foam.rgb.mul(edge.mul(edge))).add(p.deep.rgb.mul(k.mul(0.08))),
    roughness: mix(base.roughness, float(0.35), edge),
  };
}
