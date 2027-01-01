export const albedo = { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true, srgb: true };
export const params = {
  earth: albedo,
  sod: albedo,
  field: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  sun: 'vec3',
  grass: 'vec3',
  haze: 'vec4',
};

// Convert a displacement in metres into a gradient on the actual
// triangle. The derivative footprint softens the relief at a distance.
// Orient towards the lens on both backends regardless of screen origin.
export function relief({ TSL, p, base }, albedo, height, specular) {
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
  const normal = normalize(N.sub(gradient.mul(detail.mul(0.66)))).toVar();
  const diffuse = dot(normal, p.sun).sub(dot(N, p.sun));
  const half = normalize(view.add(p.sun));
  const glint = pow(max(0, dot(normal, half)), 32).mul(specular);
  const sunlit = smoothstep(0.19, 0.92, light.r);
  const direct = clamp(diffuse.mul(0.92), -0.51, 0.62).mul(sunlit).add(1);
  const color = albedo.mul(light).mul(direct).add(glint.mul(sunlit));
  // Slight aerial perspective on the far wall, before the cloud banks.
  const depth = distance.mul(p.haze.w);
  const mist = smoothstep(9, 580, depth).mul(0.21).add(smoothstep(100, 2080, depth).mul(0.79));
  return { output: vec4(mix(color.mul(base.color.rgb).add(base.emissive), p.haze.rgb, mist), 1) };
}
