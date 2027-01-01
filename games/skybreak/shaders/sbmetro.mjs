import { districtLight, cloudLight, aerial } from './sbvalley.mjs';
// Real footprints, setbacks and roof levels supply the silhouettes.
// The louvres are integrated out once the spacing falls below a pixel.
export const name = 'sbmetro';
export const params = {
  sun: 'vec3', mapBox: 'vec4',
  rooftops: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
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
  const eyeRay = normalize(eye).negate().toVar();
  const reflected = reflect(eyeRay, normal).toVar();
  // Reproject the facade onto the floor along its light ray. The map
  // holds the elevation of the first wall or shoulder seen by the sun.
  const height = positionWorld.y.sub(p.mapBox.z);
  const projection = positionWorld.xz.sub(p.sun.xz.mul(height.div(p.sun.y)));
  const projected = projection.sub(p.mapBox.xy).toVar();
  const { ceiling } = districtLight(TSL, p.shade, projected.div(p.mapBox.w));
  const cloud = cloudLight(TSL, projected);
  const open = smoothstep(4.5, 14, ceiling.sub(height)).oneMinus().mul(cloud).toVar();
  // Estimate how much of the hemisphere the opposite block cuts out.
  // Coarser levels measure the average skyline between the towers.
  const site = positionWorld.xz.sub(p.mapBox.xy).toVar();
  const grid = site.div(p.mapBox.w).add(.5).toVar();
  const uvEdge = abs(grid.sub(.5));
  const survey = smoothstep(.392, .487, max(uvEdge.x, uvEdge.y)).oneMinus();
  const front = normal.xz.div(p.mapBox.w);
  const altitude = tap => tap.r.mul(tap.r).mul(255 * 255 / 32);
  const near = texture(p.rooftops, grid.add(front.mul(16))).level(1.6).toVar();
  const far = texture(p.rooftops, grid.add(front.mul(76))).level(3.7).toVar();
  const skyline = smoothstep(3, 39, altitude(near).sub(height)).mul(.51)
    .add(smoothstep(15, 94, altitude(far).sub(height)).mul(.49));
  const skyView = skyline.mul(survey).oneMinus().toVar();
  const reach = smoothstep(17, 176, height);
  const indirect = vec3(.165, .218, .325).mul(skyView.mul(.78).add(.39))
    .add(vec3(.112, .103, .092).mul(reach)).add(near.gba.mul(.102).mul(survey));
  const direct = vec3(3.75, 3.21, 2.36).mul(sun.mul(open)).add(indirect);
  const cells = abs(fract(uv).sub(0.5));
  const filter = abs(dFdx(uv)).add(abs(dFdy(uv))).mul(0.55).add(0.014);
  const glass = smoothstep(cells.sub(filter), cells.add(filter), vec2(0.427, 0.324));
  const coverage = mix(glass.x.mul(glass.y), 0.55, smoothstep(0.38, 1.1, max(filter.x, filter.y)));
  const detail = smoothstep(.2, .72, max(filter.x, filter.y)).oneMinus();
  const blind = sin(dot(floor(uv), vec2(257.37, 77.79)).add(paint.b.mul(256))).mul(detail);
  const through = coverage.mul(blind.mul(.24).add(.77)).mul(smoothstep(-.02, 0, uv.y));
  // On a near-vertical facade, the view from the ridge usually
  // reflects another roof. Trace out to the street intersection and
  // shorten the ray where it encounters the block across the road.
  const run = clamp(height.div(max(.149, reflected.y.negate())), 4, 730).toVar();
  const delta = reflected.xz.mul(run).div(p.mapBox.w).toVar();
  const mid = texture(p.rooftops, grid.add(delta.mul(.36))).level(.8).toVar();
  const next = texture(p.rooftops, grid.add(delta.mul(.7))).level(1.02).toVar();
  const hit = smoothstep(-3, 8, altitude(mid).sub(height.add(reflected.y.mul(run).mul(.36))));
  const farther = smoothstep(-3, 8, altitude(next).sub(height.add(reflected.y.mul(run).mul(.7))));
  const portion = mix(mix(1, .7, farther), .36, hit);
  const tile = texture(p.rooftops, grid.add(delta.mul(portion))).level(1.17).toVar();
  const aim = site.add(delta.mul(portion).mul(p.mapBox.w));
  const cast = aim.sub(p.sun.xz.mul(altitude(tile).div(p.sun.y)));
  const shadeAtRoof = texture(p.shade, cast.div(p.mapBox.w).add(.5)).level(.6).a;
  const warm = smoothstep(-5, 14, altitude(tile).sub(shadeAtRoof.mul(shadeAtRoof).mul(255*255/32)));
  const stone = tile.gba.mul(warm.mul(.95).add(.154)).add(vec3(.036,.05,.078));
  const reflectedCity = mix(vec3(.055,.083,.121), stone, survey);
  const horizon = reflected.y.add(sin(dot(reflected.xz, vec2(29, 53))).mul(.047));
  const sky = mix(reflectedCity, vec3(.29, .443, .663), smoothstep(-.48, .09, horizon).mul(skyView));
  const glint = pow(max(0, dot(reflected, p.sun)), 103).mul(open);
  const edge = pow(clamp(dot(normal, normalize(eye)).oneMinus(), 0, 1), 4);
  const glassColor = sky.mul(edge.mul(.79).add(.535)).add(vec3(4.8, 4.36, 3.24).mul(glint));
  // Weather darkens roof edges and the strip under the eaves. The
  // clumps of foliage have their own negative marker in the facade UV.
  const roof = smoothstep(-1.42, -1, uv.y).mul(smoothstep(-.02, 0, uv.y).oneMinus());
  const margin = max(cells.x, cells.y);
  const parapet = smoothstep(.408, .494, margin).mul(roof).mul(detail);
  const mottled = sin(dot(positionWorld, vec3(1.24, 2.31, .79)))
    .mul(sin(dot(positionWorld, vec3(-1.05, .45, 2.15))));
  const nearby = smoothstep(660, 1810, length(eye)).oneMinus();
  const patina = mottled.mul(nearby).mul(roof.mul(.084).add(.056)).add(1).sub(parapet.mul(.49));
  // Exposed ledges catch light from above even on a vertical wall.
  // The averaged contribution remains once the floors are subpixel.
  const sill = mix(smoothstep(.34, .41, cells.y).mul(smoothstep(.446, .498, cells.y).oneMinus()),
    .094, detail.oneMinus()).mul(smoothstep(0, .16, uv.y));
  const rim = vec3(1.15, .94, .61).mul(sill).mul(open).mul(sun.mul(.67).add(.33));
  const wall = mix(paint.mul(direct).mul(patina), glassColor, clamp(through, 0, 1)).add(rim);
  const cosine = max(0, dot(normalize(eye).negate(), p.sun));
  const color = aerial(TSL, wall, length(eye), cosine);
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
