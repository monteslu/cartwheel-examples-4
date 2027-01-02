// Integrate through a sheared ellipsoid. Sampling its interior instead
// of drawing the density slices keeps a grazing view continuous.
export const name = 'sbmist';
export const params = {
  layers: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
  wind: 'float',
  sun: 'vec4', // Direction to the sun and reciprocal atlas column count.
};

export function surface({ TSL, p, caster }) {
  if (caster) return {};
  const {
    Fn,
    Loop,
    If,
    Discard,
    float,
    vec2,
    vec3,
    vec4,
    attribute,
    positionWorld,
    cameraPosition,
    normalize,
    texture,
    dot,
    max,
    min,
    pow,
    mix,
    floor,
    exp,
    sqrt,
    sin,
    length,
  } = TSL;
  const heart = attribute('plume', 'vec4');
  const shape = attribute('basis', 'vec4');
  const integrate = Fn(() => {
    const local = v => vec3(v.x, v.y, v.z.sub(v.x.mul(shape.w))).mul(shape.xyz);
    const ray = normalize(positionWorld.sub(cameraPosition)).toVar();
    const velocity = local(ray).toVar();
    const axis = normalize(velocity).toVar();
    // Start on the front face of the enclosing box to avoid subtracting
    // nearly equal squared distances for a wisp far down the valley.
    const face = local(positionWorld.sub(heart.xyz)).toVar();
    const middle = face.sub(axis.mul(dot(axis, face))).toVar();
    const chord = dot(middle, middle).oneMinus().toVar();
    If(chord.lessThanEqual(0), () => {
      Discard();
    });
    const half = sqrt(max(0, chord)).toVar();
    // The eddies use the same clock as the moving grass, so pausing
    // or winding the replay backwards also stops or reverses the flow.
    const gust = vec3(0.123, -0.209, 0.147).mul(p.wind).add(heart.w.mul(7.85)).toVar();
    const steps = 32;
    const levels = 15; // LEVELS in mist.inc
    const stride = half.mul(2 / steps).toVar();
    const extinction = stride.mul(-0.0196).div(length(velocity)).toVar();
    const direction = axis.mul(stride).toVar();
    const point = middle.sub(axis.mul(half)).add(direction.mul(0.5)).toVar();
    const light = vec3(0).toVar();
    const transmission = float(1).toVar();
    Loop(steps, () => {
      // Bilinear in the slice, linear in height. Half-texel insets stop
      // light leaking between adjacent atlas tiles at grazing angles.
      // Pin the warp to zero at the shell to keep samples inside their column.
      const falloff = max(0, dot(point, point).oneMinus()).toVar();
      const drift = sin(point.zxy.mul(4.4).add(point.yzx.mul(2.2)).add(gust));
      const flow = point.add(drift.mul(vec3(0.052, 0.12, 0.064)).mul(falloff)).toVar();
      const layer = flow.y.add(1).mul((levels - 1) / 2).toVar();
      const low = min(levels - 2, floor(layer)).toVar();
      const uv = flow.xz
        .mul(47.5)
        .add(48)
        .div(96)
        .add(vec2(heart.w, low))
        .mul(vec2(p.sun.w, 1 / levels))
        .toVar();
      const a = texture(p.layers, uv).level(0);
      const b = texture(p.layers, uv.add(vec2(0, 1 / levels))).level(0);
      const sample = mix(a, b, layer.sub(low)).toVar();
      const visibility = exp(extinction.mul(sample.a)).toVar();
      light.addAssign(sample.rgb.mul(transmission).mul(visibility.oneMinus()));
      transmission.mulAssign(visibility);
      point.addAssign(direction);
    });
    const opacity = transmission.oneMinus().toVar();
    const silver = pow(max(0, dot(ray, p.sun.xyz)), 7)
      .mul(0.63)
      .add(1);
    return vec4(light.mul(silver).div(max(0.0001, opacity)), opacity);
  });
  return { output: integrate() };
}
