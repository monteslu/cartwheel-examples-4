// Integrate through a sheared ellipsoid. Sampling its interior instead
// of drawing the seven density slices keeps a grazing view continuous.
export const name = 'sbmist';
export const params = {
  layers: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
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
    const steps = 16;
    const stride = half.mul(2 / steps).toVar();
    const extinction = stride.mul(-0.0155).div(length(velocity)).toVar();
    const direction = axis.mul(stride).toVar();
    const point = middle.sub(axis.mul(half)).add(direction.mul(0.5)).toVar();
    const light = vec3(0).toVar();
    const transmission = float(1).toVar();
    Loop(steps, () => {
      // Bilinear in the slice, linear in height. Half-texel insets stop
      // light leaking between adjacent atlas tiles at grazing angles.
      const layer = point.y.mul(3).add(3).toVar();
      const low = min(5, floor(layer)).toVar();
      const uv = point.xz
        .mul(47.5)
        .add(48)
        .div(96)
        .add(vec2(heart.w, low))
        .mul(vec2(p.sun.w, 1 / 7))
        .toVar();
      const a = texture(p.layers, uv).level(0);
      const b = texture(p.layers, uv.add(vec2(0, 1 / 7))).level(0);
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
