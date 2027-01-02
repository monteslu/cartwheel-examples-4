export const leaves = {
  canopy: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
  grove: 'vec4',
};

// Four rotated taps retain the thin strokes thrown by seed heads. Test
// depth in metres, after correcting for empty samples along each edge.
// Limit the falloff to the small light camera rather than the view lens.
export function undergrowth(TSL, p, at) {
  const { Fn, If, float, vec2, dot, smoothstep, texture, max, abs } = TSL;
  return Fn(() => {
    const rel = at.sub(p.grove.xyz).toVar();
    const plane = vec2(dot(rel, p.axisU), dot(rel, p.axisV)).mul(p.grove.w).toVar();
    const radius = max(abs(plane.x), abs(plane.y));
    const shade = float(0).toVar();
    If(radius.lessThan(0.498), () => {
      const z = dot(rel, p.sun).add(32).toVar();
      const uv = plane.add(0.5).toVar();
      const project = (x, y) => {
        const depth = texture(p.canopy, uv.add(vec2(x / 4096, y / 4096)))
          .level(0)
          .toVar();
        const along = depth.r.add(depth.g.div(255)).mul(64).sub(z.mul(depth.a));
        return smoothstep(0.0018, 0.012, along).mul(depth.a);
      };
      const cast = project(-0.75, -0.26)
        .add(project(0.75, 0.26))
        .add(project(-0.26, 0.75))
        .add(project(0.26, -0.75));
      const fade = smoothstep(0.373, 0.497, radius)
        .oneMinus()
        .mul(smoothstep(23, 31, abs(z.sub(32))).oneMinus());
      shade.assign(cast.mul(0.25).mul(fade));
    });
    return shade;
  })();
}
