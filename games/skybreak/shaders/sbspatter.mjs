// Rain spatters stay in local coordinates. A rapid sheet breaks into
// a spray of smaller beads around each larger mark. Two different
// projections keep a row of spokes or a hose from smearing into stripes.
export function spatter(TSL, p, rest, finish, light, glint, reach) {
  const { vec2, vec3, dot, fract, floor, max, clamp, mix, smoothstep, texture, dFdx, dFdy, length, Fn, If } =
    TSL;
  const scale = max(length(dFdx(rest)), length(dFdy(rest))).toVar();
  return Fn(() => {
    const paint = finish.toVar();
    If(p.clay.greaterThan(0), () => {
      const cover = clamp(p.clay.mul(reach), 0, 1).toVar();
      const spray = (uv, frequency, seed) => {
        const coord = uv.mul(frequency).add(seed).toVar();
        const shape = texture(p.grain, floor(coord).add(0.5).div(256)).level(0).toVar();
        // Grow each mark only inside its cell. Antialias fine drops
        // before the rider disappears down the trail.
        const local = fract(coord).sub(0.5).sub(shape.xy.sub(0.5).mul(0.49)).toVar();
        const point = vec2(local.x.add(local.y.mul(0.16)), local.y.mul(1.28));
        const radius = shape.z
          .mul(0.163)
          .add(0.078)
          .mul(smoothstep(0, 0.37, cover));
        const d = dot(point, point);
        const aa = clamp(scale.mul(frequency * 0.156), 0.003, 0.053);
        const fall = smoothstep(shape.w, shape.w.add(0.113), cover);
        const fade = smoothstep(0.23, 0.98, scale.mul(frequency)).oneMinus();
        const rim = radius.mul(radius).toVar();
        const alpha = smoothstep(rim.sub(aa), rim.add(aa), d).oneMinus().mul(fade).mul(fall);
        const shine = smoothstep(0.04, 0.18, local.x.sub(local.y.mul(0.77)));
        return vec2(alpha, alpha.mul(shine));
      };
      const fine = spray(rest.xy.add(rest.zx.mul(vec2(0.47, -0.67))), 131, 0.26);
      const spots = spray(rest.zy.add(rest.xz.mul(vec2(-0.76, 0.38))), 49, 7.89);
      const matter = fine.add(spots).toVar();
      const stain = finish.mul(cover.mul(-0.196).add(1));
      const earth = vec3(0.154, 0.067, 0.023).mul(light).add(glint.mul(0.061));
      const mixin = mix(stain, earth, clamp(matter.x.mul(0.83), 0, 1));
      paint.assign(mixin.add(glint.mul(matter.y.mul(0.6).add(cover.mul(0.093)))));
    });
    return paint;
  })();
}
