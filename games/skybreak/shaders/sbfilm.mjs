// Expose the grass and stones as the ground passes under the lens.
// The sensor coordinates and velocity are projected onto the course
// by exposeTrail. Resolve in linear radiance for a single display pass.
export const name = 'sbfilm';
export const params = {
  film: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
  exposure: 'float',
};

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { attribute, vec2, vec3, vec4, texture, mix, max, dot, smoothstep } = TSL;
  const ray = attribute('sensor', 'vec4');
  const uv = ray.xy;
  const sample = (at) => texture(p.film, at).rgb;
  // Camera-mounted gear stays sharp while the passing ground blurs.
  const center = texture(p.film, uv).toVar();
  // Integrate in linear light. Exclude any handlebar or glove caught
  // by a background ray, including partially covered edge pixels.
  let sum = center.rgb;
  let weight = TSL.float(1);
  for (let tap = 1; tap <= 7; tap++) {
    const shift = ray.zw.mul(center.a).mul(tap / 7);
    const a = texture(p.film, uv.add(shift)).toVar();
    const b = texture(p.film, uv.sub(shift)).toVar();
    const w = 1 - .41 * (tap / 7) ** 2;
    sum = sum.add(a.rgb.mul(a.a).add(b.rgb.mul(b.a)).mul(w));
    weight = weight.add(a.a.add(b.a).mul(w));
  }
  const exposed = sum.div(weight).mul(p.exposure).toVar();
  // Thin scatter around bright sky, the sunlit lip and specular glints.
  // Two offset crosses keep the halo round across the 16:9 frame.
  const scatter = (a, b) => {
    const st = uv.add(vec2(a / 1920, b / 1080));
    return max(sample(st).mul(p.exposure).sub(0.59), 0);
  };
  const halo = scatter(-3, 0).add(scatter(0, -3)).add(scatter(3, 0)).add(scatter(0, 3))
    .add(scatter(-6, -6).add(scatter(-6, 6)).add(scatter(6, -6)).add(scatter(6, 6)).mul(0.48));
  const light = exposed.add(halo.mul(0.018)).toVar();
  // Preserve the blue of open shade and the warmer direct sun.
  const luma = dot(light, vec3(0.213, 0.715, 0.072));
  const sun = smoothstep(0.019, 0.16, luma);
  const grade = mix(vec3(0.88, 0.97, 1.12), vec3(1.055, 1.046, 1.018), sun);
  const offset = uv.sub(0.5);
  const falloff = dot(offset, offset).mul(0.24).oneMinus();
  const film = light.mul(grade).mul(falloff).add(0.0011).toVar();
  // A soft shoulder keeps bright sky detail even on leaving a shadow.
  const over = max(film.sub(0.64), 0);
  const color = film.sub(over).add(over.div(over.mul(2.78).add(1)));
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
