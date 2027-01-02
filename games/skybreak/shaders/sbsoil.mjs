// Reassemble a measured patch over an equilateral triangle lattice.
// Coordinates are metres divided by the width of the scan. All triangles
// sharing a corner see the same piece of the scan at the same rotation.
// Use the gradients *before* the random translation, including on seams.
export function deposit(ctx, map, point) {
  return strata(ctx, map, point).patch;
}

export function strata({ TSL, p }, map, point) {
  const { vec2, vec3, floor, fract, texture, dFdx, dFdy, select, dot, max, step } = TSL;
  const uv = point.toVar();
  const dx = dFdx(uv).toVar(), dy = dFdy(uv).toVar();
  const grid = vec2(uv.x.sub(uv.y.mul(.57735027)), uv.y.mul(1.15470054)).mul(1.27);
  const cell = floor(grid).toVar(), f = fract(grid).toVar();
  const far = f.x.add(f.y).greaterThan(1);
  const w = select(far, vec3(f.x.add(f.y).sub(1), f.y.oneMinus(), f.x.oneMinus()),
    vec3(f.x.add(f.y).oneMinus(), f.x, f.y)).toVar();
  const sample = corner => {
    const offset = texture(p.field, corner.add(.5).div(256)).level(0).toVar();
    const flip = step(.5,offset.zw).mul(2).sub(1).toVar();
    const st = uv.mul(flip).add(offset.xy).toVar();
    const gx = dx.mul(flip).toVar(), gy = dy.mul(flip).toVar();
    const read = where => texture(map, where).grad(gx,gy);
    return { pixel: read(st).toVar(), height: v => read(st.add(v.mul(flip))).a };
  };
  const a = sample(select(far,cell.add(1),cell));
  const b = sample(cell.add(vec2(1,0)));
  const c = sample(cell.add(vec2(0,1)));
  // Favour protruding stones without allowing a sample to carry any
  // weight across the opposite edge. Normalise RGB and elevation together.
  const h = vec3(a.pixel.a,b.pixel.a,c.pixel.a).add(.32);
  const core = w.mul(h).toVar();
  const weights = core.mul(core).mul(core).mul(w).toVar();
  const k = weights.div(max(.00001,dot(weights,vec3(1)))).toVar();
  const patch = a.pixel.mul(k.x).add(b.pixel.mul(k.y)).add(c.pixel.mul(k.z)).toVar();
  // A magnified texel covers several fragment quads. Differentiate
  // each scan in material space before blending to keep a continuous
  // normal across a chip, even when the next chip is much higher.
  const slope = (height, radius) => {
    const h = v => dot(vec3(a.height(v),b.height(v),c.height(v)),k);
    const u = vec2(radius,0), v = vec2(0,radius);
    const grad = vec2(h(u).sub(h(u.negate())),h(v).sub(h(v.negate())))
      .mul(height / (2 * radius)).toVar();
    return vec2(dot(grad,dx),dot(grad,dy));
  };
  return { patch, slope };
}
