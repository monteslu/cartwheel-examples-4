import { covered } from './sbsample.mjs';
import { districtLight, ridgeShadow, valleySun, valleyAir } from './sbvalley.mjs';
// Real footprints, setbacks and roof levels supply the silhouettes.
// The louvres are integrated out once the spacing falls below a pixel.
export const name = 'sbmetro';
export const params = {
  air: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
  sun: 'vec3',
  mapBox: 'vec4',
  leaves: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  grit: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true, srgb: true },
  plan: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true, srgb: true },
  rooftops: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
  shade: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
};
// Distances along the track bed come from the same spline as the bogies.
// Integrate sleepers, flanges and the polished head at the pixel footprint.
function railColour(TSL, p, uv, grid, position, normal, eye, open, light) {
  const { vec2, vec3, smoothstep, mix, abs, max, clamp, dot, texture, dFdx, dFdy, fract, pow } = TSL;
  const s = uv.y.negate().sub(64);
  const x = abs(uv.x);
  const filter = abs(dFdx(uv))
    .add(abs(dFdy(uv)))
    .mul(0.64)
    .add(0.008).toVar();
  const ground = texture(p.plan, grid).rgb.toVar();
  const fine = texture(p.grit, position.xz.mul(vec2(0.145, -0.114))).toVar();
  const cross = vec2(dot(position.xz, vec2(0.019, -0.035)), dot(position.xz, vec2(0.044, 0.017)));
  const rough = texture(p.grit, cross).toVar();
  const scatter = clamp(fine.g.mul(2.6).add(rough.g.mul(1.62)).add(0.33), 0.42, 1.69);
  const stone = ground
    .mul(vec3(0.083, 0.082, 0.075))
    .add(vec3(0.077, 0.07, 0.065))
    .mul(scatter);
  const across = filter.x;
  const band = (point, c, w) => smoothstep(across.negate(), across, abs(point.sub(c)).sub(w)).oneMinus();
  const tie = abs(fract(s.div(0.705)).sub(0.5));
  const fade = smoothstep(0.17, 0.6, filter.y).oneMinus();
  const wood = mix(0.37, smoothstep(0.104, 0.236, tie).oneMinus(), fade).mul(
    smoothstep(1.15, 1.54, x).oneMinus(),
  );
  const stain = band(x, 0.76, 0.44);
  const steel = band(x, 0.76, 0.115).mul(smoothstep(0.143, 1.53, across).oneMinus());
  const crown = pow(clamp(dot(normal, eye), 0, 1), 5)
    .mul(open)
    .mul(steel);
  const track = stone
    .mul(wood.mul(0.47).oneMinus())
    .mul(stain.mul(0.43).oneMinus())
    .mul(light)
    .add(vec3(0.44, 0.42, 0.39).mul(steel).mul(open).add(crown.mul(0.22)));
  const bank = ground
    .mul(0.114)
    .add(vec3(0.068, 0.057, 0.044))
    .mul(scatter)
    .mul(light);
  return mix(track, bank, smoothstep(90, 95, x));
}
// Angled views can resolve a lane across its width long after foreshortening
// has merged the individual dashes. Integrate the two axes independently.
function streetColour(TSL, uv, paint, filter, wear, grain, direct) {
  const { vec3, float, abs, max, min, fract, smoothstep, mix, clamp } = TSL;
  const width = max(1, paint.r.sub(16));
  const x = abs(uv.x);
  const d = width.sub(x);
  const s = uv.y;
  const stop = paint.g;
  const divided = smoothstep(8.1, 10.1, width);
  const along = filter.y;
  const across = filter.x;
  const band = (v, r, pixel) => {
    const half = max(r,pixel);
    return smoothstep(half.sub(pixel),half.add(pixel),abs(v)).oneMinus().mul(min(1,float(r).div(pixel)));
  };
  const boundary = smoothstep(across.negate(), across, d.negate());
  const flare = smoothstep(-1.57, .91, stop);
  const road = smoothstep(3.94,7.91,stop);
  const broken = (along, length, on) => mix(
    band(fract(s.div(length)).sub(.5).mul(length),on*.5,along),
    on/length, smoothstep(length*.19,length*.5,along));
  const turn = smoothstep(9,23,stop).oneMinus();
  const dash = broken(along,12.7,4.53);
  const stripe = mix(dash, 1, turn);
  const centre = mix(band(x,.167,across).mul(stripe),
    band(x.sub(1.41),.188,across),divided);
  const outside = band(d.sub(.66),.174,across);
  const divider = band(x.sub(6.48),.128,across).mul(stripe).mul(divided);
  const endLine = band(stop.sub(4.58),.316,along).mul(smoothstep(-.23,.63,uv.x));
  const crossing = band(stop.sub(1.59),1.31,along).mul(mix(
    band(fract(uv.x.div(1.29)).sub(.5).mul(1.29),.32,across),.47,smoothstep(.29,.71,across)));
  const white = centre.add(divider).add(outside).mul(road)
    .add(crossing.mul(.68)).add(endLine);
  const wheels = abs(x.sub(mix(2.72,4.7,divided)));
  const rut = band(wheels.sub(.917),.396,across);
  const black = vec3(.939,.945,.978).mul(abs(paint.b)).mul(rut.mul(.23).oneMinus());
  const yellow = vec3(.63,.57,.401);
  const tarmac = mix(black,yellow,clamp(white,0,.93).mul(smoothstep(0,.06,paint.b)));
  const hedge = band(x,1.14,across).mul(divided).mul(road);
  const green = vec3(.037,.062,.018).mul(grain.mul(7).add(.457));
  const carriageway = mix(tarmac, green, hedge);
  const paving = vec3(.234,.221,.198).mul(grain.mul(1.43).add(.87));
  const kerb = band(d.add(.24),.291,across).mul(.223);
  const gutter = band(d.sub(.233),.186,across).mul(.417);
  const top = mix(carriageway, paving, boundary.mul(flare))
      .mul(gutter.mul(flare).oneMinus()).add(kerb.mul(flare));
  return top.mul(wear.mul(.79).add(.19)).mul(direct);
}
export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const {
    attribute,
    texture,
    cameraPosition,
    positionWorld,
    dot,
    max,
    abs,
    cross,
    normalize,
    smoothstep,
    length,
    dFdx,
    dFdy,
    clamp,
    vec2,
    vec3,
    vec4,
    mix,
    sin,
    floor,
    fract,
    pow,
    reflect,
  } = TSL;
  const eye = cameraPosition.sub(positionWorld);
  const uv = covered(TSL, attribute('facade', 'vec2'));
  const paint = covered(TSL, attribute('stone', 'vec3'));
  const dx = dFdx(positionWorld).toVar(), dy = dFdy(positionWorld).toVar();
  const size = max(length(dx),length(dy)).toVar();
  const plane = cross(dx,dy).toVar();
  const raw = plane.div(max(1e-9,length(plane))).toVar();
  const flat = mix(raw.negate(),raw,TSL.step(0,dot(eye,raw)));
  const canopy = TSL.step(1.16,abs(uv.y.add(4))).oneMinus();
  // A covered MSAA sample may lie on a tree much smaller than its
  // pixel. Project the extrapolated centre back onto the unit sphere
  // before using it for a reflection or a specular power.
  const round = clamp(vec2(uv.x, uv.y.add(4)), -1, 1);
  const lobe = normalize(vec3(round.x, TSL.sqrt(max(0.002, dot(round, round).oneMinus())), round.y));
  const normal = mix(flat,lobe,canopy);
  const sun = max(0, dot(normal, p.sun));
  const eyeRay = normalize(eye).negate().toVar();
  const reflected = reflect(eyeRay, normal).toVar();
  // Reproject the facade onto the floor along its light ray. The map
  // holds the elevation of the first wall or shoulder seen by the sun.
  const height = positionWorld.y.sub(p.mapBox.z);
  const projection = positionWorld.xz.sub(p.sun.xz.mul(height.div(p.sun.y)));
  const projected = projection.sub(p.mapBox.xy).toVar();
  const { ceiling } = districtLight(TSL, p.shade, projected.div(p.mapBox.w));
  const cloud = valleySun(TSL, p, projected, p.leaves);
  // The solar disc softens a cast shadow across several pixels
  // at 7x. Filter only after testing each receiver against the height.
  const shadow = projected.div(p.mapBox.w).toVar();
  const visible = h => smoothstep(4.5, 14, h.sub(height)).oneMinus();
  const shade = visible(ceiling).toVar();
  const nearShadow = shadow.add(0.5);
  const inner = smoothstep(0.411, 0.44, max(abs(shadow.x), abs(shadow.y))).oneMinus();
  const normalBias = max(0, normal.y);
  const sunWidth = inner.mul(normalBias.mul(0.23).add(0.55));
  let penumbra = TSL.float(0);
  for (const [x, y] of [
    [0.67, 0.21],
    [-0.65, -0.26],
    [0.32, -0.59],
    [-0.19, 0.72],
    [-1.21, 0.51],
    [0.98, -0.85],
    [0.73, 1.21],
    [-0.74, -1.06],
  ]) {
    const d = texture(p.shade, nearShadow.add(vec2(x / 4096, y / 4096))).level(0).a;
    penumbra = penumbra.add(visible(d.mul(d).mul((255 * 255) / 32)));
  }
  const clear = mix(shade, penumbra.mul(0.125), sunWidth);
  const open = ridgeShadow(TSL,p,p.shade,shadow,height,clear).mul(cloud).toVar();
  // Estimate how much of the hemisphere the opposite block cuts out.
  // Coarser levels measure the average skyline between the towers.
  const site = positionWorld.xz.sub(p.mapBox.xy).toVar();
  const grid = site.div(p.mapBox.w).add(0.5).toVar();
  const roofUV = (q) => q.mul(.5).add(.25);
  const uvEdge = abs(roofUV(grid).sub(0.5));
  const survey = smoothstep(0.392, 0.487, max(uvEdge.x, uvEdge.y)).oneMinus();
  const front = normal.xz.div(p.mapBox.w);
  const altitude = tap => tap.r.mul(tap.r).mul((255 * 255) / 32);
  const near = texture(p.rooftops, roofUV(grid.add(front.mul(16))))
    .level(1.6)
    .toVar();
  const far = texture(p.rooftops, roofUV(grid.add(front.mul(76))))
    .level(3.7)
    .toVar();
  const skyline = smoothstep(3, 39, altitude(near).sub(height))
    .mul(0.51)
    .add(smoothstep(15, 94, altitude(far).sub(height)).mul(0.49));
  const skyView = skyline.mul(survey).oneMinus().toVar();
  const reach = smoothstep(17, 176, height);
  // A roof sees the blue sky above a street. A facade below the
  // neighbouring parapet sees mostly masonry and the dark pavement.
  // Keep a grazing shadow where the two surfaces meet the road.
  const foundation = smoothstep(.22,5.9,height).mul(.52).add(.48);
  const window = smoothstep(.07,.9,normal.y);
  const scoop = clamp(dot(normal.xz, p.sun.xz), -.76,.76);
  const reflectedLight = near.gba.mul(.21).add(far.gba.mul(.12)).mul(survey);
  const indirect = vec3(.158,.216,.298)
    .mul(skyView.mul(.96).add(.29)).mul(window.mul(.97).add(.76))
    .add(vec3(.15,.139,.12).mul(reach))
    .add(reflectedLight.mul(scoop.mul(.51).add(.95)))
    .mul(foundation);
  const evening = smoothstep(0.344, 0.574, p.sun.y).oneMinus().toVar();
  const direct = mix(vec3(3.75, 3.21, 2.36), vec3(4.92, 3.46, 1.91), evening)
    .mul(sun.mul(open)).add(indirect);
  const cells = abs(fract(uv).sub(0.5));
  // Evaluate derivatives and implicitly filtered samples before selecting
  // a surface. Adjacent lanes can shade different materials.
  const filter = abs(dFdx(uv))
    .add(abs(dFdy(uv)))
    .mul(0.55)
    .add(0.014).toVar();
  // Recessed pairs of narrow windows in brick, wider bays on the
  // offices, curtain walls with deep vertical fins on the towers.
  const stoneKey = floor(paint.mul(317).add(.37));
  const plan = fract(sin(dot(stoneKey,vec3(23.71,37.87,9.31))).mul(2528.33)).toVar();
  const office = smoothstep(.19,.75,plan);
  const lights = mix(vec2(.269,.313), vec2(.458,.406), office);
  const glass = smoothstep(cells.sub(filter), cells.add(filter), lights);
  const coverage = mix(glass.x.mul(glass.y), lights.x.mul(lights.y).mul(4),
    smoothstep(.41,1.04,max(filter.x, filter.y)));
  const detail = smoothstep(0.2, 0.72, max(filter.x, filter.y)).oneMinus();
  // Give each bank of rooms a material, then each room an occupancy
  // and a blind height. A wraparound office can occupy several bays.
  // Lose the partitions before a floor shrinks to a pixel.
  const hash = (cell) => {
    const a = fract(cell.xyx.mul(vec3(.1713, .2437, .1369)).add(plan.mul(12.023))).toVar();
    const b = a.add(dot(a, a.zyx.add(19.327))).toVar();
    return fract(b.xx.add(b.yz).mul(b.zy)).toVar();
  };
  const flatNo = floor(uv);
  const room = hash(flatNo.add(vec2(1,173)));
  const suite = hash(floor(uv.mul(vec2(.31,.762))).add(vec2(93,1)));
  const blind = smoothstep(.12,.8,room.x.mul(.71).add(suite.y.mul(.29))).mul(detail);
  const edgeOfShade = fract(uv.y).add(blind.mul(.72)).sub(.87);
  const strip = smoothstep(filter.y.negate(),filter.y,edgeOfShade).mul(detail);
  const masked = strip.mul(.666).mul(room.y.mul(.74).add(.26));
  const paneArea = coverage.mul(smoothstep(-.02,0,uv.y));
  const through = paneArea.mul(mix(.747,suite.x.mul(.27).add(room.y.mul(.12)).add(.62), detail))
    .mul(masked.oneMinus());
  const lintel = smoothstep(.16,.38,fract(uv.y)).mul(.064).add(.936);
  // On a near-vertical facade, the view from the ridge usually
  // reflects another roof. Trace out to the street intersection and
  // shorten the ray where it encounters the block across the road.
  const run = clamp(height.div(max(0.149, reflected.y.negate())), 4, 730).toVar();
  const delta = reflected.xz.mul(run).div(p.mapBox.w).toVar();
  const mid = texture(p.rooftops, roofUV(grid.add(delta.mul(0.36))))
    .level(0.8)
    .toVar();
  const next = texture(p.rooftops, roofUV(grid.add(delta.mul(0.7))))
    .level(1.02)
    .toVar();
  const hit = smoothstep(-3, 8, altitude(mid).sub(height.add(reflected.y.mul(run).mul(0.36))));
  const farther = smoothstep(-3, 8, altitude(next).sub(height.add(reflected.y.mul(run).mul(0.7))));
  const portion = mix(mix(1, 0.7, farther), 0.36, hit);
  const tile = texture(p.rooftops, roofUV(grid.add(delta.mul(portion))))
    .level(1.17)
    .toVar();
  const aim = site.add(delta.mul(portion).mul(p.mapBox.w));
  const cast = aim.sub(p.sun.xz.mul(altitude(tile).div(p.sun.y)));
  const rayWidth = max(1.84, size.mul(4096).div(p.mapBox.w).mul(.81)).toVar();
  const shadeAtRoof = districtLight(TSL, p.shade, cast.div(p.mapBox.w), rayWidth).ceiling;
  const warm = smoothstep(-5, 14, altitude(tile).sub(shadeAtRoof));
  const stone = tile.gba.mul(warm.mul(0.95).add(0.154)).add(vec3(0.036, 0.05, 0.078));
  const reflectedCity = mix(vec3(0.055, 0.083, 0.121), stone, survey);
  const horizon = reflected.y.add(sin(dot(reflected.xz, vec2(29, 53))).mul(0.047));
  const sky = mix(reflectedCity, vec3(0.29, 0.443, 0.663), smoothstep(-0.48, 0.09, horizon).mul(skyView));
  const glint = pow(clamp(dot(reflected, p.sun), 0, 1), 103).mul(open);
  const edge = pow(clamp(dot(normal, eyeRay.negate()).oneMinus(), 0, 1), 4);
  const tint = mix(vec3(.472,.363,.286),vec3(.379,.634,.796),plan);
  const pane = mix(vec3(.855,.912,.968),tint,.71).mul(skyView.mul(.61).add(.61));
  const glassColor = sky.mul(edge.mul(.88).add(.67)).mul(pane)
    .add(vec3(4.8,4.36,3.24).mul(glint)).mul(foundation);
  // Weather darkens roof edges and the strip under the eaves. The
  // clumps of foliage have their own negative marker in the facade UV.
  const roof = smoothstep(-1.42, -1, uv.y).mul(smoothstep(-0.02, 0, uv.y).oneMinus());
  const margin = max(cells.x, cells.y);
  const parapet = smoothstep(0.408, 0.494, margin).mul(roof).mul(detail);
  const mottled = sin(dot(positionWorld, vec3(1.24, 2.31, 0.79))).mul(
    sin(dot(positionWorld, vec3(-1.05, 0.45, 2.15))),
  );
  const nearby = smoothstep(660, 1810, length(eye)).oneMinus();
  const patina = mottled.mul(nearby).mul(roof.mul(0.084).add(0.056)).add(1).sub(parapet.mul(0.49));
  // Exposed ledges catch light from above even on a vertical wall.
  // The averaged contribution remains once the floors are subpixel.
  const sill = mix(
    smoothstep(0.34, 0.41, cells.y).mul(smoothstep(0.446, 0.498, cells.y).oneMinus()),
    0.094,
    detail.oneMinus(),
  ).mul(smoothstep(0, 0.16, uv.y));
  const eaves = mix(.084,.361,office.mul(plan));
  const rim = vec3(1.19,1.017,.783).mul(sill).mul(open).mul(sun.mul(.59).add(.41))
    .mul(eaves.mul(.73).add(.24));
  const fin = max(0,dot(vec2(normal.z,normal.x.negate()),p.sun.xz));
  const flank = smoothstep(.36,.481,cells.x).mul(detail);
  const mullion = mix(.138,flank,detail).mul(fin).mul(open)
    .mul(smoothstep(.1,.86,uv.y)).mul(office.mul(.58).add(.22));
  const ribs = vec3(.95,.829,.626).mul(mullion);
  const occupancy = room.y.mul(.27).add(suite.y.mul(.73));
  const occupied = smoothstep(.845,.94,occupancy).mul(detail).mul(paneArea);
  const lobby = smoothstep(.07,.87,uv.y).mul(.173).add(.827);
  const reflections = mix(1,suite.y.mul(.77).add(room.x.mul(.47)).add(.438),detail);
  const night = occupied.mul(evening.mul(.27).add(.183)).mul(open.mul(.77).oneMinus());
  const shutters = masked.mul(paneArea);
  const recessed = mix(vec3(1),vec3(.747,.62,.52),shutters);
  const wearLevel = mix(1,lintel.mul(suite.x.mul(.183).add(.896)),detail.mul(paneArea));
  const render = paint.mul(direct).mul(patina).mul(recessed).mul(wearLevel).mul(lobby);
  const unlit = glassColor.mul(reflections);
  const facade = mix(render,unlit,clamp(through,0,1)).add(rim).add(ribs.mul(.49))
    .add(vec3(1,.671,.341).mul(night));
  // Vary the pavement albedo over worn areas, vehicle tracks and
  // aggregate. Sample the hillside grit on oblique, incommensurate
  // planes for the dapple on leaves. Filter before applying contrast.
  const across = vec2(
    dot(positionWorld, vec3(0.467, 0.217, 0.113)),
    dot(positionWorld, vec3(0.097, -0.194, -0.357)),
  );
  const pavement = texture(p.grit, across.mul(0.0681)).g.toVar();
  const flake = texture(p.grit, across.mul(0.0187)).g.toVar();
  const grain = texture(p.grit, across.yx.mul(vec2(-0.033, 0.037))).r.toVar();
  const wear = clamp(pavement.mul(4.7).add(flake.mul(2.3)).add(0.343), 0.42, 1.32);
  const track = smoothstep(0.48, 1.08, abs(abs(uv.x).sub(2.24)))
    .oneMinus()
    .mul(0.12);
  const joint = smoothstep(0.025, 0.124, abs(fract(uv.x.mul(0.486)).sub(0.5)));
  const lane = paint.mul(direct).mul(wear).mul(joint.mul(0.053).add(0.91).sub(track));
  // Reconstruct a 3D noise field from two neighbouring slices. Use
  // coprime offsets between layers and rotate at each octave so a
  // distant crown cannot collapse into slanted stripes at grazing angles.
  const crownNoise = q => {
    const axis = q.y;
    const step = vec2(37, 113);
    const uv = q.xz.add(step.mul(floor(axis))).add(.5).div(256).toVar();
    const a = texture(p.leaves,uv).level(0);
    const b = texture(p.leaves,uv.add(step.div(256))).level(0);
    const t = smoothstep(0,1,fract(axis));
    return mix(a,b,t).sub(.5).toVar();
  };
  const branch = crownNoise(positionWorld.mul(.489)).mul(smoothstep(.89,4.01,size).oneMinus());
  const twigs = crownNoise(positionWorld.zxy.mul(1.21).add(branch.zyx.mul(.92)))
    .mul(smoothstep(.49,1.67,size).oneMinus());
  const buds = crownNoise(positionWorld.yzx.mul(2.67).add(twigs.xwy.mul(1.26)))
    .mul(smoothstep(.203,.841,size).oneMinus());
  const holes = smoothstep(-.39,.18,branch.r.mul(.61).add(twigs.g).add(buds.r.mul(.59)));
  const budLight = clamp(dot(p.sun,normal.add(branch.gba.mul(.26)).add(twigs.zwy.mul(.31))),0,1);
  const branchLight = mix(vec3(.16,.21,.267),vec3(2.39,2.13,1.17),open.mul(budLight));
  const lobeLight = smoothstep(.07,.81,normal.y).mul(.61).add(.31);
  const mass = holes.mul(.71).add(.296).mul(lobeLight);
  const leaf = paint.mul(branchLight.add(indirect.mul(.66))).mul(mass)
    .mul(branch.z.mul(.68).add(twigs.x.mul(.54)).add(buds.r.mul(.741)).add(1));
  // A pitched roof and a bare flat roof weather very differently.
  // The seams on rolled zinc are visible only across a sunlit slope.
  const fall = smoothstep(.015,.087,normal.y.oneMinus());
  // Across a roof facet its normal is constant. Project the original
  // pixel footprint along the seam instead of differentiating the normal.
  const axis = vec2(normal.z,normal.x.negate());
  const roofTilt = dot(positionWorld.xz,axis);
  const seamWidth = abs(dot(dx.xz,axis)).add(abs(dot(dy.xz,axis)));
  const dust = clamp(wear.mul(.65).add(grain.mul(1.74)).add(.212),.52,1.33);
  const runoff = smoothstep(.42,.48,abs(fract(roofTilt.mul(2.94)).sub(.5))).mul(fall)
    .mul(smoothstep(.081,.33,seamWidth).oneMinus());
  const oxidized = mix(vec3(.63,.71,.82),vec3(1.15,1.05,.896),plan);
  const dry = mix(facade,facade.mul(dust).mul(oxidized).add(runoff.mul(open).mul(.11)),roof);
  const wall = mix(mix(lane,dry,TSL.step(-5.55,uv.y)),leaf,canopy);
  const cosine = max(0, dot(normalize(eye).negate(), p.sun));
  const rails = railColour(TSL, p, uv, grid, positionWorld, normal, eyeRay.negate(), open, direct);
  const street = streetColour(TSL, uv, paint, filter, wear, grain, direct);
  const quarters = mix(mix(rails,wall,TSL.step(-8,uv.y)),street,TSL.step(paint.r,16).oneMinus());
  const color = valleyAir(TSL, p, p.shade, quarters, length(eye), cosine, site, height);
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
