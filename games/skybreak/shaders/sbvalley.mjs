// Both the rooftops and the street survey sample a nested pair of
// orthographic shadow maps projected along the afternoon sunlight.
export function districtLight(TSL, image, uv) {
  const { abs, max, smoothstep, texture, mix } = TSL;
  const edge = max(abs(uv.x), abs(uv.y));
  const outer = texture(image, uv.div(2.17).add(.5)).rg;
  const city = texture(image, uv.add(.5)).ba;
  const ray = mix(city, outer, smoothstep(.441, .492, edge))
    .mul(smoothstep(.98, 1.084, edge).oneMinus()).toVar();
  return { shade: ray.x, ceiling: ray.y.mul(ray.y).mul(255 * 255 / 32) };
}

// A long bank of cloud drifts across the outer hills. The projection
// lies on the ground plane so that a tower and its shadow stay together.
export function cloudLight(TSL, point) {
  const { sin, cos, dot, vec2, smoothstep } = TSL;
  const bank = sin(dot(point, vec2(.0041, -.0034))).add(cos(dot(point, vec2(.0023, .0072))).mul(.85));
  const breaks = sin(dot(point, vec2(.018, .013)).add(bank)).add(sin(dot(point, vec2(.043, -.026))).mul(.48));
  return smoothstep(-.91, .81, bank.add(breaks.mul(.46))).mul(.71).add(.29);
}

// Preserve warm highlights over a cool veil at the bottom of the ravine.
export function aerial(TSL, color, distance, cosine) {
  const { smoothstep, vec3, mix, pow } = TSL;
  const depth = smoothstep(100, 2280, distance).mul(.31)
    .add(smoothstep(1290, 5310, distance).mul(.38)).add(smoothstep(4170, 10420, distance).mul(.235));
  const scatter = vec3(.032, .078, .138).add(vec3(.085, .072, .047).mul(pow(cosine, 4)));
  return mix(color, scatter, depth);
}
