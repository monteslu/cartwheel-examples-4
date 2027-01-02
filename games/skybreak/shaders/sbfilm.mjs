// Expose the grass and stones as the ground passes under the lens.
// The sensor coordinates and velocity are projected onto the course
// by exposeTrail. Resolve in linear radiance for a single display pass.
export const name = 'sbfilm';
export const params = {
  film: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
  depth: { texture: true, depth: true },
  air: { texture: true, wrap: 'clamp', filter: 'linear' },
  shadow: { texture: true, wrap: 'clamp', filter: 'linear' },
  pixel: 'vec2', planes: 'vec4', c2w: 'mat4', mapBox: 'vec4', sun: 'vec3', inversion: 'vec3',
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
// Filter out broad patches in a fixed per-pixel random field. A sin
// lattice shows up as diagonal ridges in smooth, backlit mist.
function grainAt(TSL, pixel) {
  const address = pixel.x.toUint().add(pixel.y.toUint().mul(16384)).toVar();
  const sample = delta => TSL.hash(address.add(TSL.uint(delta)));
  const ring = sample(1).add(sample(16384)).add(sample(0xffffffff)).add(sample(0xffffc000));
  return TSL.clamp(sample(0).sub(ring.mul(.25)).mul(.79).add(.5), .01, .99);
}

// Follow the view ray only through the layer occupied by the cloud.
// A street, the opposite ridge and the top of a tower all terminate
// the integral at their own distance. The sheet can lie below the
// camera at the start and above it before the descent is over.
function cloudSea(TSL, p, depthTexture, uv, backdrop) {
  const { Fn, If, Loop, float, vec2, vec3, vec4, dot, max, min, texture, abs,
    exp, mix, clamp, smoothstep, select, fract, floor, pow, length, normalize, Break } = TSL;
  // The line finishes on a shelf 260 m above the streets. Leave
  // clear air below the inversion for the last sprint out of the fog.
  const lift = 196;
  const maxSteps = 320;
  return Fn(() => {
    const result = backdrop.toVar();
    If(p.inversion.z.greaterThan(.5), () => {
      const eyePoint = p.c2w.mul(vec4(0, 0, 0, 1)).xyz.toVar();
      const origin = eyePoint.xz.sub(p.mapBox.xy).toVar();
      const eye = eyePoint.y.sub(p.mapBox.z).toVar();
      const view = uv.mul(2).sub(1).mul(vec2(16/9, -1)).mul(p.planes.z);
      const ray = p.c2w.mul(vec4(view, -1, 0)).xyz.toVar();
      const z = texture(depthTexture, uv).level(0).r.toVar();
      const reverse = mix(z.oneMinus(), z, p.planes.w);
      const near = p.planes.x, far = p.planes.y;
      const t = near.mul(far).div(near.add(reverse.mul(far.sub(near)))).toVar();
      const distance = ray.mul(t).toVar();
      const range = length(distance).toVar();
      const cosine = dot(normalize(ray), p.sun).toVar();
      const height = eye.add(distance.y).toVar();
      const site = origin.add(distance.xz).toVar();
      const enabled = range.greaterThan(40).and(min(eye,height).lessThan(709+lift)).and(max(eye,height).greaterThan(66+lift));
      If(enabled, () => {
        const span = p.mapBox.w.mul(3.76).toVar();
        const drift = p.inversion.xy.toVar();
        const travel = site.sub(origin).toVar();
        const dz = height.sub(eye).toVar();
        const safe = select(dz.lessThan(0),min(-.01,dz),max(.01,dz));
        const lower = float(66+lift).sub(eye).div(safe);
        const upper = float(709+lift).sub(eye).div(safe);
        const first = max(0,min(lower,upper)).toVar();
        const last = min(1,max(lower,upper)).toVar();
        // Allocate more samples near the camera. The jitter is fixed
        // in screen space, so a still or paused view stays still.
        const jitter = grainAt(TSL, floor(uv.div(p.pixel))).toVar();
        const spread = max(0,last.sub(first)).toVar();
        const warp = clamp(spread.mul(range).mul(.000315),0,.77).toVar();
        // A grazing ray can cover kilometres of air. Integrate longer
        // paths more finely, with a fractional last step. Changing
        // the number of steps must not move earlier samples suddenly.
        const count = clamp(spread.mul(range).mul(.127),112,maxSteps).toVar();
        const hStep = float(1).div(count).toVar();
        const spanAt = u => first.add(spread.mul(u).mul(warp.mul(u.sub(1)).add(1)));
        const evening = smoothstep(.344,.574,p.sun.y).oneMinus().toVar();
        const phase = pow(clamp(cosine,0,1),8).toVar();
        const forward = mix(vec3(.88,.838,.74),vec3(1.03,.721,.429),evening)
          .mul(phase.mul(.64).add(.84)).toVar();
        const shade = mix(vec3(.176,.238,.317),vec3(.138,.169,.26),evening).toVar();
        const emission = vec3(0).toVar();
        const through = float(1).toVar();
        // Each new level walks to an independent column of the noise
        // field. Interpolating in height lets a moving bank roll over
        // a pinnacle without an upright seam or a screen-aligned shell.
        const eddy = (xy,z) => {
          const base = floor(z).toVar();
          const sample = level => {
            const index = xy.add(vec2(187,353).mul(level));
            return texture(p.air,fract(index.div(1023)).mul(1023/1024).add(.5/1024)).level(0).a;
          };
          return mix(sample(base),sample(base.add(1)),smoothstep(0,1,z.sub(base))).sub(.5);
        };
        const column = uv => texture(p.air,uv).level(0).b;
        Loop(maxSteps, ({ i }) => {
          If(through.lessThan(.006).or(float(i).greaterThanEqual(count)), () => { Break(); });
          const start = spanAt(float(i).mul(hStep)).toVar();
          const end = spanAt(min(1,float(i).add(1).mul(hStep))).toVar();
          const time = mix(start,end,jitter).toVar();
          const segment = end.sub(start).mul(range).toVar();
          const here = origin.add(travel.mul(time)).toVar();
          const h = eye.add(dz.mul(time)).toVar();
          const local = here.sub(drift).toVar();
          const uv = local.div(span).add(.5).toVar();
          const edge = smoothstep(.354,.486,max(abs(uv.x.sub(.5)),abs(uv.y.sub(.5)))).oneMinus();
          const bank = column(uv).toVar();
          const coarse = eddy(local.mul(.0148).add(drift.mul(.0018)),h.mul(.0182)).toVar();
          const fine = smoothstep(8,24,segment).oneMinus().toVar();
          const billow = eddy(local.yx.mul(.049).add(coarse.mul(1.3)),h.mul(.043).add(coarse))
            .mul(fine).toVar();
          const top = bank.mul(462).add(161+lift).add(coarse.mul(138)).add(billow.mul(52)).toVar();
          const bottom = float(201+lift).sub(bank.mul(91)).add(coarse.mul(63));
          const depth = top.sub(h).toVar();
          const fill = smoothstep(.29,.56,bank.add(coarse.mul(.31)).add(billow.mul(.13)));
          const density = smoothstep(-12,49,depth).mul(smoothstep(0,83,h.sub(bottom))).mul(fill)
            .mul(edge).mul(smoothstep(52,215,time.mul(range))).toVar();
          // Look up-sun from within the volume. A neighbouring bank
          // can block the low evening sun even on an exposed turret.
          const obstacle = column(uv.add(p.sun.xz.mul(131).div(span)))
            .mul(462).add(161+lift).sub(h).sub(p.sun.y.mul(131));
          const optical = max(0,depth).mul(.0138).add(max(0,obstacle).mul(.012));
          const map = here.sub(p.sun.xz.mul(h.div(p.sun.y))).div(span).add(.5).toVar();
          const ridge = texture(p.shadow,map).level(2).g;
          const sky = smoothstep(-45,63,h.sub(ridge.mul(ridge).mul(255*255/32)));
          const sunny = texture(p.air,map).level(1).r.mul(.7).add(.3).mul(sky.mul(.81).add(.19));
          const shine = exp(optical.negate()).mul(.79).add(.225).mul(sunny);
          const bounced = shade.mul(sky.mul(.39).add(.61)).add(forward.mul(shine));
          const haze = exp(time.mul(range).mul(-.000145));
          const light = mix(vec3(.206,.279,.38),bounced,haze);
          const transmit = exp(density.mul(segment).mul(-.0156)).toVar();
          emission.addAssign(light.mul(transmit.oneMinus()).mul(through));
          through.mulAssign(transmit);
        });
        // Put the moving shadow on the town and the sides of the gorge.
        const plane = max(0,float(299+lift).sub(height)).div(p.sun.y);
        const farUV = site.add(p.sun.xz.mul(plane)).sub(drift).div(span);
        const cover = smoothstep(.32,.61,column(farUV.add(.5))).mul(smoothstep(112+lift,412+lift,height).oneMinus())
          .mul(smoothstep(.348,.49,max(abs(farUV.x),abs(farUV.y))).oneMinus());
        const under = backdrop.mul(vec3(1).sub(vec3(.57,.49,.35).mul(cover)));
        result.assign(under.mul(through).add(emission));
      });
    });
    return result;
  })();
}

// Estimate the horizon above visible surfaces on a series of slices.
// The closer of each side of the depth slope keeps a handlebar or a
// foreground flower from inheriting the normal of the far mountain.
function shelter(TSL, p, uv, radiance) {
  const { Fn, If, Loop, float, vec2, vec3, dot, cross, normalize, max, min, clamp, abs,
    mix, smoothstep, sin, cos, texture, fract, floor, select, sqrt } = TSL;
  return Fn(() => {
    const reconstruct = at => {
      const z = texture(p.depth, at).level(0).r.toVar();
      const reverse = mix(z.oneMinus(), z, p.planes.w);
      const near = p.planes.x, far = p.planes.y;
      const d = near.mul(far).div(near.add(reverse.mul(far.sub(near)))).toVar();
      return vec3(at.mul(2).sub(1).mul(vec2(16/9, -1)).mul(p.planes.z), -1).mul(d).toVar();
    };
    const here = reconstruct(uv);
    const depth = here.z.negate().toVar();
    const result = radiance.toVar();
    If(depth.lessThan(180), () => {
      const side = v => {
        const a = here.sub(reconstruct(uv.sub(v))).toVar();
        const b = reconstruct(uv.add(v)).sub(here).toVar();
        return select(abs(a.z).lessThan(abs(b.z)), a, b);
      };
      const dx = side(vec2(p.pixel.x, 0));
      const dy = side(vec2(0, p.pixel.y));
      const n = normalize(cross(dy, dx)).toVar();
      const footprint = depth.mul(p.planes.z).mul(2).mul(p.pixel.y).toVar();
      const radius = min(footprint.mul(62), depth.mul(.083).add(.173)).min(2.84).toVar();
      const pixels = floor(uv.div(p.pixel));
      const grain = grainAt(TSL, pixels).toVar();
      const turns = 12;
      const angle = grain.mul(2 * Math.PI / turns);
      const dir = vec2(cos(angle), sin(angle)).toVar();
      const coverage = float(0).toVar();
      const rotation = 2 * Math.PI / turns;
      Loop(turns, () => {
        const horizon = float(0).toVar();
        const reach = dir.mul(p.pixel).mul(radius.div(footprint)).toVar();
        // Exponential spacing gives the spring of a brake lever and a
        // larger hollow in the tread samples at their own scale.
        Loop(5, ({ i }) => {
          const stride = TSL.exp2(float(i).add(grain.mul(.45)).sub(4.65)).toVar();
          const at = uv.add(reach.mul(stride)).toVar();
          const delta = reconstruct(at).sub(here).toVar();
          const d2 = dot(delta, delta).toVar();
          const elevation = dot(delta, n).div(sqrt(d2.add(footprint.mul(footprint).mul(.53))));
          const fade = smoothstep(.014, 1, d2.div(radius.mul(radius))).oneMinus();
          const frame = max(abs(at.x.sub(.5)), abs(at.y.sub(.5)));
          const occult = elevation.sub(.104).mul(fade).mul(smoothstep(.493, .5, frame).oneMinus());
          horizon.assign(max(horizon, occult));
        });
        coverage.addAssign(horizon.mul(horizon.add(.21)));
        const v = dir.mul(Math.cos(rotation)).add(vec2(dir.y.negate(), dir.x).mul(Math.sin(rotation)));
        dir.assign(v);
      });
      // Open skylight fills creases as the sun drops. Keep the faint
      // amber component scattered back into the shadow by the soil.
      const occ = clamp(coverage.div(turns), 0, .72).mul(smoothstep(68, 180, depth).oneMinus());
      result.assign(radiance.mul(vec3(1).sub(vec3(.84, .91, 1).mul(occ))));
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
  const focused = longFocus(TSL, p.film, uv, center, p.aperture, motion).toVar();
  const shaded = shelter(TSL, p, uv, focused).toVar();
  const exposed = cloudSea(TSL, p, p.depth, uv, shaded).mul(p.exposure).toVar();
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
