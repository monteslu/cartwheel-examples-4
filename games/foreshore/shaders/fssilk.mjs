import { air, random } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';

export const name = 'fssilk';
export const params = { ...lighting, grain: random };

// The graphics live in the unrolled cloth. Filter their edges in screen
// space so folds do not turn the curved outlines into little steps.
export function surface(ctx) {
  const { TSL, p, caster } = ctx;
  if (caster) return {};
  const { attribute, cameraPosition, positionWorld, vec2, vec3, abs, min, max, smoothstep,
    length, dot, normalize, mix, clamp, select, dFdx, dFdy, texture, sin, pow } = TSL;
  const uv = attribute('pattern', 'vec4');
  const base = attribute('inkBase', 'vec3');
  const trim = attribute('inkTrim', 'vec3');
  const accent = attribute('inkPip', 'vec3');
  const u = uv.x, v = uv.y, seed = uv.z;
  const cloth = vec2(u, v.mul(3.1)).toVar();
  const aa = clamp(max(length(dFdx(cloth)), length(dFdy(cloth))).mul(.625), .0008, .103).toVar();
  const inside = d => smoothstep(aa.negate(), aa, d).oneMinus();
  const lift = v.add(u.mul(seed.mul(.007).add(.064))).sub(sin(u.mul(3.7)).mul(.036));
  const lower = inside(lift.sub(.877).mul(-3.1));
  const panels = mix(mix(base, trim, inside(lift.sub(.172).mul(3.1))), accent, lower);
  const pip = mix(panels, trim, inside(abs(lift.sub(.832)).sub(.009).mul(3.1)));
  const x = u.sub(.51), y = v.sub(seed.mul(.027).add(.403)).mul(3.1);
  const sun = inside(max(length(vec2(x, y)).sub(.331), y.sub(.108)));
  const rim = inside(max(abs(y.sub(.213)).sub(.049), abs(x).sub(.397)));
  const sunrise = mix(mix(pip, accent, sun), trim, rim);
  const gull = (w,h) => {
    const d = abs(w).mul(2.39);
    const arch = d.mul(d.sub(1.11)).mul(.521);
    const span = d.oneMinus();
    const shape = abs(h.sub(arch)).sub(max(0, span).mul(.051));
    return inside(max(shape, span.mul(-.4)));
  };
  const wing = mix(mix(pip, accent, gull(x,y)), trim,
    gull(x.add(.127).mul(1.71), y.sub(.273).mul(1.71)));
  const tide = y.add(sin(u.mul(5.1).add(seed.mul(.413))).mul(.22));
  const breaker = mix(mix(pip, trim, inside(abs(tide.add(.16)).sub(.49))), accent,
    inside(abs(tide.add(.366)).sub(.074)));
  const rings = inside(min(abs(u.sub(.28)).sub(.101),abs(u.sub(.716)).sub(.106)));
  const warning = mix(mix(base,trim,rings),accent,inside(u.sub(.063)));
  const graphic = select(uv.w.lessThan(.5), sunrise,
    select(uv.w.lessThan(1.5), wing, select(uv.w.lessThan(2.5),breaker,warning)));

  const border = min(min(u, u.oneMinus()), min(v,v.oneMinus()).mul(3.1));
  const hem = inside(border.sub(.019));
  const seam = inside(abs(border.sub(.013)).sub(.0016)).mul(smoothstep(.003,.022,aa).oneMinus());
  const thread = texture(p.grain, cloth.mul(vec2(2.167, 1.317)).add(seed.mul(.117))).rgb.sub(.5);
  const colour = graphic.mul(hem.mul(-.33).add(.97)).add(seam.mul(.14)).mul(thread.y.mul(.106).add(1));
  const eye = normalize(cameraPosition.sub(positionWorld));
  const original = normalize(attribute('fold', 'vec3'));
  const N = select(dot(eye, original).lessThan(0), original.negate(), original);
  const azimuth = dot(N, p.sun);
  const direct = sunlight(ctx, .031);
  const sunbeam = vec3(1.83, .947, .477).mul(direct);
  const ambient = mix(vec3(.203,.21,.288), vec3(.491,.566,.763), N.y.mul(.5).add(.5));
  const through = abs(azimuth).mul(.624).mul(hem.mul(.473).oneMinus());
  const frosted = pow(clamp(dot(eye, N), 0, 1).oneMinus(), 3);
  const fibre = frosted.mul(vec3(.069,.057,.052)).mul(direct.add(.62));
  const iridescence = pow(max(0,dot(N,normalize(eye.add(p.sun)))), 39);
  const clothLight = ambient.add(sunbeam.mul(max(0, azimuth).add(through)));
  const brightness = colour.mul(clothLight).add(fibre).add(sunbeam.mul(iridescence.mul(.141)));
  return air(ctx, brightness);
}
