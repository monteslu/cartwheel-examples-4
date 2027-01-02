// Both the rooftops and the street survey sample a nested pair of
// orthographic shadow maps projected along the afternoon sunlight.
export function districtLight(TSL, image, uv, footprint) {
  const { abs, max, smoothstep, texture, mix } = TSL;
  const edge = max(abs(uv.x), abs(uv.y));
  // A reflected ray already depends on the plane derivatives. Sampling
  // its endpoint with implicit derivatives would request an undefined
  // second derivative. Filter both surveys at the same world footprint.
  const survey = span => {
    const map = texture(image, uv.div(span).add(.5));
    return footprint ? map.level(TSL.log2(max(1,footprint.div(span)))) : map;
  };
  const outer = survey(3.76).rg;
  const city = survey(1).ba;
  const ray = mix(city, outer, smoothstep(.441, .492, edge))
    .mul(smoothstep(1.701, 1.878, edge).oneMinus()).toVar();
  return { shade: ray.x, ceiling: ray.y.mul(ray.y).mul(255 * 255 / 32) };
}

// A low sun projects its disc to a long ellipse on the river floor.
// The near field keeps its small contact filter. Widen it only where
// the coarse survey sees a second, much higher blocker (the headland).
export function ridgeShadow(TSL, p, image, uv, height, visible) {
  const { smoothstep, max, min, abs, texture, dot, vec2, mix } = TSL;
  const slope = p.sun.xz;
  const wide = uv.div(3.76).add(.5).toVar();
  const mean = texture(image,wide).level(2.47).g;
  const survey = max(abs(uv.x),abs(uv.y));
  const lift = mean.mul(mean).mul(255*255/32).sub(height);
  const sharp = smoothstep(1.695,1.872,survey);
  const fade = smoothstep(21,317,lift).mul(sharp.oneMinus());
  const reach = max(0,min(1660, TSL.float(1470).sub(height)));
  const radius = reach.mul(.0051).div(p.sun.y.mul(3900*3.76));
  const light = p.sun.y.add(1).mul(p.sun.y);
  const taps = [ [-.73,-.2],[.36,-.83],[.71,.24],[-.33,.67],[-.1,-.38],[.21,.41],[-.46,.06],[.34,-.14] ];
  let coverage = TSL.float(0);
  for(const [x,y] of taps){
    const disk = vec2(x,y);
    const stretch = disk.add(slope.mul(dot(disk,slope).div(light)));
    const block = texture(image,wide.add(stretch.mul(radius))).level(.77).g;
    const top = block.mul(block).mul(255*255/32);
    coverage = coverage.add(smoothstep(51,373,top.sub(height)));
  }
  const skyline = coverage.mul(1/taps.length);
  // At an exposed parapet a clear part of the disc can still reach
  // the receiver. Preserve the inner shadows cast by lower buildings.
  return mix(visible, skyline.oneMinus().mul(visible.mul(.24).add(.76)), fade.mul(.96));
}

// A long bank of cloud drifts across the outer hills. The projection
// lies on the ground plane so that a tower and its shadow stay together.
export function cloudLight(TSL, point, field) {
  // Turbulence on three different bearings bends the broad cloud banks.
  // Offsetting both axes before sampling breaks the straight edges of
  // the coarse cells even where they run across a long open cliff.
  const { texture, vec2, dot, smoothstep } = TSL;
  const wind = vec2(dot(point, vec2(.812, -.584)), dot(point, vec2(.584, .812)));
  const broad = texture(field, wind.mul(vec2(.0000071, .0000126))).sub(.5).toVar();
  const crest = point.add(broad.yz.mul(229)).toVar();
  const roll = texture(field, crest.mul(.0000261)).sub(.5).toVar();
  const curl = texture(field, vec2(crest.x.sub(crest.y), crest.y.add(crest.x)).mul(.0000593)
    .add(roll.rg.mul(.0028))).sub(.5);
  const density = broad.r.add(roll.b.mul(.54)).add(curl.a.mul(.283)).add(broad.a.mul(.32));
  return smoothstep(-.213, .169, density).mul(.713).add(.287);
}

// Preserve warm highlights over a cool veil at the bottom of the ravine.
export function aerial(TSL, color, distance, cosine) {
  const { smoothstep, vec3, mix, pow } = TSL;
  const depth = smoothstep(120, 2570, distance).mul(.207)
    .add(smoothstep(1660, 6840, distance).mul(.304)).add(smoothstep(6200, 17200, distance).mul(.258));
  const scatter = vec3(.053, .096, .157).add(vec3(.085, .072, .047).mul(pow(cosine, 4)));
  return mix(color, scatter, depth);
}

// The camera, the rooftops and the estuary use the same cloud shadow in
// light space. Moving along a ray from the sun cannot move its shadow.
export function valleySun(TSL, p, projected, field) {
  const { texture, mix, smoothstep, max, abs } = TSL;
  const uv = projected.div(p.mapBox.w.mul(3.76)).toVar();
  const bank = texture(p.air, uv.add(.5)).r;
  return mix(bank, cloudLight(TSL, projected, field), smoothstep(.408, .489, max(abs(uv.x), abs(uv.y))));
}

// Integrate single scattering between the eye and the first visible
// surface. Spend more of the sample budget among the roofs, where the
// air is thickest and the shadow changes fastest. The shadow maps store
// the elevation of the first blocker along the ray to the sun.
export function valleyAir(TSL, p, image, colour, range, cosine, site, height) {
  const { Fn, If, Loop, cameraPosition, float, vec3, texture, smoothstep, max, abs, mix, exp, pow, clamp } = TSL;
  const span = p.mapBox.w;
  const slope = p.sun.xz.div(p.sun.y).toVar();
  const start = site.sub(slope.mul(height)).div(span).toVar();
  const eye = cameraPosition.y.sub(p.mapBox.z).toVar();
  const end = cameraPosition.xz.sub(p.mapBox.xy).sub(slope.mul(eye)).div(span).toVar();
  const reach = max(abs(start.x), abs(start.y));
  const weight = smoothstep(1.07, 1.86, reach).oneMinus().mul(smoothstep(6030,8600,range).oneMinus());
  const path = Fn(() => {
    const optical = float(0).toVar(), illumination = float(0).toVar();
    If(weight.greaterThan(.00001), () => {
      const step = float(0).toVar();
      Loop(16, () => {
        const u = step.add(.5).div(16).toVar();
        const t = u.mul(u.mul(.69).add(.31)).toVar();
        const ds = u.mul(1.38).add(.31).div(16);
        const here = mix(start,end,t).toVar();
        const h = mix(height,eye,t).toVar();
        const wide = here.div(3.76).add(.5);
        const weather = texture(p.air,wide).level(u.mul(1.63).add(.56)).toVar();
        const near = texture(image,here.add(.5)).level(u.mul(2.62).add(1.5)).a;
        const far = texture(image,wide).level(u.mul(1.96).add(.47)).g;
        const edge = max(abs(here.x),abs(here.y));
        const relief = mix(near, far, smoothstep(.417,.486,edge)).toVar();
        const top = relief.mul(relief).mul(255 * 255 / 32).mul(smoothstep(1.72,1.878,edge).oneMinus());
        const soft = u.mul(54).add(8);
        const beam = smoothstep(soft.negate(),soft,h.sub(top)).mul(weather.r);
        const density = exp(max(0,h).mul(-.00128)).mul(weather.g.mul(.62).add(.68)).add(.29).mul(ds);
        optical.addAssign(density);
        illumination.addAssign(density.mul(beam));
        step.addAssign(1);
      });
    });
    const lit = illumination.div(max(.0001,optical));
    // Low-angle views through the warm shafts pick up forward
    // scattering. The blue skylight remains in the cliff shadow.
    const phase = pow(clamp(cosine,0,1),5);
    const evening = smoothstep(.344,.574,p.sun.y).oneMinus().toVar();
    // The cold layer in the streets is much denser than the air
    // between neighbouring crests. Beyond a kilometre it scatters
    // skylight across shaded roofs and separates them from the rim.
    const valley = smoothstep(220,1070,eye.sub(height)).mul(smoothstep(415,1690,range));
    const day = evening.oneMinus();
    const pool = valley.mul(day.mul(.77).add(.23)).toVar();
    const wash = mix(vec3(.046,.101,.197),vec3(.049,.082,.154),evening);
    const blue = wash.add(vec3(.004,.017,.037).mul(pool));
    const gold = mix(vec3(.083,.088,.076),vec3(.169,.112,.051),evening);
    const inscatter = blue.add(gold.mul(lit).mul(phase.mul(1.86).add(.78)));
    // Above the inversion the line of sight to another crest stays
    // clear. Only its lower end can pass through the damp street air.
    const extinction = mix(.000137, .000197, evening).add(pool.mul(.000042));
    const depth = max(0,range).mul(optical).mul(extinction).negate();
    const transmit = exp(vec3(.872,1,1.197).mul(depth));
    return mix(inscatter,colour,transmit);
  });
  return mix(aerial(TSL,colour,range,cosine),path(),weight);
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
