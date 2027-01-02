import { deposit } from './sbsoil.mjs';
import { valleyAir } from './sbvalley.mjs';
import { covered, trailRange } from './sbsample.mjs';
import { crossHill } from './sbwind.mjs';
import { leaves, undergrowth } from './sbleaves.mjs';
export const albedo = { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true, srgb: true };
export const params = {
  earth: albedo,
  sod: albedo,
  alpine: albedo,
  field: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  sun: 'vec3',
  grass: 'vec3',
  haze: 'vec4', focus: 'float', wind: 'float', moisture: 'float',
  axisU:'vec3',axisV:'vec3',...leaves,
};

// Convert a displacement in metres into a gradient on the actual
// triangle. The derivative footprint softens the relief at a distance.
// Orient towards the lens on both backends regardless of screen origin.
export function relief({ TSL, p, base }, albedo, height, specular, ledges = null, damp = null, coating = null, closeSlope = null) {
  const { attribute, cameraPosition, positionWorld, dot, cross, normalize, length, dFdx, dFdy,
    vec4, mix, abs, smoothstep, clamp, max, pow, select } = TSL;
  const light = covered(TSL, attribute('sunfall', 'vec3'));
  const ray = cameraPosition.sub(positionWorld).toVar();
  const distance = length(ray).toVar();
  const dx = dFdx(positionWorld).toVar(), dy = dFdy(positionWorld).toVar();
  const raw = cross(dx, dy).toVar();
  const N = normalize(select(dot(raw, ray).lessThan(0), raw.negate(), raw)).toVar();
  const s = cross(dy, N), t = cross(N, dx);
  const det = dot(dx, s);
  const bound = max(abs(det), 0.0000001);
  const delta = TSL.vec2(dFdx(height),dFdy(height));
  const slopes = closeSlope ? closeSlope(delta) : delta;
  const gradient = s.mul(slopes.x).add(t.mul(slopes.y)).mul(det.div(bound.mul(bound)));
  // At a grazing angle a single pixel can cover metres of a cliff.
  // Attenuate subpixel relief before derivatives break into bright quads.
  const view = normalize(ray).toVar();
  const footprint = max(dot(dx, dx), dot(dy, dy));
  const detail = smoothstep(0.065, 0.31, dot(view, N))
    .mul(smoothstep(0.0016, 0.024, footprint).oneMinus());
  let relief = gradient.mul(detail.mul(.66));
  if (ledges) {
    // The fractures in a cliff are metres deep. Keep them lit after
    // grains and chips have disappeared into the texture footprint.
    const face = s.mul(dFdx(ledges.height)).add(t.mul(dFdy(ledges.height)))
      .mul(det.div(bound.mul(bound)));
    const weight = smoothstep(.11, .47, dot(view, N))
      .mul(smoothstep(2.2, 43, footprint).oneMinus()).mul(ledges.amount);
    relief = relief.add(face.mul(weight).mul(.79));
  }
  const normal = normalize(N.sub(relief)).toVar();
  const diffuse = dot(normal, p.sun).sub(dot(N, p.sun));
  const half = normalize(view.add(p.sun));
  const glint = pow(max(0, dot(normal, half)), 32).mul(specular);
  const sunlit = smoothstep(0.19, 0.92, light.r);
  const direct = clamp(diffuse.mul(0.92), -0.51, 0.62).mul(sunlit).add(1);
  const sky = ledges ? clamp(normal.y.sub(N.y).mul(.34).mul(ledges.amount).add(1), .71, 1.35) : 1;
  let color = albedo.mul(light).mul(direct).mul(sky).add(glint.mul(sunlit));
  if (damp) {
    // An overcast bank still sees the upper hemisphere. Resolve the
    // steep side of a flake in shade and let the exposed lip catch a
    // cool reflection. Ground facing the hillside sees very little sky.
    const bounce = clamp(normal.y.sub(N.y).mul(.47).add(1), .56, 1.26);
    const incidence = clamp(dot(view, normal), 0, 1);
    const sheen = pow(incidence.oneMinus(), 3.7).mul(.109).add(.017);
    const reflected = normal.y.mul(incidence).mul(2).sub(view.y);
    const open = smoothstep(-.11, .59, reflected);
    const horizon = mix(TSL.vec3(.106,.135,.085), TSL.vec3(.21,.34,.56), open);
    const sparkle = damp.mul(sheen).mul(detail).mul(clamp(light.g.mul(.89).add(.16),.35,1));
    color = color.mul(bounce).add(horizon.mul(sparkle));
  }
  if (coating) color = coating(color, N, normal, view, sunlit, distance);
  // Slight aerial perspective on the far wall, before the cloud banks.
  const depth = distance.mul(p.haze.w);
  const mist = smoothstep(9, 580, depth).mul(0.21).add(smoothstep(100, 2080, depth).mul(0.79));
  const mask = trailRange(TSL, distance, p.focus);
  const leafShade = undergrowth(TSL,p,positionWorld).mul(sunlit);
  const shadow = TSL.vec3(.72,.65,.42).mul(leafShade).oneMinus();
  const surface = color.mul(shadow).mul(base.color.rgb).add(base.emissive);
  if (ledges) {
    // The cliff and the city beneath it share a single column of air.
    // The upper grass can see the sun above a shaded riverbank.
    const light = clamp(dot(view.negate(), p.sun), 0, 1);
    const ground = positionWorld.xz.sub(p.mapBox.xy);
    const h = positionWorld.y.sub(p.mapBox.z);
    const land = valleyAir(TSL, p, p.shade, surface, distance, light, ground, h);
    return { output: vec4(land, mask) };
  }
  return { output: vec4(mix(surface, p.haze.rgb, mist), mask) };
}

// The edges of the moving tread and the hillside meet in world space.
// Keep the same projected leaves, surface height and tint on both meshes.
export function meadow({ TSL, p }) {
  const { attribute, positionWorld, normalize, cross, dFdx, dFdy, abs, max, dot, mix, smoothstep,
    vec2, vec3, texture } = TSL;
  const point = positionWorld;
  const raw = abs(normalize(cross(dFdx(point), dFdy(point)))).toVar();
  const planes = raw.mul(raw).mul(raw).toVar();
  const weights = planes.div(max(0.001, planes.x.add(planes.y).add(planes.z))).toVar();
  // Resolve the root mat below the foot of a blade. The photographed
  // sward is colour, not a height map. Differentiating a bilinear texel
  // under the long lens used to carve a square border around each sample.
  const footprint = max(dot(dFdx(point), dFdx(point)), dot(dFdy(point), dFdy(point))).toVar();
  const close = smoothstep(.00000065, .000024, footprint).oneMinus().toVar();
  const noise = (st) => {
    const f = TSL.fract(st.sub(.5)).toVar();
    const delta = smoothstep(0,1,f).sub(f);
    return texture(p.field, st.add(delta.mul(close)).div(256)).sub(.5).toVar();
  };
  const q = vec2(point.x.add(point.z.mul(0.57)), point.y.sub(point.z.mul(0.73)));
  const slope = noise(q.mul(vec2(0.048, 0.096)));
  const block = noise(q.mul(vec2(0.39, 0.6)).add(slope.wy));
  const chips = noise(q.mul(3.83).add(block.xz));
  const triplanar = (map, a) => texture(map, a.yz).rgb.mul(weights.x)
    .add(texture(map, a.zx).rgb.mul(weights.y)).add(texture(map, a.xy).rgb.mul(weights.z));
  // Close turf needs recognisable leaves. Once the footprint reaches a
  // clump, blend towards the measured mean of the grass under irregular
  // swathes of dried tips, fine undergrowth and wind-scoured swards.
  // Displace the second projection in an unrelated direction to the
  // bedding planes. The large banks do not inherit the grass tile.
  const pasture = vec2(point.x.mul(.802).sub(point.z.mul(.596)).add(point.y.mul(.31)),
    point.z.mul(.802).add(point.x.mul(.596)).sub(point.y.mul(.42)));
  // Each projection has a direction in which metres of turf become
  // a single texel. Reproject every frequency on a second plane when
  // the bank turns into that direction. Apply weights after lookup so
  // the leaf positions never slide as the camera crosses a triangle.
  const normal = normalize(cross(dFdx(point), dFdy(point)));
  const collapse = abs(dot(normal,vec3(.001, .886, .463)));
  const wall = smoothstep(.099, .58, collapse).oneMinus().toVar();
  const fall = point.y.mul(.886).add(point.z.mul(.463));
  const cliff = vec2(point.x.mul(.942).add(fall.mul(.336)),fall.mul(.942).sub(point.x.mul(.336)));
  const slopeSample = (a, b) => mix(noise(a),noise(b),wall).toVar();
  const swath = (freq, offset) => slopeSample(pasture.mul(freq).add(offset),cliff.mul(freq).add(offset));
  const zone = swath(.037, slope.zw.mul(.42));
  const sweep = swath(vec2(.17, .225),zone.wy.mul(1.39));
  const tuft = swath(vec2(.92, 1.21),sweep.zw.mul(1.73));
  const fleck = swath(vec2(3.2, 4.9),tuft.xy.mul(.84));
  // Keep the two turf samples well conditioned at a cliff edge. A
  // single oblique projection collapses into a streak on a steep bank,
  // especially where the low-frequency warp folds back on itself.
  const bed = triplanar(p.sod, point.mul(.236).add(sweep.zxy.mul(.39)).add(tuft.xyz.mul(.058)));
  const mat = triplanar(p.sod, point.mul(vec3(-.347, .397, .379))
    .add(zone.xzy).add(block.wzy.mul(.213)).add(sweep.yxz.mul(.52)));
  const sward = mix(bed, mat, smoothstep(-.52, .89, sweep.x.add(tuft.y.mul(.63)))).toVar();
  // Fifteen metres of matted grass and broken rock per scan. Work in
  // two planes and blend the samples on banks to avoid stretching turf.
  const plain = deposit({TSL,p},p.alpine,pasture.mul(.067).add(zone.yz.mul(.12)));
  const steep = deposit({TSL,p},p.alpine,cliff.mul(.067).add(zone.zx.mul(.13)));
  const matting = mix(plain,steep,wall).toVar();
  const drying = smoothstep(-.49, .52, zone.z.add(sweep.x.mul(.69)).add(tuft.z.mul(.38)));
  // Mix across scales as the real blades get smaller than a pixel.
  // Each ribbon of fine fescue leans across its neighbours. Project
  // it into metres on the slope, with broad, softer patches in the lee.
  const { gust, crosswind, eddy } = crossHill(TSL, point, p.wind);
  const lay = vec2(gust, crosswind);
  const knot = swath(vec2(1.57, 2.29),sweep.xw.mul(.96).add(zone.zx.mul(1.83)));
  const rakeDir = uv => vec2(uv.x.add(uv.y.mul(.412)),uv.y.sub(uv.x.mul(.412)));
  const plot = uv => rakeDir(uv).add(tuft.zy.mul(.053)).add(knot.xz.mul(.087)).add(sweep.wy.mul(.251));
  const line = plot(pasture).toVar(), rise = plot(cliff).toVar();
  const drift = fleck.yw.mul(.72).add(lay.mul(.89));
  const rake = slopeSample(line.mul(vec2(4.3,12.7)).add(lay.mul(.41)),
    rise.mul(vec2(4.3,12.7)).add(lay.mul(.41)));
  const seed = slopeSample(line.mul(vec2(13.9,27.1)).add(drift),
    rise.mul(vec2(13.9,27.1)).add(drift));
  const nap = swath(vec2(31.21, 42.87),fleck.zx.mul(.89).add(lay.mul(1.33)));
  const light = covered(TSL, attribute('sunfall', 'vec3'));
  const sunlit = smoothstep(.14, .97, light.g);
  const eye = normalize(TSL.cameraPosition.sub(point));
  const facing = TSL.pow(max(0,dot(eye.negate(),p.sun)),3);
  const splash = gust.mul(.77).add(crosswind).add(eddy.mul(.027));
  const whisker = seed.x.add(nap.z.mul(.77)).add(rake.x.mul(.59)).add(knot.w.mul(.41));
  const rough = smoothstep(-.31,.44, tuft.z.add(sweep.w).add(fleck.w.mul(.26)));
  const patch = smoothstep(-.37,.53, zone.z.add(sweep.w.mul(.87)).add(knot.y.mul(.47)));
  const ears = smoothstep(.26,.75, whisker.add(fleck.z.mul(.27))).mul(rough).mul(drying.mul(.68).add(.32));
  const mass = TSL.clamp(zone.y.mul(.43).add(sweep.y.mul(.47)).add(tuft.x.mul(.34))
    .add(fleck.y.mul(.36)).add(knot.z.mul(.23)).add(chips.z.mul(.12)).add(1.007),.36,1.87);
  // Bank hollows stay cool. A few dry ridges of seed heads catch
  // direct light before the low carpet under them comes into the sun.
  const meadowHue = mix(vec3(.055,.101,.019),vec3(.092,.125,.018),patch);
  const broad = meadowHue.mul(mass);
  const meadow = smoothstep(.00085, .021, footprint);
  const relief = TSL.clamp(whisker.mul(.66).add(rake.z.mul(.47)).add(seed.y.mul(.34)).add(nap.x.mul(.32))
    .add(splash.mul(.18)).add(.98), .48, 1.68);
  const cushion = matting.rgb.mul(vec3(.447,.977,.624)).mul(mass.mul(.44).add(.56));
  const base = mix(mix(sward.mul(mass.mul(.32).add(.69)),broad,meadow),
    cushion,meadow.mul(.24).add(.49));
  const stems = base.mul(relief).toVar();
  const tint = mix(vec3(.53,.79,.78),vec3(1.25,1.119,.64), drying);
  const scatter = sunlit.mul(facing.mul(.67).add(.31)).mul(rough.mul(.31).add(.24).add(splash.mul(.51)));
  const sun = vec3(.9,.83,.38).mul(scatter).add(.95);
  const straw = vec3(.151,.114,.043).mul(ears).mul(sunlit.mul(.68).add(.41));
  // Cross two smaller fields at the base of the longer fescue. Warp
  // their coordinates by different amounts to keep long banks continuous.
  const fine = TSL.Fn(() => {
    const patchSample = TSL.vec4(0).toVar();
    TSL.If(close.greaterThan(0), () => {
      const north = pasture.add(tuft.xy.mul(.113)).add(sweep.xy.mul(.24));
      const east = cliff.sub(knot.zy.mul(.075)).add(zone.xw.mul(.43));
      // Evaluate on each tangent plane. Never blend texture coordinates
      // through an edge where a small change of normal spans several metres.
      const level = TSL.log2(max(1,footprint.mul(1680000))).mul(.5);
      const detailA = texture(p.sod,north.mul(1.127)).level(level).rgb;
      const detailB = texture(p.sod,east.mul(1.283)).level(level).rgb;
      const tilted = vec2(north.x.mul(.736).sub(north.y.mul(.676)),
                          north.y.mul(.736).add(north.x.mul(.676)));
      const layer = texture(p.sod,tilted.mul(1.59).add(fleck.wx.mul(.064))).level(level.add(.45)).rgb;
      const carpet = mix(mix(detailA,detailB,wall),layer,
                         smoothstep(-.35,.41,knot.y.add(fleck.z)).mul(.81).mul(wall.oneMinus()));
      // Separate strands carry a smooth profile from shaded root to edge.
      // Narrow veins cross the longer fibres along an unrelated direction.
      const a = vec2(line.x.mul(34.3),line.y.mul(170.6)).add(fleck.zw.mul(.59));
      const b = vec2(line.x.mul(198.4).add(line.y.mul(81.5)),
                     line.y.mul(51.2).sub(line.x.mul(21.1))).sub(fleck.xz.mul(.72));
      const fibre = st => {
        const t = TSL.fract(st.sub(.5)).toVar();
        return texture(p.field,st.add(smoothstep(0,1,t).sub(t)).div(256)).level(0).sub(.5);
      };
      const layA = fibre(a), layB = fibre(b);
      const strands = layA.x.mul(.76).add(layB.z.mul(.41)).add(nap.x.mul(.24));
      const height = strands.mul(.0027).add(rake.z.mul(.0042)).add(seed.w.mul(.0026))
        .add(nap.y.mul(.0022)).add(.0055);
      patchSample.assign(TSL.vec4(carpet.mul(strands.mul(.42).add(.97)), height));
    });
    return patchSample;
  })().toVar();
  const living = mix(stems,fine.rgb.mul(mass.mul(.38).add(.61)),close.mul(.59));
  // Under the headwall only a few of the upturned seed heads see
  // the sky. The rolling wind changes which hillside catches that
  // light. Match the soft sky reflection on the close geometry.
  const tips = smoothstep(-.44,.52, nap.y.add(seed.z.mul(.54)).add(splash.mul(1.8)));
  const gap = sunlit.oneMinus().mul(smoothstep(.19,.86,raw.y));
  const reflectance = tips.mul(.59).add(.36).mul(gap).mul(p.moisture.oneMinus());
  const sky = vec3(.004,.013,.022).mul(reflectance);
  const grass = living.mul(tint).mul(p.grass).mul(sun).add(straw).add(sky);
  const turf = mix(stems.g.mul(.026).add(matting.a.sub(.537).mul(.088)),fine.a,close);
  return { raw, slope, block, chips, triplanar, noise, q, grass: grass.toVar(), stems, turf };
}
