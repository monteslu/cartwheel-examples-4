import { skyPanel } from './sbpanels.mjs';
import { districtLight, ridgeShadow, valleySun, valleyAir, streetMaps } from './sbvalley.mjs';
// A fixed world horizon above a map of the valley floor. Intersecting
// the view ray with the quays keeps streets and buildings together as
// the camera travels along either side of the bend.
export const name = 'sbsky';
const page = { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true, srgb: true };
export const params = {
  aggregate: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  air: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
  estuary: page, lowlands: page, quays: page, county: page, valley: page,
  boulevards: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
  rooftops: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
  shadow: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
  mapBox: 'vec4', sun: 'vec3', wind: 'float',
  clouds: {texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true},
};
// The bright side of the moon faces the same sun as the cliffs.
// Tangent coordinates keep the disc round through bank and pitch.
function moon(TSL, ray, sun, atlas) {
  const { normalize, dot, cross, clamp, max, smoothstep, sqrt, vec3 } = TSL;
  const centre = normalize(vec3(-.265, .271, -1));
  const east = normalize(cross(centre, vec3(0, 1, 0)));
  const north = cross(east, centre);
  const point = ray.sub(centre).mul(46.2).toVar();
  const radius = dot(point, point).toVar();
  const z = sqrt(max(0, radius.oneMinus()));
  const normal = point.sub(centre.mul(z));
  const phase = max(0, dot(normal, sun));
  // A 240-pixel lunar disc in the centre of the cloud map's alpha
  // channel keeps both the phase and the fine texture at wide angles.
  const offset = TSL.vec2(dot(point, east), dot(point, north).negate());
  // The moon lies entirely in the middle panel. Keep continuous
  // derivatives for its mip selection as the camera pitches through it.
  const lunar = clamp(offset, -2, 2).mul(120).add(TSL.vec2(4096 - 2752 + 64, 640 + 1344 + 32));
  const dust = TSL.texture(atlas, lunar.div(TSL.vec2(2880, 4032))).a;
  const rim = smoothstep(.87, 1.04, radius).oneMinus();
  return vec3(.477, .434, .358).mul(rim).mul(dust).mul(sqrt(phase));
}
// The high orbit is seen nearly edge-on. Intersect the view ray with
// the inclined plane so the far rim foreshortens in a banked turn.
// Both rails and the wider docking bays fade under the cloud layer.
function orbital(TSL, ray, sun) {
  const { vec2, vec3, dot, cross, normalize, abs, max, min, length, dFdx, dFdy, smoothstep } = TSL;
  const centre = normalize(vec3(.448, .335, -.881));
  const east = normalize(cross(centre, vec3(0, 1, 0)));
  const north = cross(east, centre);
  const major = normalize(east.add(north.mul(.317)));
  const minor = cross(major, centre);
  const z = dot(ray, centre);
  const m = dot(ray, minor);
  const inv = max(.23, z.sub(m.mul(3.663)));
  const x = dot(ray, major).mul(9.16).div(inv).toVar();
  const y = m.mul(34.79).div(inv).toVar();
  const radius = length(vec2(x, y)).toVar();
  // Preserve the sun-facing lip even as its coverage drops below a pixel.
  const pixel = max(.005, abs(dFdx(radius)).add(abs(dFdy(radius))).mul(.62)).toVar();
  const rail = (r, width) => {
    const half = max(pixel, width);
    return smoothstep(half.sub(pixel), half.add(pixel), abs(radius.sub(r))).oneMinus()
      .mul(min(1, TSL.float(width).div(pixel)));
  };
  // Clip the work to a small cone. Keep derivatives outside it so a
  // subpixel strut stays visible at the edge of the solar array.
  const halfTurn = TSL.atan(y,x).mul(.159154943);
  const glow = TSL.Fn(() => {
    const flux = TSL.float(0).toVar();
    TSL.If(z.greaterThan(.96).and(radius.lessThan(1.32)).and(radius.greaterThan(.68)), () => {
      // Near and outer faces light independently. A shallow offset
      // towards the viewer gives the outer band a darker underside.
      const face = major.mul(x).add(minor.mul(y.mul(.263))).add(centre.mul(y.mul(.965)));
      const side = dot(face, sun).toVar();
      const lit = smoothstep(-.43, .94, side).mul(.81).add(.19);
      const far = smoothstep(.33, .85, side.negate()).mul(.31);
      const theta = halfTurn.mul(6.2831853);
      const angle = theta.add(TSL.sin(theta.mul(5)).mul(.073))
        .add(TSL.sin(theta.mul(13)).mul(.018)).toVar();
      const frequency = angle.mul(5.252113);
      const panel = TSL.fract(frequency);
      const seams = smoothstep(.055,.12,abs(panel.sub(.5))).mul(.39).add(.63);
      const sector = TSL.sin(TSL.floor(frequency).mul(37.29));
      const cladding = TSL.mix(1,seams.mul(sector.mul(.32).add(.91)),
        smoothstep(.026,.118,pixel).oneMinus());
      const outer = rail(1,.025).mul(cladding).mul(lit);
      const lip = rail(1.029,.005).mul(lit.mul(.68).add(.54));
      const inner = rail(.886,.011).mul(far.add(.48)).mul(cladding);
      const trench = rail(.974,.007).mul(.27);
      const station = outer.add(lip).add(trench).add(inner).toVar();
      // Transit spars, the wide ports on opposite sides and radiator
      // panels in small groups. The angular filter is in arc lengths.
      const arc = (v, r) => {
        const w = max(pixel,r);
        return smoothstep(w.sub(pixel),w.add(pixel),abs(v)).oneMinus()
          .mul(min(1,TSL.float(r).div(pixel)));
      };
      const port = arc(y.add(.32),.122).mul(smoothstep(.22,.81,x));
      const tender = arc(x.add(.71),.083).mul(smoothstep(.2,.55,y));
      const arm = arc(x.sub(.31),.043).mul(smoothstep(.46,.77,y));
      const frame = arc(panel.sub(.5).mul(.19),.006);
      const pier = frame.mul(.43).add(port.mul(.52)).add(tender.mul(.78)).add(arm);
      const link = rail(.942,.057).mul(pier);
      const dock = rail(1.045,.029).mul(port.add(arm)).mul(.65)
        .add(rail(.864,.047).mul(arm.mul(.76).add(tender.mul(.45))));
      const panelFrame = arc(y.add(.352),.053).mul(smoothstep(.14,.39,x));
      const spur = rail(1.081,.081).mul(panelFrame).mul(.63);
      const arrays = rail(1.139,.016).add(rail(1.093,.013)).mul(port).mul(.79);
      flux.assign(station.add(link.add(dock).mul(lit.add(.11))).add(spur).add(arrays));
    });
    return flux;
  })();
  return vec3(.231,.21,.178).mul(glow);
}
export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { Fn, If, Loop, float, fract, cameraPosition, positionWorld, normalize, clamp, dot, atan, asin, max, abs, texture,
    smoothstep, mix, pow, vec2, vec3, vec4, length } = TSL;
  const ray = normalize(positionWorld.sub(cameraPosition)).toVar();
  const distance = cameraPosition.y.sub(p.mapBox.z).div(max(0.001, ray.y.negate())).toVar();
  const hit = cameraPosition.xz.add(ray.xz.mul(distance));
  // Project the distant districts back to a common reference point.
  // A tower or bridge thousands of metres away stays fixed to the river
  // during a turn. Above the horizon the projection follows direction.
  const point = hit.sub(p.mapBox.xy);
  const down = max(0, ray.y.negate());
  // Distant streets share the same vanishing point as the near
  // survey. Project both from a fixed elevation, so fields stay put
  // as the course loses over a kilometre of altitude. Continue into
  // the clouds by angular elevation above the true horizon.
  const altitude = max(1, cameraPosition.y.sub(p.mapBox.z));
  const offset = cameraPosition.xz.sub(p.mapBox.xy);
  const dir = ray.xz.add(offset.mul(down.div(altitude)));
  const radius = max(length(dir), .0001);
  const level = dir.div(radius).toVar();
  const lat = asin(clamp(max(0, ray.y), 0, .99999));
  const dip = atan(down.mul(1250), altitude.mul(radius));
  const h = clamp(dip.mul(1.086).add(.409).sub(lat.mul(.855)), .006, .978);
  const u = atan(level.x, level.y.negate()).mul(0.282).add(0.5);
  const v = atan(level.x.negate(), level.y).mul(0.282).add(0.5);
  const city = texture(p.estuary, vec2(u, h)).rgb;
  const fields = texture(p.lowlands, vec2(v, h)).rgb;
  const horizon = mix(city, fields, smoothstep(-0.145, 0.145, level.y));
  // Intersect the moving air mass at its condensation level, in
  // metres. A nearby cloud moves against the moon when we drop down
  // a face. As the ray flattens, the wind has less angular effect.
  const cosine = clamp(dot(ray, p.sun), 0, 1).toVar();
  const up = max(0, ray.y);
  const height = max(1000, cameraPosition.y.negate().add(3270));
  const drift = cameraPosition.xz.sub(vec2(5.4, -2.65).mul(p.wind));
  const bearing = ray.xz.mul(height).add(drift.mul(up)).toVar();
  const az = atan(bearing.x, bearing.y.negate()).mul(.159154943).add(.5);
  const altitudeInDeck = atan(up.mul(3270), max(.001, length(bearing))).toVar();
  // The 8192 x 1280 integral covers the first 56.25 degrees. Hold
  // the last empty row above it. An explicit LOD avoids a seam in
  // the derivatives at the back of the panorama.
  const cloudUV = vec2(az, clamp(altitudeInDeck.mul(1.01859164).oneMinus(), .002, .998));
  const deck = texture(p.clouds, skyPanel(TSL, cloudUV)).level(.36).rgb.toVar();
  // At low sun the direct light has lost more blue on its longer
  // path. The underside of the cloud still sees the cold skylight.
  const lowSun = smoothstep(.344,.574,p.sun.y).oneMinus().toVar();
  // The path below the cloud grows rapidly at grazing angles. Scatter
  // sky light in front of the cloud instead of bleaching the underside.
  const airPath = TSL.exp(up.mul(-6.4)).toVar();
  const extinction = airPath.mul(.81).oneMinus().mul(.957);
  const direct = mix(vec3(.952,.899,.807),vec3(1.56,1.073,.594),lowSun).mul(deck.g);
  const diffuse = mix(vec3(.192,.237,.288),vec3(.214,.267,.335),lowSun).mul(deck.b);
  const shaded = vec3(.087, .116, .162).mul(deck.r);
  const lining = pow(cosine, 11).mul(.67).add(1);
  // More light scatters into shallow rays over the distant plain.
  // The tight solar disc and broader aureole sit behind the vapour.
  const upper = mix(vec3(.041, .231, .417), vec3(.015, .148, .307), smoothstep(.25, 1, up));
  const solar = pow(cosine,4).toVar();
  const rose = vec3(.548,.438,.342).add(vec3(.355,.19,.064).mul(solar));
  const horizonLight = mix(vec3(.358,.532,.65),rose,lowSun);
  const lowerSky = mix(vec3(.043,.236,.427),vec3(.014,.119,.304),smoothstep(.14,.93,up));
  const daylight = mix(mix(upper,lowerSky,lowSun),horizonLight,TSL.exp(up.mul(lowSun.mul(.95).sub(7.72))));
  const aureole = pow(cosine, 12).mul(.225).add(pow(cosine, 187).mul(.31))
    .add(smoothstep(.999926, .999986, cosine).mul(3.7));
  const blue = daylight.add(mix(vec3(1.08,.936,.786),vec3(1.515,.935,.391),lowSun).mul(aureole));
  const scatter = direct.mul(lining).add(diffuse).add(shaded);
  const open = blue.add(moon(TSL,ray,p.sun,p.clouds)).add(orbital(TSL,ray,p.sun));
  const clouded = open.mul(deck.r.mul(extinction).oneMinus()).add(scatter.mul(extinction));
  const clear = mix(clouded, vec3(.341, .48, .591), airPath.mul(.17));
  const tintFar = vec3(0.07, 0.129, 0.197);
  // Coloured haze over the last rows of fields. The air is deeper
  // where we see along the plane, thinning above the distant hills.
  const terrain = horizon.mul(vec3(.301, .314, .32)).add(tintFar.mul(.487));
  // The last measured ring subtends a dip of atan(1250 / 69928).
  // The ridgelines themselves occlude the sky. Continue the distant
  // plain under that ring without drawing a second crest over it.
  const haze = mix(tintFar, blue, cosine.mul(.38).add(.394));
  const hillsFar = mix(terrain, haze, smoothstep(.021, .061, dip).oneMinus().mul(.76));
  const sky = mix(clear, hillsFar, smoothstep(.02, .038, dip)).toVar();
  // Register the three aerial surveys by the bridges, stadium, park
  // and railway. There is only one coordinate for each address.
  const uv = point.div(p.mapBox.w).toVar();
  const grid = uv.add(0.5);
  const { rural, valley } = streetMaps(TSL, uv);
  const edge = max(abs(uv.x), abs(uv.y));
  const outer = abs(rural.sub(0.5));
  const far = max(outer.x, outer.y);
  const extent = abs(valley.sub(0.5));
  const hills = texture(p.valley, valley).rgb;
  const blend = smoothstep(0.42, 0.49, max(extent.x, extent.y)).oneMinus().mul(smoothstep(0.003, 0.025, down));
  const districts = texture(p.county, rural).rgb;
  const core = texture(p.quays, grid).rgb.toVar();
  // Retain the contrast at the edges of roads and courtyards under
  // a long lens. Fade into the original anisotropic sample at speed.
  const footprint = length(TSL.dFdx(point)).add(length(TSL.dFdy(point)));
  const detail = smoothstep(1.24,5.74,footprint).oneMinus();
  const low = texture(p.quays, grid).level(1.47).rgb.toVar();
  const relief = clamp(core.sub(low),vec3(-.044),vec3(.14)).mul(detail).mul(.71);
  const blocks = mix(max(core.add(relief),vec3(.012)), districts, smoothstep(0.36, 0.478, edge));
  const floor = mix(blocks, hills, smoothstep(0.364, 0.48, far));
  // The shadow spans both surveys, including the outer station district.
  const { shade } = districtLight(TSL, p.shadow, uv);
  const cloud = valleySun(TSL, p, point, p.aggregate);
  // The same height survey feeds window reflections and the occlusion
  // under a building. Narrow contact at the sill, wider obstruction of
  // skylight by the block, then the opposite side of the street.
  // The roof plan covers twice the span of the harbour survey.
  const roofGrid = uv.mul(.5).add(.5).toVar();
  const coreWeight = smoothstep(.904,.996,edge).oneMinus().toVar();
  const roofAt = scale => texture(p.rooftops,roofGrid).level(scale).r;
  const footing = smoothstep(.001,.061,roofAt(.67)).mul(coreWeight).toVar();
  const street = smoothstep(.001,.055,roofAt(2.27)).mul(coreWeight).toVar();
  const block = smoothstep(.012,.097,roofAt(4.21)).mul(coreWeight).toVar();
  const litFloor = smoothstep(.045,.61,shade).oneMinus();
  const sun = ridgeShadow(TSL,p,p.shadow,uv,float(0),litFloor).mul(cloud);
  const ambient = vec3(.27,.34,.445).mul(block.mul(-.37).add(1)).mul(street.mul(-.35).add(1));
  const tint = mix(vec3(1.49,1.27,.93),vec3(1.93,1.38,.78),lowSun)
    .mul(sun).add(ambient).mul(footing.mul(-.68).add(1));
  // The deep green-blue river is present on both maps. Water
  // reflects a colder sky when looking out along the valley.
  // Roof slates and deep shadows can also be blue. Restrict the
  // waterfront to a corridor fitted to the ferry soundings in river.inc,
  // with one separate basin for the water in the riverside park.
  const sy = clamp(uv.y.mul(2), -1, 1).toVar();
  const path = [.242209, .982154, -.65236, -2.402038, .564075, 2.02763, -.228688, -.45882, .206788]
    .reduce((v, c) => v.mul(sy).add(c), float(0));
  const river = smoothstep(.046, .071, abs(grid.x.sub(path))).oneMinus();
  const pond = length(grid.sub(vec2(.63,.767)).mul(vec2(12.7,16.5)));
  const basin = max(river, smoothstep(.71,1.18,pond).oneMinus());
  const paper = smoothstep(.003, .021, floor.b.sub(floor.r))
    .mul(smoothstep(.018, .033, abs(floor.g.sub(floor.b))).oneMinus())
    .mul(smoothstep(.028, .081, floor.r).oneMinus()).mul(mix(basin,1,smoothstep(.44,.51,edge)));
  // Survey data runs 330 points upstream and 264 west of the inner
  // plan, with the original registration at all five crossings.
  const wharf = grid.mul(660).add(vec2(264,330)).div(990).toVar();
  const roads = texture(p.boulevards, wharf).toVar();
  const margin = abs(wharf.sub(.5));
  const reach = smoothstep(.469,.499,max(margin.x,margin.y)).oneMinus().toVar();
  // Within the port we have the harbourmaster's actual soundings. Use
  // those even below a photographed deck or the wake of an old ferry.
  const port = reach.mul(smoothstep(.343,.399,grid.x).oneMinus());
  const water = mix(paper, roads.g, port);
  // Walk a reflected ray up through the height map of the actual
  // waterfront. Only water in the central survey needs this work.
  // A filtered hit near the edge of a roof leaves the next bank
  // partly visible. The stride widens as the reflection gets rougher.
  const reflection = Fn(() => {
    const skyLight = mix(vec3(.42, .628, .837), vec3(.117, .27, .457), down).toVar();
    const result = vec3(0).toVar();
    const pass = float(1).toVar();
    // Disturb the surface only on the river. Warp the short capillary
    // waves by a longer wind field so no constant spacing survives
    // between the banks. Fade them out as their footprint shrinks.
    const ripple = float(0).toVar();
    const noise = q => {
      const seed = cell => {
        const h = fract(vec3(cell.xyx).mul(vec3(.1271, .1136, .0973))).toVar();
        const k = h.add(dot(h, h.yzx.add(31.71))).toVar();
        return fract(k.x.add(k.z).mul(k.y));
      };
      const st = TSL.floor(q).toVar();
      const f = smoothstep(0, 1, fract(q)).toVar();
      return mix(mix(seed(st), seed(st.add(vec2(1, 0))), f.x),
        mix(seed(st.add(vec2(0, 1))), seed(st.add(1)), f.x), f.y).sub(.5);
    };
    If(water.greaterThan(.06).and(edge.lessThan(.5)), () => {
      const drift = noise(point.mul(.043)).toVar();
      const short = vec2(dot(point, vec2(.113, .027)), dot(point, vec2(-.053, .326)));
      const chop = noise(short.add(drift.mul(2.1))).toVar();
      ripple.assign(chop.mul(smoothstep(1050, 4050, distance).oneMinus()).mul(2.35)
        .add(drift.mul(.69)).mul(smoothstep(2390, 6610, distance).oneMinus()));
      const start = roofGrid;
      const direction = ray.xz.add(vec2(ripple.mul(.024), ripple.mul(-.011))).div(p.mapBox.w.mul(2)).toVar();
      const at = float(7).toVar();
      const stride = float(5).toVar();
      Loop(16, () => {
        const tap = start.add(direction.mul(at)).toVar();
        const sample = texture(p.rooftops, tap).level(.35).toVar();
        const height = sample.r.mul(sample.r).mul(255*255/32);
        const inside = abs(tap.sub(.5));
        const coverage = smoothstep(.486, .5, max(inside.x, inside.y)).oneMinus();
        const hit = smoothstep(-3, 7, height.sub(at.mul(down))).mul(coverage).toVar();
        const stone = sample.gba.mul(vec3(.39,.46,.52)).add(vec3(.026,.045,.071));
        result.addAssign(stone.mul(pass).mul(hit));
        pass.mulAssign(hit.oneMinus());
        at.addAssign(stride);
        stride.mulAssign(1.239);
      });
    });
    const fresnel = pow(down.oneMinus(), 4).mul(.57).add(.169);
    const mirror = result.add(skyLight.mul(pass));
    const incoming = vec3(ray.x, down, ray.z);
    const alignment = max(0, dot(incoming, p.sun));
    const glitter = pow(alignment, 61).mul(sun).mul(ripple.mul(.41).add(.83));
    const silt = mix(floor,vec3(.019,.048,.06),port);
    const bed = vec3(.012, .067, .078).mul(tint).add(silt.mul(.31));
    return mix(bed, mirror, fresnel).mul(ripple.mul(.106).add(1))
      .add(vec3(2.37, 1.95, 1.34).mul(glitter));
  });
  // Subdue the larger islands of photographed roof colour under
  // the actual buildings. Small changes in paving and rock remain.
  const closeUp = smoothstep(.94, 6.35, footprint).oneMinus();
  const grout = clamp(core.g.sub(low.g).mul(2.71),-.28,.36).mul(closeUp).mul(smoothstep(.42,.49,edge).oneMinus());
  // Reconstruct a surface below the roofs. In the source survey a
  // driveway or an entire crown can be smaller than a single sample.
  // Work in metres on the same plane as the bridge abutments.
  const strata = (coord) => texture(p.aggregate, coord.div(256)).sub(.5).toVar();
  const diag = vec2(dot(point,vec2(.438,.899)),dot(point,vec2(-.899,.438)));
  const stands = strata(diag.mul(vec2(.0241,.0318)));
  const clumps = strata(point.mul(vec2(.1871,.2145)).add(stands.xy.mul(1.19)));
  const chips = strata(diag.mul(vec2(-.487,.624)).add(clumps.wy.mul(.546)));
  const grains = strata(point.mul(vec2(1.93,-2.16)).add(chips.zw.mul(.46)));
  const canopy = clumps.r.mul(.97).add(chips.z.mul(.63)).add(grains.w.mul(.45));
  const health = smoothstep(-.51,.25,stands.b.add(clumps.w.mul(.71)).sub(chips.w.mul(.41)));
  const tree = mix(vec3(.034,.067,.012), vec3(.115,.158,.041),health)
    .mul(smoothstep(-.35,.28,canopy).mul(1.13).add(.367)).mul(grains.z.mul(.89).add(1));
  const lush = floor.g.sub(floor.r.mul(.77)).sub(floor.b.mul(.33));
  const lawn = smoothstep(.008,.039,lush.add(stands.w.mul(.019)).add(canopy.mul(.027)));
  const leaf = mix(floor.mul(.74), tree, smoothstep(-.32,.24,clumps.y.add(stands.z.mul(.77))).mul(.84));
  const slabs = grains.g.mul(.51).add(chips.r.mul(.62)).add(clumps.z.mul(.43))
    .add(stands.w.mul(.342)).add(grout.mul(.46)).add(.858).max(.38);
  const quarry = mix(vec3(.059,.064,.054),vec3(.147,.124,.107),
    smoothstep(-.236,.32,stands.x.add(clumps.z.mul(.28))));
  const paving = floor.mul(vec3(.154,.179,.241)).add(quarry).mul(slabs);
  const blacktop = grains.b.mul(.39).add(chips.w.mul(.354)).add(clumps.w.mul(.21)).add(.927);
  const dressed = vec3(.339,.329,.291).mul(roads.r).mul(blacktop);
  const mixed = mix(floor.mul(slabs.add(.031)),paving,
    street.mul(.53).add(block.mul(.26)).add(.236).min(1));
  const built = mix(mixed,leaf,lawn.mul(footing.mul(.54).oneMinus()));
  // In the district seen through the telescope, pitched roofs are
  // geometry. Use the plan for material variation, not a second set
  // of soft red roofs between the actual houses. The fourth channel
  // of the street plan gives signed distance to the nearest gutter.
  const plot = vec3(.078,.114,.036).mul(slabs).mul(health.mul(.83).add(.47));
  const planted = smoothstep(-.31,.14,stands.b.add(stands.r.mul(.53))
    .add(lawn.mul(.69)).sub(block.mul(.55)).add(.12));
  const yards = mix(paving,plot,planted);
  const shelter = smoothstep(.05,.71,roads.a);
  const parks = mix(yards,tree,clamp(canopy.mul(.51).add(.37),0,1)
    .mul(shelter.mul(.73).oneMinus()).mul(planted));
  const parcels = mix(built,parks,reach.mul(smoothstep(.81,5.71,footprint).oneMinus()).mul(.847));
  const back = mix(floor.mul(.943), parcels, closeUp.mul(.59).add(.41));
  const blocksAndRoads = back.mul(reach.mul(roads.b).oneMinus()).add(dressed.mul(reach));
  const surface = mix(blocksAndRoads.mul(tint), reflection(), water);
  const houses = valleyAir(TSL, p, p.shadow, surface, distance, cosine, point, float(0));
  const view = mix(sky, houses, blend).toVar();
  const halo = pow(cosine, 13).mul(0.165).add(pow(cosine, 275).mul(1.6))
    .add(smoothstep(0.99994, 0.99999, cosine).mul(4.2));
  const beam = halo.mul(deck.r.mul(extinction).mul(.76).oneMinus());
  const color = view.mul(vec3(0.97, 1, 1.02)).add(mix(vec3(1,.89,.61),vec3(1.22,.73,.294),lowSun).mul(beam));
  return { output: vec4(color.mul(base.color.rgb).add(base.emissive), 1) };
}
