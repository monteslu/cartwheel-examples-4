// The practical low beams move with the suspension. Their broad cutoffs,
// amber fringes and separate specular lobes cross a skater at road speed.
export const lamps = { bulb: 'vec4', forward: 'vec3', lateral: 'vec3' };

export function lowBeams({ TSL, p }, normal, eye, colour, polish) {
  const { vec3, positionWorld, dot, max, abs, length, cross, smoothstep, pow } = TSL;
  const origin = positionWorld.sub(p.bulb.xyz).toVar();
  const up = cross(p.forward, p.lateral);
  const ahead = max(0, dot(origin, p.forward)).toVar();
  const across = dot(origin, p.lateral);
  const vertical = dot(origin, up).add(ahead.mul(0.052));
  const height = ahead.mul(0.219).add(0.156);
  const lower = smoothstep(0.22, 1, abs(vertical).div(height)).oneMinus();
  const hood = smoothstep(0.033, ahead.mul(0.167).add(0.247), vertical).oneMinus();
  const fade = smoothstep(0.012, 1.6, ahead).mul(smoothstep(10, 26, ahead).oneMinus());
  const range = fade.mul(lower).mul(hood).mul(3.74).div(ahead.mul(ahead).mul(0.042).add(1)).toVar();
  const reflect = normal.mul(dot(normal, eye).mul(2)).sub(eye);
  const beam = (sign) => {
    const offset = p.bulb.w.mul(sign);
    const delta = p.lateral.mul(offset).sub(origin);
    const L = delta.div(max(0.001, length(delta)));
    const flank = abs(across.sub(offset)).div(ahead.mul(0.374).add(0.314));
    const core = smoothstep(0.093, 1, flank).oneMinus();
    const glow = smoothstep(0.18, 1.91, flank).oneMinus().mul(0.27);
    const source = vec3(1, 0.719, 0.431)
      .mul(core)
      .add(vec3(1, 0.437, 0.113).mul(glow));
    const shine = pow(max(0.001, dot(reflect, L)), polish.mul(116).add(23)).mul(polish);
    const diffuse = colour.mul(max(0, dot(L, normal)));
    return source.mul(diffuse.add(shine));
  };
  return beam(-1).add(beam(1)).mul(range).mul(p.squall.x.mul(1.39).add(1));
}
