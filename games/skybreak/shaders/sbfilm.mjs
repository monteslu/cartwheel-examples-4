// Expose the grass and stones as the ground passes under the lens.
// The sensor coordinates and velocity are projected onto the course
// by exposeTrail. Resolve in linear radiance for a single display pass.
export const name = 'sbfilm';
export const params = {
  film: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
  exposure: 'float',
  aperture: 'float',
  visor: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
  splash: 'float',
  wheel: 'vec3',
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
// A near drop on the goggles is outside the eye's focal plane.
// Sample the ground and the bright sky through the curved surface
// before the exposure shoulder, so a bright reflection rolls off too.
function wetGlass(TSL, p, uv, radiance) {
  const { Fn, If, dot, vec2, vec3, texture, mix } = TSL;
  return Fn(() => {
    const result = radiance.toVar();
    If(p.splash.greaterThan(0), () => {
      const bead = texture(p.visor,uv).level(0).toVar();
      If(bead.a.greaterThan(0), () => {
        const direction = bead.rg.mul(255).sub(128).div(96).toVar();
        const rim = TSL.clamp(dot(direction,direction),0,1);
        const warp = direction.mul(vec2(.031,.055)).mul(rim.mul(.71).add(.52));
        const at = uv.sub(warp);
        const sample = (u,v) => texture(p.film,at.add(vec2(u/1920,v/1080))).level(0).rgb;
        const blurred = sample(-2,-5).add(sample(3,6)).add(sample(-4,3)).add(sample(5,-2))
          .mul(p.exposure).mul(.25);
        const cap = blurred.mul(rim.mul(-.37).add(.92)).mul(vec3(.91,.97,1.023));
        const reflected = vec3(.94,.966,1).mul(bead.b.mul(.625).add(rim.mul(.047)));
        result.assign(mix(radiance,cap.add(reflected),bead.a.mul(.91)));
      });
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
  // Read the actual range of this blade or patch of soil. A dip
  // underneath an airborne rider can be twenty metres away. A vertical
  // bank beside the same camera can be within reach of the grip.
  const motion = TSL.Fn(() => {
    const { abs, If, float, sqrt } = TSL;
    const result = center.rgb.toVar();
    const near = center.a.oneMinus();
    const active = smoothstep(.035, .151, center.a).mul(smoothstep(.045, .118, near));
    // Zero is fixed gear. The narrow band below the nearest grass
    // stores foreshortening of the tyre lugs around the moving axle.
    const tyre = a => smoothstep(.03, .043, a).mul(smoothstep(.116, .135, a).oneMinus());
    const rim = tyre(center.a).mul(p.wheel.z).toVar();
    const projection = TSL.clamp(center.a.sub(.043).div(.073), 0, 1);
    const rolling = p.wheel.xy.mul(projection);
    const step = mix(ray.zw.mul(near).mul(active), rolling, rim).toVar();
    const pixels = step.mul(vec2(1920, 1080));
    const length2 = dot(pixels, pixels).toVar();
    If(length2.greaterThan(.15), () => {
      // Cap the screen-space span so the grass resolves as a sweep.
      // Integrate linear radiance, rejecting the near edge of a glove,
      // a rider passing the lens or a sharp break in range.
      const reach = step.div(sqrt(length2.div(324).add(1))).toVar();
      const sum = center.rgb.toVar();
      const weight = float(1).toVar();
      for (let t = -12; t <= 12; t++) {
        if (!t) continue;
        const at = uv.add(reach.mul(t / 12));
        const hit = texture(p.film, at).level(0).toVar();
        const same = smoothstep(.095, .31, abs(hit.a.sub(center.a))).oneMinus();
        const bank = smoothstep(.123, .156, hit.a).mul(same);
        const w = mix(bank, tyre(hit.a), rim).mul(1 - .43 * (t / 12) ** 2).toVar();
        sum.addAssign(hit.rgb.mul(w));
        weight.addAssign(w);
      }
      result.assign(sum.div(weight));
    });
    return result;
  })();
  const exposed = longFocus(TSL, p.film, uv, center, p.aperture, motion).mul(p.exposure).toVar();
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
  const light = wetGlass(TSL, p, uv, exposed.add(halo.mul(0.018))).toVar();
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
