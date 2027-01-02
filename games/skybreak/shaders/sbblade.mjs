import { covered, trailRange } from './sbsample.mjs';
import { silhouettes, riderShade } from './sbshade.mjs';
import { sprig, windOffset } from './sbwind.mjs';
import { leaves, undergrowth } from './sbleaves.mjs';
// Flexible grass and rigid debris share each patch. The root has zero
// travel, the knee bends less than the tip, and stones stay anchored.
export const name = 'sbblade';
export const params = {
  sun: 'vec3',
  wind: 'float',
  focus: 'float',
  moisture: 'float',
  ...silhouettes,
  toe: 'vec4',
  heel: 'vec4',
  ...leaves,
};

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { positionWorld, cameraPosition, dot, normalize, vec3, vec4, smoothstep, max, clamp, pow, length } =
    TSL;
  const blade = covered(TSL, sprig(TSL));
  const sign = TSL.step(0, TSL.attribute('plume', 'vec2')).oneMinus();
  const edgeBits = covered(TSL, TSL.vec2(sign.x.sub(sign.y), max(sign.x, sign.y)));
  const at = base.position;
  // Sink the tips into the distant sward before new strips enter view.
  // The fixed terrain mesh supplies the colour behind those tufts.
  const far = smoothstep(37, 62, length(cameraPosition.sub(at)));
  const position = at.add(windOffset(TSL, at, p.wind, blade.w)).sub(vec3(0, far.mul(blade.w).mul(1.27), 0));
  return leafSurface(TSL, p, base, position, blade, edgeBits);
}

export function leafSurface(TSL, p, base, position, blade, edgeBits) {
  const { positionWorld, cameraPosition, dot, normalize, vec3, vec4, smoothstep, max, clamp, pow, length } =
    TSL;
  const shade = riderShade(TSL, p, positionWorld);
  const eye = normalize(cameraPosition.sub(positionWorld));
  const rim = pow(max(0, dot(eye.negate(), p.sun)), 4);
  // Translucent tips and hard glints both need a direct beam. Fade
  // them together below the ridge, where the sky still reflects.
  const daylight = smoothstep(.034, .218, blade.g);
  const transmission = smoothstep(0, 0.13, blade.w).mul(rim).mul(daylight);
  const edge = vec3(1, 0.88, 0.34).mul(transmission).add(1);
  // Soft contact in the leaves above the ground decal. Use the tyre
  // line in world space so the two lobes also fit a leaning frame.
  const line = p.toe.xyz.sub(p.heel.xyz);
  const rear = positionWorld.sub(p.heel.xyz);
  const front = positionWorld.sub(p.toe.xyz);
  const t = clamp(dot(rear, line).mul(0.657), 0, 1);
  const across = rear.sub(line.mul(t));
  const wheel = (q, load) => TSL.exp(dot(q, q).mul(-43)).mul(load);
  const tyres = wheel(rear, p.heel.w).add(wheel(front, p.toe.w));
  const body = TSL.exp(dot(across, across).mul(-5.5));
  const load = TSL.mix(p.heel.w, p.toe.w, t);
  const contact = tyres.mul(0.58).add(body.mul(load).mul(0.34));
  // A rolling leaf shifts from diffuse to a slender waxy reflection.
  // Ease out the flash on subpixel blades and faces at grazing angles.
  const u = TSL.dFdx(positionWorld).toVar(),
    v = TSL.dFdy(positionWorld).toVar();
  const face = TSL.cross(u, v).toVar();
  const normal = face.mul(TSL.float(1).div(TSL.sqrt(max(0.0000000000000001, dot(face, face)))));
  const half = normalize(eye.add(p.sun));
  const sheen = pow(clamp(TSL.abs(dot(half, normal)), 0, 1), 18);
  const clear = smoothstep(0.044, 0.28, TSL.abs(dot(eye, normal))).mul(
    smoothstep(0.00027, 0.00167, max(dot(u, u), dot(v, v))).oneMinus(),
  );
  const flash = smoothstep(0.011, 0.17, blade.w).mul(sheen).mul(clear);
  const silk = blade.rgb.mul(vec3(0.98, 0.73, 0.39)).mul(flash).mul(daylight);
  const cast = undergrowth(TSL, p, positionWorld).mul(smoothstep(0.012, 0.27, blade.g));
  const scattered = vec3(0.67, 0.55, 0.39).mul(cast).oneMinus();
  // Fold the lit face towards its midrib. Work in screen derivatives
  // to drop the vein before the whole leaf fits in a single pixel.
  const lateral = edgeBits.x;
  const offset = TSL.abs(lateral);
  const width = TSL.abs(TSL.dFdx(lateral)).add(TSL.abs(TSL.dFdy(lateral)));
  const near = smoothstep(0.16, 0.71, width).oneMinus().mul(edgeBits.y);
  const vein = smoothstep(0.008, 0.13, offset).oneMinus();
  const fold = lateral.mul(0.51).add(TSL.sin(lateral.mul(7.44)).mul(0.117));
  const ray = normalize(
    u
      .mul(TSL.dFdx(lateral))
      .add(v.mul(TSL.dFdy(lateral)))
      .add(vec3(0.00000001)),
  );
  const facing = TSL.select(dot(normal, eye).lessThan(0), normal.negate(), normal);
  const roll = normalize(facing.add(ray.mul(fold)));
  const lobe = pow(clamp(dot(roll, half), 0, 1), 27);
  const gloss = vec3(0.96, 0.85, 0.61).mul(lobe.mul(0.46).add(vein.mul(0.24)));
  const rimShade = dot(roll, p.sun).sub(dot(facing, p.sun)).mul(0.78).sub(offset.mul(offset).mul(0.23));
  const veinLight = gloss.add(rimShade).mul(near).add(1);
  // A film of water reduces scattering from the leaf. At a low angle
  // the reflected sky starts to dominate. Resolve a small hard glint
  // on a rolling edge only while the blade spans several pixels.
  const tilt = clamp(dot(roll, eye), 0, 1);
  const open = smoothstep(-.24, .68, roll.y.mul(tilt).mul(2).sub(eye.y));
  const sky = TSL.mix(vec3(.022,.044,.017), vec3(.161,.291,.463), open);
  const fresnel = pow(tilt.oneMinus(), 4.7).mul(.38).add(.041);
  const tips = smoothstep(.009,.16,blade.w);
  const dew = tips.mul(.74).add(.26).mul(p.moisture);
  const sparkle = pow(lobe, 5.3).mul(clear).mul(.94).mul(smoothstep(.018,.24,blade.g));
  const shine = sky.mul(fresnel).add(vec3(1,.919,.718).mul(sparkle)).mul(dew);
  // A dry blade still carries a broad sky reflection on its waxy
  // cuticle. Average the reflection as the tip narrows below a pixel.
  // Suppress it on the rigid stones which share the grass draw.
  const tip = tips.mul(p.moisture.oneMinus()).mul(smoothstep(.004,.046,blade.g));
  const horizon = smoothstep(-.48,.56,eye.y);
  const reflected = TSL.mix(horizon.mul(.57).add(.18), open, clear.mul(.54));
  const pale = TSL.mix(vec3(.017,.031,.009), vec3(.084,.151,.251), reflected);
  const coat = TSL.mix(.047, fresnel.mul(.4).add(.027), clear).mul(tip);
  const wet = vec3(.38,.223,.125).mul(p.moisture).oneMinus();
  const color = blade.xyz
    .mul(edge)
    .mul(veinLight)
    .add(silk)
    .mul(wet)
    .mul(coat.oneMinus())
    .add(pale.mul(coat))
    .add(shine)
    .mul(shade)
    .mul(scattered)
    .mul(max(0.13, contact.oneMinus()));
  const range = length(cameraPosition.sub(positionWorld));
  const mask = trailRange(TSL, range, p.focus);
  return { position, output: vec4(color.mul(base.color.rgb).add(base.emissive), mask) };
}
