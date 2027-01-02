export const name = 'fsstock';
export const params = {
  still: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
  shutter: 'vec4',
  glass: 'vec4',
  water: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
};

// The window target sees one exposure. The scene target stores linear
// colour, including highlights above 1. The display and all HUD text
// remain sharp. The rider moves with the camera while the road sweeps past.
export function surface({ TSL, p, caster }) {
  if (caster) return {};
  const { vec2, vec3, vec4, positionGeometry, varying, texture, dot, abs, max, min, clamp, smoothstep, mix } =
    TSL;
  const xy = varying(positionGeometry).xy.toVar();
  const q = xy.add(p.glass.zw);
  // Gentle barrel distortion through a curved double shield. Keep the
  // centre of the field neutral so bends still line up at speed.
  const r2 = dot(q, q).toVar();
  const warp = r2.mul(0.0155).sub(0.029).mul(p.glass.x);
  const uv = xy.add(q.mul(warp)).mul(vec2(0.5, -0.5)).add(0.5).toVar();
  const frame = texture(p.still, uv).toVar();
  const image = TSL.Fn(() => {
    // Project an eight millisecond shutter along the velocity of this
    // part of the scene. A close car crosses more of the lens than a
    // headland at the same screen position. Reject the rider and sharp
    // changes of range when integrating either side of the exposure.
    const result = frame.rgb.toVar();
    const offset = uv.sub(0.5);
    const ray = offset.mul(vec2(3.5555556, 2)).mul(p.shutter.w);
    const oblique = TSL.sqrt(dot(ray, ray).add(1));
    const inverse = frame.a
      .oneMinus()
      .div(0.84)
      .mul(smoothstep(0.061, 0.154, frame.a));
    const drift = offset.mul(p.shutter.z).sub(p.shutter.xy);
    const step = drift.mul(oblique).mul(inverse).mul(0.004).toVar();
    const pixels = step.mul(vec2(1920, 1080));
    const span = dot(pixels, pixels).toVar();
    TSL.If(span.greaterThan(0.143), () => {
      const reach = step.div(TSL.sqrt(span.div(361).add(1))).toVar();
      const total = frame.rgb.toVar();
      const count = TSL.float(1).toVar();
      for (let k = -12; k <= 12; k++) {
        if (!k) continue;
        const hit = texture(p.still, uv.add(reach.mul(k / 12)))
          .level(0)
          .toVar();
        const close = smoothstep(0.063, 0.264, abs(hit.a.sub(frame.a))).oneMinus();
        const w = close
          .mul(smoothstep(0.101, 0.16, hit.a))
          .mul(1 - 0.32 * (k / 12) ** 2)
          .toVar();
        total.addAssign(hit.rgb.mul(w));
        count.addAssign(w);
      }
      result.assign(total.div(count));
    });
    return result;
  })();
  // Light scatters around the solar disc and the twin headlamps. Sample
  // two staggered radii, keeping the low-contrast verge out of the halo.
  const ring = (x, y) => {
    const sample = texture(p.still, uv.add(vec2(x / 1920, y / 1080))).rgb;
    return max(0, sample.sub(0.693));
  };
  const near = ring(-3, 2).add(ring(3, -2)).add(ring(-2, -3)).add(ring(2, 3));
  const far = ring(1, -8).add(ring(-1, 8)).add(ring(-8, -1)).add(ring(8, 1));
  const throughGlass = TSL.Fn(() => {
    const light = image.add(near.mul(0.047)).add(far.mul(0.017)).mul(1.077).toVar();
    TSL.If(p.glass.x.greaterThan(0.5), () => {
      // Light reflected between the two interfaces. The ghost moves
      // against the ground on the chin bar and towards the sky on top.
      const dome = smoothstep(0.48, 1.86, r2);
      const echo = texture(p.still, vec2(0.498, 0.509).sub(q.mul(vec2(0.39, 0.438))))
        .level(0)
        .rgb.toVar();
      light.mulAssign(mix(vec3(1), vec3(0.763, 0.868, 0.922), dome));
      light.addAssign(echo.mul(vec3(0.062, 0.079, 0.088)).mul(dome));
      TSL.If(p.glass.y.greaterThan(0.5), () => {
        // The thin rim refracts a wider field than the flatter centre
        // of each bead. Sample three rays across the defocused image.
        const cap = texture(p.water, uv.sub(p.glass.zw.mul(vec2(-0.5, 0.5))))
          .level(0)
          .toVar();
        const n = cap.rg.sub(cap.a.mul(0.5)).mul(2.53).toVar();
        const base = uv.sub(n.mul(vec2(0.053, 0.094)));
        const lens = texture(p.still, base)
          .level(0)
          .rgb.add(texture(p.still, base.add(vec2(0.002, 0.007))).level(0).rgb)
          .add(texture(p.still, base.sub(vec2(0.004, 0.003))).level(0).rgb)
          .div(3);
        const scatter = dot(n, n).mul(0.32).oneMinus();
        const catchLight = smoothstep(0.115, 0.622, dot(n, vec2(0.42, -0.91)));
        const meniscus = n.y.mul(0.247).add(scatter);
        const wet = lens.mul(meniscus).add(vec3(0.24, 0.27, 0.312).mul(catchLight));
        light.assign(mix(light, wet, cap.a.mul(0.466).add(cap.b.mul(0.423))));
      });
      // Out-of-focus gasket and the sunlit lip. The cut is flatter at
      // the brow, dipping toward the chin, with space to see the apex.
      const xx = q.x.mul(q.x);
      const edge = q.y.mul(q.y).add(xx.mul(xx).mul(0.49)).add(xx.mul(0.073)).add(q.y.mul(0.083)).toVar();
      const lip = smoothstep(1.13, 1.211, edge).mul(smoothstep(1.174, 1.312, edge).oneMinus());
      const seal = smoothstep(1.12, 1.289, edge);
      const lining = vec3(0.0048, 0.006, 0.0095).add(echo.mul(0.041));
      const flare = vec3(0.121, 0.064, 0.029).mul(smoothstep(0.2, 0.93, q.y.negate()));
      light.addAssign(
        light
          .mul(vec3(0.226, 0.294, 0.319))
          .add(flare)
          .mul(lip),
      );
      light.assign(mix(light, lining, seal));
    });
    return light;
  })();
  const light = throughGlass;
  const luma = dot(light, vec3(0.2126, 0.7152, 0.0722));
  const grade = mix(vec3(0.862, 0.949, 1.071), vec3(1.058, 1.031, 0.978), smoothstep(0.023, 0.22, luma));
  const corner = dot(xy, xy).mul(0.091).oneMinus();
  const exposed = max(0, light.mul(grade).sub(0.0013)).mul(corner);
  const high = max(0, exposed.sub(0.712));
  const rolled = exposed.sub(high).add(high.div(high.mul(3.37).add(1)));
  return { output: vec4(rolled, 1) };
}
