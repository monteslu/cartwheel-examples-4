// Real footprints, setbacks and roof levels supply the silhouettes.
// The louvres are integrated out once the spacing falls below a pixel.
export const name = 'sbmetro';
export const params = { sun: 'vec3' };
export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { attribute, cameraPosition, positionWorld, dot, max, abs, cross, normalize, select,
    smoothstep, length, dFdx, dFdy, clamp, vec2, vec3, vec4, mix, sin, floor, fract, pow, reflect } = TSL;
  const eye = cameraPosition.sub(positionWorld);
  const uv = attribute('facade', 'vec2');
  const paint = attribute('stone', 'vec3');
  const raw = normalize(cross(dFdx(positionWorld), dFdy(positionWorld))).toVar();
  const normal = select(dot(eye, raw).lessThan(0), raw.negate(), raw);
  const sun = max(0, dot(normal, p.sun));
  const direct = vec3(1.58, 1.23, 0.86).mul(sun).add(vec3(0.161, 0.211, 0.317));
  const cells = abs(fract(uv).sub(0.5));
  const filter = abs(dFdx(uv)).add(abs(dFdy(uv))).mul(0.55).add(0.014);
  const glass = smoothstep(cells.sub(filter), cells.add(filter), vec2(0.427, 0.324));
  const coverage = mix(glass.x.mul(glass.y), 0.55, smoothstep(0.38, 1.1, max(filter.x, filter.y)));
  const blinds = sin(dot(floor(uv), vec2(257.37, 77.79)).add(paint.b.mul(256)));
  const through = coverage.mul(blinds.mul(0.27).add(0.72)).mul(smoothstep(-0.02, 0, uv.y));
  const reflected = reflect(normalize(eye).negate(), normal);
  const light = smoothstep(-0.44, 0.23, reflected.y);
  const sky = mix(vec3(0.012, 0.023, 0.041), vec3(0.27, 0.5, 0.75), light);
  const glint = pow(max(0, dot(reflected, p.sun)), 139);
  const wall = mix(paint.mul(direct), sky.add(vec3(2.2, 1.86, 1.55).mul(glint)), clamp(through, 0, 1));
  const haze = smoothstep(100, 3700, length(eye)).mul(0.384);
  const color = mix(wall, vec3(0.069, 0.143, 0.225), haze);
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
