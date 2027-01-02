import { crossHill } from './sbwind.mjs';
// Flexible grass and rigid debris share each patch. The root has zero
// travel, the knee bends less than the tip, and stones stay anchored.
export const name = 'sbblade';
const mask = { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: false };
export const params = {
  sun: 'vec3', wind: 'float', focus:'float', axisU: 'vec3', axisV: 'vec3',
  player: 'vec4', other: 'vec4', bike: mask, rival: mask,
  toe: 'vec4', heel: 'vec4',
  third: 'vec4', fourth: 'vec4', aqua: mask, gold: mask,
};

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { attribute, positionWorld, cameraPosition, dot, normalize, vec2, vec3, vec4,
    texture, smoothstep, max, clamp, pow, length } = TSL;
  const blade = attribute('plume', 'vec4');
  const at = base.position;
  const { gust, crosswind } = crossHill(TSL, at, p.wind);
  // Sink the tips into the distant sward before new strips enter view.
  // The fixed terrain mesh supplies the colour behind those tufts.
  const far = smoothstep(37, 62, length(cameraPosition.sub(at)));
  const position = at.add(vec3(gust, gust.mul(gust).mul(-.51), crosswind).mul(blade.w))
    .sub(vec3(0, far.mul(blade.w).mul(1.27), 0));
  // The same normalized shadow footprint falls on the strands and
  // the ground between them. Clamp to a clear border on the mask.
  function cast(origin, map) {
    const delta = positionWorld.sub(origin.xyz);
    const uv = vec2(dot(delta, p.axisU), dot(delta, p.axisV)).mul(0.22).add(0.5);
    const alpha = texture(map, clamp(uv, 0.003, 0.997)).w;
    return alpha.mul(origin.w).mul(smoothstep(4, 25, dot(delta, delta)).oneMinus());
  }
  const occlusion = (a) => vec3(1, 0.94, 0.63).mul(a).oneMinus();
  const shade = occlusion(cast(p.player, p.bike)).mul(occlusion(cast(p.other, p.rival)))
    .mul(occlusion(cast(p.third, p.aqua))).mul(occlusion(cast(p.fourth, p.gold)));
  const eye = normalize(cameraPosition.sub(positionWorld));
  const rim = pow(max(0, dot(eye.negate(), p.sun)), 4);
  const transmission = smoothstep(0, 0.13, blade.w).mul(rim);
  const edge = vec3(1, 0.88, 0.34).mul(transmission).add(1);
  // Soft contact in the leaves above the ground decal. Use the tyre
  // line in world space so the two lobes also fit a leaning frame.
  const line = p.toe.xyz.sub(p.heel.xyz);
  const rear = positionWorld.sub(p.heel.xyz);
  const front = positionWorld.sub(p.toe.xyz);
  const t = clamp(dot(rear,line).mul(.657),0,1);
  const across = rear.sub(line.mul(t));
  const wheel = (q, load) => TSL.exp(dot(q,q).mul(-43)).mul(load);
  const tyres = wheel(rear,p.heel.w).add(wheel(front,p.toe.w));
  const body = TSL.exp(dot(across,across).mul(-5.5));
  const load = TSL.mix(p.heel.w,p.toe.w,t);
  const contact = tyres.mul(.58).add(body.mul(load).mul(.34));
  // A rolling leaf shifts from diffuse to a slender waxy reflection.
  // Ease out the flash on subpixel blades and faces at grazing angles.
  const u = TSL.dFdx(positionWorld).toVar(), v = TSL.dFdy(positionWorld).toVar();
  const face = TSL.cross(u,v).toVar();
  const normal = face.mul(TSL.float(1).div(TSL.sqrt(max(.0000000000000001,dot(face,face)))));
  const half = normalize(eye.add(p.sun));
  const sheen = pow(clamp(TSL.abs(dot(half,normal)),0,1),18);
  const clear = smoothstep(.044,.28,TSL.abs(dot(eye,normal)))
    .mul(smoothstep(.00027,.00167,max(dot(u,u),dot(v,v))).oneMinus());
  const flash = smoothstep(.011,.17,blade.w).mul(sheen).mul(clear);
  const silk = blade.rgb.mul(vec3(.98,.73,.39)).mul(flash);
  const color = blade.xyz.mul(edge).add(silk).mul(shade).mul(max(.13, contact.oneMinus()));
  const range = length(cameraPosition.sub(positionWorld));
  const mask = p.focus.mul(smoothstep(0, 25, range).oneMinus()).oneMinus();
  return { position, output: vec4(color.mul(base.color.rgb).add(base.emissive), mask) };
}
