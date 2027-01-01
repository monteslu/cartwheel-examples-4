// One atlas contains all three postures at every pedal angle. Each
// sample occupies three adjacent texels, with one byte per component.
// The light and eye passes evaluate the same articulated mesh.
export const frames = {
  poses: { texture: true, wrap: 'clamp', filter: 'nearest', mipmaps: false },
  pedal: 'vec4', neck: 'vec3', lean: 'vec4',
};
export const light = { sun: 'vec3', origin: 'vec3' };
export const paint = {
  ...light,
  sky: 'vec3', beam: 'vec3', crossU: 'vec3', crossV: 'vec3',
  finish: 'vec4',
  colour: { texture: true, srgb: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  depth: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: false },
};

export function pedalCycle({ TSL, p }, shade) {
  const { attribute, texture, vec2, vec3, mix, max, smoothstep } = TSL;
  const sample = attribute('sampleAt', 'vec3');
  const fetch = (i, offset) => texture(p.poses,
    vec2(sample.x.add(i / 3072), sample.y.add(offset))).level(0).xyz;
  function reframe(i) {
    const partial = (offset) => mix(fetch(i, p.pedal.x.add(offset)),
      fetch(i, p.pedal.y.add(offset)), p.pedal.z);
    return mix(partial(0), partial(1 / 3), p.pedal.w);
  }
  const point = reframe(0).mul(6.528).add(reframe(1).mul(0.0255)).sub(3.2768);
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
    position: turn(point, p.neck, vec3(0, 1.1, 0)),
    normal: shade && turn(reframe(2).mul(255 / 127).sub(128 / 127), vec3(0), vec3(0)),
  };
}

export function material(ctx, moving, shade) {
  if (ctx.caster) return {};
  const { TSL, p, base } = ctx;
  const { vec2, vec3, vec4, attribute, positionWorld, cameraPosition, modelWorldMatrix,
    dot, normalize, varying, texture, clamp, mix, max, abs, pow, smoothstep } = TSL;
  const rig = moving ? pedalCycle(ctx, shade) :
    { position: base.position, normal: attribute('facet', 'vec3') };
  const relative = positionWorld.sub(p.origin);
  const z = dot(relative, p.sun).mul(.22).add(.5);
  if (!shade) return { position: rig.position, output: vec4(z, z, z, 1) };

  const normal = normalize(varying(modelWorldMatrix.mul(vec4(rig.normal, 0)).xyz)).toVar();
  const eye = normalize(cameraPosition.sub(positionWorld));
  const cosine = dot(normal, p.sun);
  const sky = normal.y.mul(.46).add(.54);
  const bounce = mix(vec3(.15, .17, .11), p.sky, sky);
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
  const shine = pow(max(0, dot(normal, normalize(eye.add(p.sun)))), p.finish.y).mul(p.finish.x);
  const fresnel = pow(clamp(abs(dot(eye, normal)).oneMinus(), 0, 1), 3);
  const rim = p.sky.mul(fresnel).mul(sky).mul(p.finish.z);
  const pigment = attribute('pigment', 'vec3');
  // Select channels directly on the texel. Nested channel selections
  // on a vec3 view can fail during Tint's SPIR-V lowering.
  const texel = texture(p.colour, attribute('paintUV', 'vec2'));
  const albedo = texel.rgb;
  const light = bounce.add(p.beam.mul(direct).mul(max(0, cosine)));
  const reflection = vec3(1, .94, .86).mul(shine).mul(direct).mul(p.beam.g);
  const surf = pigment.mul(light).add(rim).add(reflection);
  const coating = attribute('coating', 'float');
  // Soft kit replaces the original racing bib with the fabric panels.
  // The close tyre uses the same channel for the thickness of dirt.
  let coverage;
  if (moving) {
    coverage = mix(albedo, vec3(1), coating);
  } else {
    // The colour coat on two of the frames shares the base map's
    // abrasion, grime and lettering. Leave tyres and unpainted alloy alone.
    const enamel = smoothstep(.022, .17, texel.r.sub(max(texel.g.mul(1.3), texel.b)));
    const ceramic = mix(vec3(.045, .74, .91), vec3(.96, .64, .016), clamp(coating.negate().sub(1), 0, 1));
    const paint = texel.r.mul(ceramic);
    coverage = mix(albedo, paint, enamel.mul(clamp(coating.negate(), 0, 1)));
  }
  const dirt = surf.mul(vec3(.42, .69, 1.02)).add(vec3(.055, .104, .16)).mul(coating);
  const result = coverage.mul(mix(surf, dirt, p.finish.w));
  return { position: rig.position, output: vec4(result, 1) };
}
