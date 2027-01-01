// Both the rooftops and the street survey sample a nested pair of
// orthographic shadow maps projected along the afternoon sunlight.
export function districtLight(TSL, image, uv) {
  const { abs, max, smoothstep, texture, mix } = TSL;
  const edge = max(abs(uv.x), abs(uv.y));
  const outer = texture(image, uv.div(3.76).add(.5)).rg;
  const city = texture(image, uv.add(.5)).ba;
  const ray = mix(city, outer, smoothstep(.441, .492, edge))
    .mul(smoothstep(1.701, 1.878, edge).oneMinus()).toVar();
  return { shade: ray.x, ceiling: ray.y.mul(ray.y).mul(255 * 255 / 32) };
}

// A long bank of cloud drifts across the outer hills. The projection
// lies on the ground plane so that a tower and its shadow stay together.
export function cloudLight(TSL, point) {
  const { sin, cos, dot, vec2, smoothstep } = TSL;
  const bank = sin(dot(point, vec2(.0041, -.0034))).add(cos(dot(point, vec2(.0023, .0072))).mul(.85));
  const breaks = sin(dot(point, vec2(.018, .013)).add(bank)).add(sin(dot(point, vec2(.043, -.026))).mul(.48));
  return smoothstep(-.91, .81, bank.add(breaks.mul(.46))).mul(.68).add(.32);
}

// Preserve warm highlights over a cool veil at the bottom of the ravine.
export function aerial(TSL, color, distance, cosine) {
  const { smoothstep, vec3, mix, pow } = TSL;
  const depth = smoothstep(120, 2570, distance).mul(.236)
    .add(smoothstep(1660, 6080, distance).mul(.273)).add(smoothstep(5600, 11050, distance).mul(.265));
  const scatter = vec3(.053, .096, .157).add(vec3(.085, .072, .047).mul(pow(cosine, 4)));
  return mix(color, scatter, depth);
}

// Keep the foothills on the same survey as the road network.
export function streetMaps(TSL,uv) {
  const { vec2, dot } = TSL;
  const rural = vec2(dot(uv, vec2(0.45074, 0.00065)), dot(uv, vec2(0.00084, 0.44792)))
    .add(vec2(0.49413, 0.50314)).toVar();
  const county = rural.sub(0.5);
  const valley = vec2(dot(county, vec2(0.47347, 0.00057)), dot(county, vec2(0.00026, 0.47123)))
    .add(vec2(0.50257, 0.50643));
  return { rural, valley };
}
