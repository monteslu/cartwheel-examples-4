import { skyPanel } from './sbpanels.mjs';
// Rain left in the grooves follows the same low points as the tyre
// simulation. Disturbed water reflects the moving cloud deck. Thin
// films darken the aggregate and leave isolated stones exposed.
export function rainFinish({ TSL, p }, q, grass, relief, washes, folds) {
  const {
    Fn,
    If,
    vec2,
    vec3,
    sin,
    pow,
    dot,
    mix,
    positionWorld,
    abs,
    clamp,
    atan,
    max,
    length,
    smoothstep,
    normalize,
    reflect,
    texture,
  } = TSL;
  return (dry, face, normal, eye, sunlit, distance) =>
    Fn(() => {
      const result = dry.toVar();
      If(p.moisture.greaterThan(0), () => {
        const at = vec2(q.y.sub(p.runoff.x).mul(p.runoff.y), 0.5);
        const rut = texture(p.ponds, at).level(0).rg.toVar();
        const across = q.x.sub(rut.r.sub(0.5).mul(0.5)).toVar();
        const width = rut.g.mul(0.48).add(0.17);
        const channel = abs(across.add(folds.x.mul(0.035)).add(washes.z.mul(0.068)));
        const depth = smoothstep(width.mul(0.34), width, channel).oneMinus().mul(rut.g);
        // Broad depressions hold a meniscus. Steep, rapidly draining
        // sections keep a thinner coat and a rougher reflection.
        const stable = smoothstep(0.63, 0.957, face.y);
        const lake = depth
          .mul(stable.mul(0.78).add(0.22))
          .add(washes.r.mul(0.108))
          .sub(relief.mul(6.1))
          .toVar();
        const pool = smoothstep(0.03, 0.3, lake).mul(grass.oneMinus()).toVar();
        const slick = smoothstep(-0.24, 0.17, lake).mul(grass.oneMinus()).toVar();
        // Flow through the rut, driven by the same clock as the replay.
        const metres = q.y.sub(p.wind.mul(0.535));
        const wave = texture(p.field, vec2(q.x.mul(15.7), metres.mul(5.9)).add(washes.rg.mul(0.49)).div(256))
          .level(1.1)
          .rgb.sub(0.5);
        const swell = sin(across.mul(72.3).add(metres.mul(6.4)).add(wave.z.mul(1.5)));
        const behind = p.runoff.z.sub(q.y);
        const wake = smoothstep(-1.1, 1.3, behind).mul(smoothstep(1.3, 10, behind).oneMinus());
        const agitation = wave
          .mul(0.093)
          .add(vec3(0.012, 0, 0.008).mul(swell))
          .mul(wake.mul(2.8).add(1))
          .mul(smoothstep(9, 33, distance).oneMinus());
        const smooth = mix(normal, face, pool.mul(0.58).add(0.36));
        const skin = normalize(smooth.add(agitation)).toVar();
        const ray = reflect(eye.negate(), skin).toVar();
        const angle = clamp(dot(skin, eye), 0, 1);
        const open = smoothstep(-0.125, 0.24, ray.y).toVar();
        // Use the world position and a reflected eye ray to intersect
        // the same layer as sbsky. An explicit LOD softens the reflection.
        const up = max(0, ray.y);
        const drift = positionWorld.xz.sub(vec2(5.4, -2.65).mul(p.wind));
        const bearing = ray.xz.mul(positionWorld.y.negate().add(3270)).add(drift.mul(up)).toVar();
        const az = atan(bearing.x, bearing.y.negate()).mul(0.159154943).add(0.5);
        const el = atan(up.mul(3270), max(0.001, length(bearing)));
        const uv = vec2(az, clamp(el.mul(1.01859164).oneMinus(), 0.002, 0.998));
        const deck = texture(p.deck, skyPanel(TSL, uv))
          .level(pool.mul(-2.9).add(5.6))
          .rgb.toVar();
        const dusk = smoothstep(0.344, 0.574, p.sun.y).oneMinus();
        const cosine = clamp(dot(p.sun, ray), 0, 1).toVar();
        const blue = mix(vec3(0.341, 0.515, 0.65), vec3(0.663, 0.48, 0.322), dusk);
        const horizon = mix(blue, vec3(0.019, 0.135, 0.341), smoothstep(0.03, 0.66, up));
        const sunlight = mix(vec3(0.91, 0.923, 0.857), vec3(1.41, 1.13, 0.76), dusk);
        const cloud = sunlight.mul(deck.g).add(vec3(0.245, 0.296, 0.354).mul(deck.b));
        const sky = horizon.mul(deck.r.mul(0.79).oneMinus()).add(cloud);
        const backdrop = mix(vec3(0.048, 0.073, 0.023), sky, open);
        const glitter = pow(cosine, 73)
          .mul(0.64)
          .add(pow(cosine, 762).mul(3.28))
          .mul(sunlit)
          .mul(deck.r.oneMinus());
        const reflection = backdrop.add(sunlight.mul(glitter));
        const fresnel = pow(angle.oneMinus(), 4.6).mul(0.94).add(0.06);
        const sheen = slick.mul(0.18).add(pool.mul(0.78)).add(0.025);
        const gloss = sheen.mul(fresnel.mul(0.798).add(0.2)).mul(smoothstep(25, 110, distance).oneMinus());
        const saturated = mix(vec3(0.58, 0.594, 0.619), vec3(0.74, 0.821, 0.657), grass).mul(
          slick.mul(-0.35).add(1),
        );
        result.assign(mix(dry.mul(saturated), reflection, gloss));
      });
      return result;
    })();
}
