// The same wind bends individual blades and turns the reflecting tips
// of the sward beyond them. Coordinates and time are continuous across
// the transitions between terrain meshes.
export function crossHill(TSL, at, time) {
  const { dot, sin, smoothstep, vec3 } = TSL;
  // Long gusts cross the hill obliquely. Smaller eddies travel along
  // the troughs and lift the downwind tips, with no shared loop length.
  const across = dot(at, vec3(.778, .113, .61)).sub(time.mul(3.81)).toVar();
  const along = dot(at, vec3(-.617, .237, .786)).add(time.mul(.758)).toVar();
  const eddy = sin(across.mul(.473).add(sin(along.mul(.384)).mul(1.55)));
  const front = sin(across.mul(.219).sub(along.mul(.123)).add(eddy.mul(.73)));
  const flutter = sin(across.mul(2.77).add(eddy.mul(1.33)).add(sin(along.mul(1.25))));
  const strength = smoothstep(-.698, .953, front.add(eddy.mul(.71)));
  const gust = strength.mul(.271).add(eddy.mul(.093)).add(flutter.mul(.052)).add(.041).toVar();
  const crosswind = gust.mul(.51).sub(eddy.mul(.139)).add(flutter.mul(.021));
  return { gust, crosswind, eddy };
}
