// Expose the grass and stones as the ground passes under the lens.
// The sensor coordinates and velocity are projected onto the course
// by exposeTrail. Resolve in linear radiance for a single display pass.
export const name = 'sbfilm';
export const params = {
  film: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
  exposure: 'float',
  aperture: 'float',
};

// Focus on a patch under the centre of the lens. Several rays favour
// a distant subject if only a stray stalk crosses it. With the camera
// pointed down at the verge the subject can be a few metres away.
function longFocus(TSL, film, uv, centre, range, rgb) {
  return TSL.Fn(() => {
    const { float, vec2, vec3, texture, smoothstep, mix, sin, cos, dot, fract, If, Loop, max, clamp } = TSL;
    const result = rgb.toVar();
    If(range.greaterThan(0), () => {
      let panel = texture(film, vec2(0.5, 0.5)).level(0).a;
      for (let i = 0; i < 12; i++) {
        const yaw = 2.39996323 * i;
        const r = 16 * Math.sqrt(i + 1);
        const p = vec2(0.5 + (Math.sin(yaw) * r) / 1920, 0.5 + (Math.cos(yaw) * r) / 1080);
        panel = panel.add(texture(film, p).level(0).a);
      }
      const focus = smoothstep(0.054, 0.65, panel.div(13)).toVar();
      const front = vec3(0).toVar();
      const count = float(0).toVar();
      const background = vec3(0).toVar();
      const clear = float(0).toVar();
      const rear = max(0, centre.a.sub(focus)).toVar();
      const here = max(0, focus.sub(centre.a)).toVar();
      // Let nearby stems spill beyond their silhouettes. When focusing
      // close, protect sharp edges by gathering the background separately.
      const spin = fract(dot(uv, vec2(1293.52, 351.41))).mul(6.283185);
      Loop(64, ({ i }) => {
        const radius = TSL.sqrt(float(i).add(0.25).div(64));
        const angle = spin.add(float(i).mul(2.3999632));
        const delta = vec2(cos(angle), sin(angle)).mul(radius).mul(range).div(vec2(1920, 1080));
        const sample = texture(film, uv.add(delta)).level(0).toVar();
        const weight = smoothstep(radius.sub(0.073), radius.add(0.073), focus.sub(sample.a));
        const outside = smoothstep(0.76, 0.94, sample.a);
        const farSide = smoothstep(centre.a.sub(0.16), centre.a.add(0.02), sample.a).mul(
          smoothstep(radius.sub(0.081), radius.add(0.081), rear),
        );
        const behind = mix(outside, farSide, smoothstep(0, 0.063, rear));
        front.addAssign(sample.rgb.mul(weight));
        count.addAssign(weight);
        background.addAssign(sample.rgb.mul(behind));
        clear.addAssign(behind);
      });
      const near = front.div(max(1, count));
      const far = background.div(max(1, clear));
      const cover = clamp(count.div(64), 0, 1);
      const blur = max(smoothstep(0, 0.38, here), smoothstep(0.02, 0.27, rear));
      const hidden = mix(centre.rgb, far, blur.mul(smoothstep(0, 3, clear)));
      result.assign(mix(hidden, near, cover));
    });
    return result;
  })();
}
export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { attribute, vec2, vec3, vec4, texture, mix, max, dot, smoothstep } = TSL;
  const ray = attribute('sensor', 'vec4');
  const uv = ray.xy;
  const sample = at => texture(p.film, at).rgb;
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
    const w = 1 - 0.41 * (tap / 7) ** 2;
    sum = sum.add(a.rgb.mul(a.a).add(b.rgb.mul(b.a)).mul(w));
    weight = weight.add(a.a.add(b.a).mul(w));
  }
  const exposed = longFocus(TSL, p.film, uv, center, p.aperture, sum.div(weight)).mul(p.exposure).toVar();
  // Thin scatter around bright sky, the sunlit lip and specular glints.
  // Two offset crosses keep the halo round across the 16:9 frame.
  const scatter = (a, b) => {
    const st = uv.add(vec2(a / 1920, b / 1080));
    return max(sample(st).mul(p.exposure).sub(0.59), 0);
  };
  const halo = scatter(-3, 0)
    .add(scatter(0, -3))
    .add(scatter(3, 0))
    .add(scatter(0, 3))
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
