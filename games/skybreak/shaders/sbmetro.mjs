// Real footprints, setbacks and roof levels supply the silhouettes.
// The louvres are integrated out once the spacing falls below a pixel.
export const name = 'sbmetro';
export const params = {
  sun: 'vec3', mapBox: 'vec4',
  shade: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
};
export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { attribute, texture, cameraPosition, positionWorld, dot, max, abs, cross, normalize, select,
    smoothstep, length, dFdx, dFdy, clamp, vec2, vec3, vec4, mix, sin, floor, fract, pow, reflect } = TSL;
  const eye = cameraPosition.sub(positionWorld);
  const uv = attribute('facade', 'vec2');
  const paint = attribute('stone', 'vec3');
  const raw = normalize(cross(dFdx(positionWorld), dFdy(positionWorld))).toVar();
  const normal = select(dot(eye, raw).lessThan(0), raw.negate(), raw);
  const sun = max(0, dot(normal, p.sun));
  // Reproject the facade onto the floor along its light ray. The map
  // holds the elevation of the first wall or shoulder seen by the sun.
  const height = positionWorld.y.sub(p.mapBox.z);
  const projection = positionWorld.xz.sub(p.sun.xz.mul(height.div(p.sun.y)));
  const shadow = texture(p.shade, projection.sub(p.mapBox.xy).div(p.mapBox.w).add(.5));
  const open = smoothstep(8, 32, shadow.g.mul(2040).sub(height)).oneMinus().toVar();
  const direct = vec3(2.31, 1.91, 1.34).mul(sun.mul(open)).add(vec3(.102, .156, .232));
  const cells = abs(fract(uv).sub(0.5));
  const filter = abs(dFdx(uv)).add(abs(dFdy(uv))).mul(0.55).add(0.014);
  const glass = smoothstep(cells.sub(filter), cells.add(filter), vec2(0.427, 0.324));
  const coverage = mix(glass.x.mul(glass.y), 0.55, smoothstep(0.38, 1.1, max(filter.x, filter.y)));
  const detail = smoothstep(.2, .72, max(filter.x, filter.y)).oneMinus();
  const blinds = sin(dot(floor(uv), vec2(257.37, 77.79)).add(paint.b.mul(256))).mul(detail);
  const through = coverage.mul(blinds.mul(0.27).add(0.72)).mul(smoothstep(-0.02, 0, uv.y));
  const reflected = reflect(normalize(eye).negate(), normal);
  // Windows looking down reflect the streets. At glancing angles
  // they pick up strips of sky and the bright tops of office blocks.
  const horizon = reflected.y.add(sin(dot(reflected.xz, vec2(29, 53))).mul(.07));
  const light = smoothstep(-.54, .11, horizon);
  const sky = mix(vec3(.012, .019, .024), vec3(.145, .277, .44), light);
  const glint = pow(max(0, dot(reflected, p.sun)), 128).mul(open);
  const edge = pow(dot(normal, normalize(eye)).oneMinus(), 4);
  const glassColor = sky.mul(edge.mul(.8).add(.46)).add(vec3(3.4, 2.91, 1.73).mul(glint));
  const wall = mix(paint.mul(direct), glassColor, clamp(through, 0, 1));
  const range = length(eye);
  const haze = smoothstep(90, 3460, range).mul(.339).add(smoothstep(2900, 5420, range).mul(.508));
  const color = mix(wall, vec3(.048, .103, .177), haze);
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
