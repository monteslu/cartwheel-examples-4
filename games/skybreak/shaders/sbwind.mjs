// The same wind bends individual blades and turns the reflecting tips
// of the sward beyond them. Coordinates and time are continuous across
// the transitions between terrain meshes.
export function crossHill(TSL, at, time) {
  const { dot, sin, smoothstep, vec3 } = TSL;
  // Long gusts cross the hill obliquely. Smaller eddies travel along
  // the troughs and lift the downwind tips, with no shared loop length.
  const across = dot(at, vec3(0.778, 0.113, 0.61))
    .sub(time.mul(3.81))
    .toVar();
  const along = dot(at, vec3(-0.617, 0.237, 0.786))
    .add(time.mul(0.758))
    .toVar();
  const eddy = sin(across.mul(0.473).add(sin(along.mul(0.384)).mul(1.55)));
  const front = sin(across.mul(0.219).sub(along.mul(0.123)).add(eddy.mul(0.73)));
  const flutter = sin(
    across
      .mul(2.77)
      .add(eddy.mul(1.33))
      .add(sin(along.mul(1.25))),
  );
  const strength = smoothstep(-0.698, 0.953, front.add(eddy.mul(0.71)));
  const gust = strength.mul(0.271).add(eddy.mul(0.093)).add(flutter.mul(0.052)).add(0.041).toVar();
  const crosswind = gust.mul(0.51).sub(eddy.mul(0.139)).add(flutter.mul(0.021));
  return { gust, crosswind, eddy };
}

// Share precisely the same deformation between eye and sun cameras.
export function windOffset(TSL, at, time, flex) {
  const { gust, crosswind } = crossHill(TSL, at, time);
  return TSL.vec3(gust, gust.mul(gust).mul(-0.51), crosswind).mul(flex);
}

// A pair of exactly representable 24-bit integers. Unpack each
// vertex before interpolation so the caster follows the same leaf.
export function sprig(TSL, strip = false) {
  const packed = TSL.abs(TSL.attribute('plume', 'vec2'));
  const high = TSL.floor(packed.mul(1 / 4096));
  const low = packed.sub(high.mul(4096));
  const raw = TSL.vec3(high.x, low.x, high.y).mul(1 / 1365);
  // Wood and loose stone share the strip with the moving plants. In both the
  // daylight and shadow draws the grain coordinates imply zero wind.
  const bend = strip ? TSL.select(low.y.greaterThanEqual(3583), 0, low.y) : low.y;
  return TSL.vec4(raw.mul(raw), bend.mul(1 / 2048));
}
