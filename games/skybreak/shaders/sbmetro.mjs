import { districtLight, cloudLight, aerial } from './sbvalley.mjs';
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
  const projected = projection.sub(p.mapBox.xy).toVar();
  const { ceiling } = districtLight(TSL, p.shade, projected.div(p.mapBox.w));
  const cloud = cloudLight(TSL, projected);
  const open = smoothstep(3.5, 12, ceiling.sub(height)).oneMinus().mul(cloud).toVar();
  const canyon = smoothstep(.5, 21, height).mul(.48).add(.52);
  // Higher floors see sky between the surrounding buildings. Inside
  // the cast shadow, light from the warm riverbank still reaches glass.
  const reach = smoothstep(17, 176, height);
  const indirect = vec3(.159, .218, .284).mul(canyon).add(vec3(.067, .079, .091).mul(reach));
  const direct = vec3(2.83, 2.45, 1.82).mul(sun.mul(open)).add(indirect);
  const cells = abs(fract(uv).sub(0.5));
  const filter = abs(dFdx(uv)).add(abs(dFdy(uv))).mul(0.55).add(0.014);
  const glass = smoothstep(cells.sub(filter), cells.add(filter), vec2(0.427, 0.324));
  const coverage = mix(glass.x.mul(glass.y), 0.55, smoothstep(0.38, 1.1, max(filter.x, filter.y)));
  const detail = smoothstep(.2, .72, max(filter.x, filter.y)).oneMinus();
  const blind = sin(dot(floor(uv), vec2(257.37, 77.79)).add(paint.b.mul(256))).mul(detail);
  const through = coverage.mul(blind.mul(.24).add(.77)).mul(smoothstep(-.02, 0, uv.y));
  const reflected = reflect(normalize(eye).negate(), normal);
  // Windows looking down reflect the streets. At glancing angles
  // they pick up strips of sky and the bright tops of office blocks.
  const horizon = reflected.y.add(sin(dot(reflected.xz, vec2(29, 53))).mul(.07));
  const light = smoothstep(-.54, .11, horizon);
  // The reflected streets run from shady lanes to bright stone
  // facades. Keep a sheet of windows coherent across each floor.
  const slash = dot(positionWorld.xz, vec2(.012, .045)).sub(positionWorld.y.mul(.029));
  const ribbon = sin(slash.add(sin(slash.mul(.407)).mul(3.74)).add(horizon.mul(39)));
  const masonry = smoothstep(.24, .84, ribbon.add(blind.mul(.47))).mul(reach);
  const lower = mix(vec3(.017, .027, .038), vec3(.105, .113, .126), masonry);
  const sky = mix(lower, vec3(.167, .284, .44), light);
  const glint = pow(max(0, dot(reflected, p.sun)), 128).mul(open);
  const edge = pow(dot(normal, normalize(eye)).oneMinus(), 4);
  const glassColor = sky.mul(edge.mul(.8).add(.46)).add(vec3(3.4, 2.91, 1.73).mul(glint));
  // Weather darkens roof edges and the strip under the eaves. The
  // clumps of foliage have their own negative marker in the facade UV.
  const roof = smoothstep(-1.42, -1, uv.y).mul(smoothstep(-.02, 0, uv.y).oneMinus());
  const margin = max(cells.x, cells.y);
  const parapet = smoothstep(.408, .494, margin).mul(roof).mul(detail);
  const mottled = sin(dot(positionWorld, vec3(1.24, 2.31, .79)))
    .mul(sin(dot(positionWorld, vec3(-1.05, .45, 2.15))));
  const nearby = smoothstep(660, 1810, length(eye)).oneMinus();
  const patina = mottled.mul(nearby).mul(roof.mul(.084).add(.056)).add(1).sub(parapet.mul(.49));
  const wall = mix(paint.mul(direct).mul(patina), glassColor, clamp(through, 0, 1));
  const cosine = max(0, dot(normalize(eye).negate(), p.sun));
  const color = aerial(TSL, wall, length(eye), cosine);
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
