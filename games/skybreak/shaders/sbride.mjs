import { covered } from './sbsample.mjs';
import { enamel as frameTint, trophyBands, trophyFinish } from './sbenamel.mjs';
// One atlas contains all four postures at every pedal angle. Each
// sample occupies three adjacent texels, with one byte per component.
// The light and eye passes evaluate the same articulated mesh.
export const frames = {
  poses: { texture: true, wrap: 'clamp', filter: 'nearest', mipmaps: false },
  pedal: 'vec4', neck: 'vec3', lean: 'vec4',
};
export const light = { sun: 'vec3', origin: 'vec3' };
import { spatter } from './sbspatter.mjs';
export const paint = {
  clay: 'float',
  ...light,
  sky: 'vec3', beam: 'vec3', crossU: 'vec3', crossV: 'vec3',
  finish: 'vec4',
  grain: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  horizon: { texture: true, srgb: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
  colour: { texture: true, srgb: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  depth: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
};

export function pedalCycle({ TSL, p }, shade) {
  const { attribute, texture, vec2, vec3, mix, max, smoothstep, abs, select, clamp, sign } = TSL;
  const sample = attribute('sampleAt', 'vec3');
  const fetch = (i, offset) => texture(p.poses,
    vec2(sample.x.add(i / 3072), sample.y.add(offset))).level(0).xyz;
  function reframe(i) {
    const partial = (offset) => mix(fetch(i, p.pedal.x.add(offset)),
      fetch(i, p.pedal.y.add(offset)), p.pedal.z);
    // The braced stance has two exits. A positive blend moves the
    // hips behind the saddle, a negative blend folds over the stem.
    const step = select(p.pedal.w.lessThan(0), 0.5, 0.25);
    return mix(partial(0), partial(step), abs(p.pedal.w));
  }
  const point = reframe(0).mul(6.528).add(reframe(1).mul(0.0255)).sub(3.2768);
  // The loaded hips travel in an arc as the saddle passes between the
  // thighs. Keep the feet and grips planted throughout the weight shift.
  const back = select(p.pedal.x.greaterThanEqual(0.25), max(0, p.pedal.w), 0);
  const travel = back.mul(back.oneMinus()).mul(0.16);
  function support(d, radius, edge) {
    const t = clamp(abs(d).negate().add(radius).div(edge), 0, 1);
    return {
      value: smoothstep(0, 1, t),
      slope: t.mul(t.oneMinus()).mul(-6 / edge).mul(sign(d)),
    };
  }
  const y = support(point.y.sub(0.945), 0.435, 0.28);
  const z = support(point.z.sub(0.24), 0.315, 0.165);
  const lift = travel.mul(y.value).mul(z.value);
  function correctedNormal(n) {
    // Inverse transpose of the lift, including the feather at each edge.
    const ny = n.y.div(travel.mul(y.slope).mul(z.value).add(1));
    return vec3(n.x, ny, n.z.sub(ny.mul(travel).mul(y.value).mul(z.slope)));
  }
  const head = sample.z;
  const torso = max(head, smoothstep(1.13, 1.4, point.y));
  // Head rotation about the neck precedes counterlean about the chest.
  function turn(v, neck, chest) {
    const d = v.sub(neck);
    const yaw = vec3(d.x.mul(p.lean.x).add(d.z.mul(p.lean.y)), d.y,
      d.z.mul(p.lean.x).sub(d.x.mul(p.lean.y)));
    const q = v.add(yaw.sub(d).mul(head));
    const a = q.sub(chest);
    const roll = vec3(a.x.mul(p.lean.z).sub(a.y.mul(p.lean.w)),
      a.x.mul(p.lean.w).add(a.y.mul(p.lean.z)), a.z);
    return q.add(roll.sub(a).mul(torso));
  }
  return {
    position: turn(point.add(vec3(0, lift, 0)), p.neck, vec3(0, 1.1, 0)),
    normal: shade && turn(correctedNormal(reframe(2).mul(255 / 127).sub(128 / 127)), vec3(0), vec3(0)),
  };
}

export function material(ctx, moving, shade) {
  if (ctx.caster) return {};
  const { TSL, p, base } = ctx;
  const { vec2, vec3, vec4, attribute, positionWorld, cameraPosition, modelWorldMatrix,
    dot, normalize, texture, clamp, mix, max, abs, pow, smoothstep } = TSL;
  const rig = moving ? pedalCycle(ctx, shade) :
    { position: base.position, normal: attribute('facet', 'vec3') };
  // Only the moving joints have offsets. Both the eye and the sun
  // evaluate the same reach against the live crank pose.
  if (moving) {
    rig.position = rig.position.add(attribute('handDelta', 'vec3'));
    if (shade) rig.normal = normalize(rig.normal.add(attribute('handNormal', 'vec3')));
  }
  const relative = positionWorld.sub(p.origin);
  const z = dot(relative, p.sun).mul(.22).add(.5);
  if (!shade) return { position: rig.position, output: vec4(z, z, z, 1) };

  // Use bind-space coordinates for the grain. The surface stays sewn
  // into the jersey through a crank revolution or a change of posture.
  const coords = covered(TSL, attribute('paintUV', 'vec2'));
  const bind = covered(TSL, TSL.positionGeometry).toVar();
  const grainUV = vec2(bind.x.add(bind.z.mul(.432)), bind.y.sub(bind.z.mul(.873)));
  const grit = texture(p.grain, grainUV.mul(.716)).sub(.5).toVar();
  const weave = texture(p.grain, grainUV.mul(vec2(1.84, 3.32))).sub(.5).toVar();
  const fleck = texture(p.grain, grainUV.mul(.172).add(grit.xz.mul(.009))).sub(.5).toVar();
  const micro = weave.rgb.mul(.093).add(grit.rgb.mul(.062));
  const shell = max(0, p.finish.w.negate());
  const glass = shell.mul(coords.x);
  const coating = covered(TSL, attribute('coating', 'float'));
  // The stitched leather and matte pads over the brake levers share a
  // mesh with the metal bar, but have a broader, dimmer highlight.
  const suede = smoothstep(1.4, 1.98, coating);
  const specular = mix(p.finish.x, .052, suede);
  const thread = smoothstep(.068, .19, specular).oneMinus();
  const bodyNormal = normalize(covered(TSL, modelWorldMatrix.mul(vec4(rig.normal, 0)).xyz)).toVar();
  const normal = normalize(bodyNormal.add(micro.mul(thread.add(.53)).mul(glass.oneMinus()))).toVar();
  const eye = normalize(cameraPosition.sub(positionWorld));
  const cosine = dot(normal, p.sun);
  const sky = normal.y.mul(.46).add(.54);
  const bounce = mix(vec3(.089, .108, .052), p.sky.mul(1.07), sky);
  // The same depth map that projects the rider onto grass also shades
  // the frame below the rider and the legs behind the spinning cranks.
  const centre = vec2(dot(relative, p.crossU), dot(relative, p.crossV)).mul(.22).add(.5);
  const bias = abs(cosine).oneMinus().mul(.0028).add(.0021);
  const blocker = (x, y) => {
    const q = centre.add(vec2(x / 384, y / 384));
    const depth = texture(p.depth, clamp(q, .003, .997));
    return smoothstep(0, .0045, depth.r.sub(z).sub(bias)).mul(depth.a);
  };
  const direct = blocker(0, 0).mul(.32).add(blocker(.67, .25).add(blocker(-.67, -.25))
    .add(blocker(.25, -.67)).add(blocker(-.25, .67)).mul(.17)).oneMinus();
  const shine = pow(max(0, dot(normal, normalize(eye.add(p.sun)))), mix(p.finish.y, 14, suede)).mul(specular);
  const fresnel = pow(clamp(abs(dot(eye, normal)).oneMinus(), 0, 1), 3);
  const rim = p.sky.mul(fresnel).mul(sky).mul(p.finish.z);
  let pigment = covered(TSL, attribute('pigment', 'vec3'));
  // A satin silver shell, gold over bare carbon, then a pearlescent
  // teal/violet finish. The thin film changes colour with view angle.
  // Reapply the occlusion baked into the original red channel.
  if (!moving) {
    const {crown, tape} = trophyFinish(TSL, p.lacquer, dot(eye, bodyNormal));
    const metal = mix(tape,crown,smoothstep(.47,.84,coating));
    const plate = shell.mul(smoothstep(0,.29,coating)).mul(smoothstep(0,1,p.lacquer));
    const handle = smoothstep(.64,.72,coating).mul(smoothstep(.81,.89,coating).oneMinus());
    const bands = trophyBands(TSL, p.lacquer, vec3(bind.x, bind.y.sub(1.026), 0));
    pigment = mix(mix(pigment, metal.mul(pigment.r), plate), crown, bands.mul(handle));
  }
  // Select channels directly on the texel. Nested channel selections
  // on a vec3 view can fail during Tint's SPIR-V lowering.
  const texel = texture(p.colour, coords);
  const albedo = texel.rgb;
  // Upward spill from the grass and ochre soil reaches the bib even
  // while the rider's chin shades it. Clouds attenuate it with the sun.
  const reflectedSun = p.beam.mul(vec3(.082, .091, .058))
    .mul(thread).mul(smoothstep(-.23,.88, normal.y).oneMinus());
  const light = bounce.add(reflectedSun).add(p.beam.mul(direct).mul(max(0, cosine)));
  const reflection = vec3(1, .94, .86).mul(shine).mul(direct).mul(p.beam.g);
  const surf = pigment.mul(light).add(rim).add(reflection);
  // Soft kit replaces the original racing bib with the fabric panels.
  // The close tyre uses the same channel for the thickness of dirt.
  const rival = smoothstep(2,3,coating.negate());
  let coverage;
  if (moving) {
    // Re-dye the numbered panel for a Trail win. The teal channel
    // carries the folds. Keep the original ink, seam and weave masks
    // through the entire pedal stroke, including the tucked pose.
    const cloth = texel.b.mul(.7).add(texel.g.mul(.3));
    const dye = cloth.div(cloth.add(.024));
    const gold = smoothstep(1, 2, p.jersey);
    const yarn = mix(vec3(.79, .019, .048), vec3(1.14, .631, .032), gold);
    const number = mix(albedo, vec3(.014, .017, .027), gold);
    const ink = smoothstep(.10, .37, texel.g);
    const seam = smoothstep(.027, .17, texel.r.sub(texel.g));
    const ribbon = mix(vec3(.015, .026, .063), vec3(.97, .844, .651), seam.mul(gold.oneMinus()));
    const panel = mix(mix(yarn.mul(dye), number, ink), ribbon, seam);
    const race = mix(albedo, panel, smoothstep(0, 1, p.jersey));
    coverage = mix(race, vec3(1), coating);
  } else {
    // Each competitor's paint shares the base map's
    // abrasion, grime and lettering. Leave tyres and unpainted alloy alone.
    const enamel = smoothstep(.022, .17, texel.r.sub(max(texel.g.mul(1.3), texel.b)));
    const ceramic = mix(vec3(.045, .74, .91), vec3(.96, .64, .016), clamp(coating.negate().sub(1), 0, 1));
    // Only the player's painted top and down tubes carry this finish.
    const seal = smoothstep(2,3,p.lacquer);
    const lacquer = frameTint(TSL,p.lacquer,dot(normal,eye),normal.y);
    // Warm ivory above the crank, dark oxblood on the chainstays.
    const ivory = mix(vec3(.25,.012,.021),vec3(.86,.82,.67),
      smoothstep(.383,.423,bind.y.add(bind.z.mul(.18))));
    const paint = texel.r.mul(mix(mix(ceramic,ivory,rival),lacquer,seal));
    coverage = mix(albedo,paint,enamel.mul(max(seal,clamp(coating.negate(),0,1))));
  }
  const dirt = surf.mul(vec3(.42, .69, 1.02)).add(vec3(.055, .104, .16)).mul(coating);
  const basePaint = coverage.mul(mix(surf, dirt, max(0, p.finish.w)));
  // Reflected light is independent of the dye underneath. The curve
  // of the goggles turns the distant valley over the bridge of the nose.
  const mirror = bodyNormal.mul(dot(bodyNormal, eye).mul(2)).sub(eye).toVar();
  const reflectedUV = vec2(mirror.x.mul(.406).add(mirror.z.mul(.081)).add(.5),
    TSL.tanh(mirror.y.mul(1.51)).mul(-.394).add(.442));
  const scene = texture(p.horizon, reflectedUV).level(2.1).rgb.toVar();
  const skyline = smoothstep(-.21, .24, mirror.y);
  const environment = mix(vec3(.058, .081, .036), p.sky.mul(1.36), skyline);
  const glint = pow(clamp(dot(p.sun, mirror), 0, 1), 228).mul(direct);
  const gradient = smoothstep(.01, .94, coords.y);
  // A violet-gold coating on the rival's goggles. Grazing light
  // shifts the tint towards the warm edge of the mirrored surface.
  const blue = mix(vec3(.043, .218, .35), vec3(.74, .44, .137), fresnel);
  const amber = mix(vec3(.57,.156,.049),vec3(.298,.121,.42),fresnel);
  const iris = mix(vec3(.163,.041,.341), vec3(.17,.736,.57), fresnel);
  const glassTint = moving ? blue : mix(mix(blue,amber,rival), iris, smoothstep(2,3,p.lacquer));
  const lens = scene.mul(glassTint).mul(.82)
    .add(mix(vec3(.002,.009,.018),mix(vec3(.071,.167,.216), vec3(.22,.055,.017),rival),gradient))
    .add(environment.mul(.063)).add(glint.mul(p.beam).mul(1.78));
  const polish = smoothstep(.22, .63, specular);
  const glancing = environment.mul(fresnel.mul(.43).add(.025)).mul(polish.add(.12));
  const spec = reflection.mul(.11).add(glint.mul(p.beam).mul(polish).mul(.54));
  const nap = grit.x.mul(.22).add(weave.z.mul(.48)).add(fleck.w.mul(.137)).mul(thread);
  const gritMask = smoothstep(.31, .49, grit.w.add(fleck.y.mul(.38)));
  const dust = vec3(.039, .029, .018).mul(gritMask).mul(fleck.z.add(.52)).mul(pigment.g.add(.17));
  // Short fabric fibres catch grazing light before it reaches the dye.
  // Keep the glancing lobe separate from the shadow in the knit. On a
  // backlit sleeve this picks up the sky and a thin warm line of sun.
  const edge = smoothstep(.15, .91, TSL.abs(dot(bodyNormal, eye))).oneMinus();
  const fibres = thread.mul(edge.mul(edge)).mul(pigment.g.mul(.38).add(.51))
    .mul(weave.x.mul(.22).add(fleck.z.mul(.19)).add(1));
  const fill = mix(vec3(.109,.132,.061),p.sky.mul(1.32),sky);
  const spill = fill.mul(.198).add(p.beam.mul(direct)
    .mul(smoothstep(-.24,.36,cosine)).mul(.092));
  const coated = basePaint.mul(nap.add(1)).add(glancing).add(spec).add(dust)
    .add(spill.mul(fibres));
  // Shoes and the frame catch most of the dirt. Keep the jersey
  // number visible, even in the spray behind another bike.
  const reach = moving ? smoothstep(.42,1.4,bind.y).mul(-.93).add(1.34) : mix(1.13, .41, shell);
  const moisture = environment.mul(.68).add(glint.mul(p.beam));
  const wet = spatter(TSL, p, bind, coated, light, moisture, reach);
  // Only the actual foreground tyre has a positive finish.w. Resolve
  // the rolling tread along its tangent. At the silhouette that tangent
  // points into the lens, so its projected travel falls away to zero.
  let motion = 1;
  if (!moving) {
    const radius = modelWorldMatrix.mul(vec4(0, bind.y, bind.z, 0)).xyz;
    const projected = clamp(dot(radius, eye).div(max(.08, TSL.length(radius))), 0, 1);
    motion = mix(1, projected.mul(.073).add(.043), max(0, p.finish.w)).add(p.disc.mul(3));
  }
  return { position: rig.position, output: vec4(mix(wet, lens, glass), motion) };
}
