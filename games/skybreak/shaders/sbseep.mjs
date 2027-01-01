// Fresnel reflection in the shallow ruts. Wet mud darkens at normal
// incidence and picks up the sky, the cut bank or the sun at a glancing
// angle. The surface is roughest on the gravel at the water's edge.
export const name = 'sbseep';
export const params = {
  rill: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true },
  field: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
  sun: 'vec3', sky: 'vec3', hill: 'float',
};

export function surface({ TSL, p, caster }) {
  if (caster) return {};
  const { vec2, vec3, vec4, attribute, positionWorld, cameraPosition, normalize, texture,
    dot, max, clamp, pow, mix, cross, smoothstep, length } = TSL;
  const rut = attribute('channel', 'vec4');
  const grade = attribute('grade', 'vec4');
  const tangent = attribute('crossTrail', 'vec3');
  const view = cameraPosition.sub(positionWorld).toVar();
  const ray = normalize(view);
  const water = texture(p.rill, rut.xy).toVar();
  const bed = texture(p.field, rut.zw.mul(vec2(.14, .093))).sub(.5).toVar();
  const grit = texture(p.field, rut.wz.mul(vec2(.38, .57)).add(bed.yz.mul(.021))).sub(.5);
  const near = smoothstep(4, 12, length(view)).oneMinus();
  const flood = smoothstep(.045, .86, water.a.add(grit.g.mul(.12))).toVar();
  const wetEdge = flood.oneMinus();
  const ripple = bed.xy.mul(.047).add(grit.yz.mul(.072));
  const rock = water.rg.sub(.5).mul(wetEdge.mul(.34).add(.044));
  const slope = ripple.mul(wetEdge.mul(1.4).add(.4)).mul(near).add(rock).toVar();
  const across = normalize(tangent);
  const down = normalize(cross(grade.xyz, across));
  const N = normalize(grade.xyz.sub(across.mul(slope.x)).sub(down.mul(slope.y))).toVar();
  const mu = clamp(dot(ray, N), .001, 1);
  const skyRay = N.mul(mu.mul(2)).sub(ray).toVar();
  const bank = max(0, dot(across, skyRay).mul(p.hill));
  const horizon = skyRay.y.sub(bank.mul(.41));
  const open = smoothstep(-.21, .18, horizon).mul(grade.w.mul(.58).add(.42));
  const cloud = mix(vec3(.59, .71, .8), p.sky.mul(1.48), smoothstep(0, .92, horizon));
  const field = mix(vec3(.047, .062, .055), cloud, open);
  const cosine = max(0, dot(skyRay, p.sun));
  const highlight = pow(cosine, flood.mul(167).add(54)).mul(grade.w);
  const reflected = field.add(vec3(2.4, 1.97, 1.35).mul(highlight));
  const film = pow(mu.oneMinus(), 5).mul(.896).add(.038);
  const earth = vec3(.063, .036, .021).mul(grade.w.mul(.78).add(.38)).mul(bed.z.mul(.47).add(.94));
  const lit = mix(earth, reflected, film);
  const fade = smoothstep(11, 19, length(view)).oneMinus();
  // Tiny pieces of grit sit just above the water line. At a normal
  // viewing angle leave the bottom visible through shallow patches.
  const grains = texture(p.field, rut.wz.mul(vec2(.943,1.26)).add(grit.zx.mul(.009))).sub(.5);
  const broken = smoothstep(.041,.42,grains.b.add(grit.x.mul(.39)).add(bed.z.mul(.33)));
  const exposed = broken.mul(near).mul(flood.mul(-.26).add(.63));
  const cover = flood.mul(.644).mul(fade).mul(water.b.mul(.52).add(.48))
    .mul(exposed.oneMinus()).mul(mu.mul(-.22).add(1.056));
  return { output: vec4(lit, cover) };
}
