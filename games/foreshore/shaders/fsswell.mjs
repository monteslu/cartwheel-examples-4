// Packets of long swell enter the channel at an angle to the local
// wind. Track the broad surface in metres, including the parallax of
// the near face. Finer ripples sit on the displaced surface, keeping
// the chop, the crests and their reflections moving together.
export function swellFronts(TSL, p, plain, ray, field) {
  const { vec2, smoothstep, max, dot, clamp } = TSL;
  const across = vec2(.551, .8345);
  const along = vec2(-.8345, .551);
  const t = p.seconds;
  const wet = p.squall.x;
  const offing = field(plain.mul(.0051).add(vec2(t.mul(.0061), t.mul(-.0049))));
  const cross = field(vec2(dot(plain, along).mul(.0371).add(t.mul(.107)),
    dot(plain, across).mul(.0142).sub(t.mul(.039))).add(offing.xz.mul(.841)));
  const group = vec2(dot(plain, along).mul(.0237).add(t.mul(.032)),
    dot(plain, across).mul(.0796).add(t.mul(.531)))
    .add(offing.zy.mul(1.71)).add(cross.zy.mul(.622)).toVar();
  const sea = field(group);
  // The north wall and its dogleg at (217, -1207) shelter the moorings.
  const inside = smoothstep(169,264,plain.x).oneMinus().mul(smoothstep(-1207,-994,plain.y).oneMinus());
  const exposure = inside.mul(.879).oneMinus();
  const amplitude = clamp(offing.w.add(cross.w.mul(.53)).add(.619), .14, 1)
    .mul(wet.mul(.741).add(1)).mul(exposure).toVar();
  const metre = sea.x.add(cross.g.mul(.797)).add(sea.a.mul(.514))
    .mul(amplitude).mul(1.69);
  // Limit displacement at the grazing angle, before fog takes over.
  const dip = ray.y.negate();
  const travel = metre.mul(smoothstep(.015, .124, dip)).div(max(.095, dip));
  const point = plain.sub(ray.xz.mul(travel)).toVar();
  const offset = group.sub(vec2(dot(ray.xz,along),dot(ray.xz,across))
    .mul(vec2(.0237,.0796)).mul(travel)).toVar();
  // Both sides of the ridge are lit by the same finite difference
  // profile. Profile samples have no periodic phase or repeated train.
  const near = field(offset.add(vec2(0, .261)));
  const far = field(offset.sub(vec2(0, .261)));
  const mid = field(offset);
  const profile = (v) => v.r.add(v.a.mul(.514));
  const steep = profile(far).sub(profile(near)).mul(amplitude).toVar();
  const height = profile(mid).add(mid.b.mul(.227)).add(cross.g.mul(.318));
  const crest = height.mul(.617).add(steep.mul(.273)).add(amplitude.mul(.129)).toVar();
  const normal = across.mul(steep.mul(.263)).add(along.mul(cross.r.mul(.136)).mul(amplitude));
  return {point, normal, steep, height, crest, amplitude, offing, exposure};
}

// Wind strips flecks of spume off steep, exposed crests. Slower patches
// of disturbed water below the breaking lips form long pale trails.
export function windSea(TSL, p, sea, range, field, white, rough, wake, gold, body) {
  const { vec2, vec3, smoothstep, mix, clamp } = TSL;
  const wet=p.squall.x;
  const {point:q, steep, height, crest, amplitude, offing}=sea;
  const along=q.x.mul(.826).sub(q.y.mul(.564));
  const across=q.x.mul(.564).add(q.y.mul(.826));
  const t=p.seconds;
  const spit=field(vec2(along.mul(.098).add(t.mul(.061)),
    across.mul(.431).add(t.mul(1.471))).add(offing.gr).add(wake.xz.mul(.619)));
  const broken=field(vec2(along.mul(.617).sub(t.mul(.489)),across.mul(1.212)
    .add(t.mul(2.63))).add(spit.zy).add(wake.bg.mul(1.271)));
  const comb=spit.x.add(spit.w.mul(.653)).add(wake.w.mul(.583)).add(rough.mul(.34));
  const roughness=comb.add(broken.r.mul(.61)).add(broken.g.mul(.543)).toVar();
  const gust=smoothstep(.194,.469,crest.add(comb.mul(.127)).add(wet.mul(.109)));
  const fringe=smoothstep(.246,.719,roughness.add(steep.mul(.118)).add(wet.mul(.136)));
  const bubbles=clamp(gust.mul(fringe).mul(amplitude).mul(.641),0,.616);
  const windward=height.add(steep.mul(.84)).add(comb.mul(.423)).mul(amplitude);
  const face=smoothstep(-.327,.521,windward);
  const light=mix(vec3(.021,.072,.092),vec3(.223,.106,.045),gold);
  const through=light.mul(smoothstep(.031,.827,windward)).mul(white.mul(.841).add(.48));
  const shadow=face.mul(.563).add(.749);
  const scatter=mix(vec3(.357,.406,.464),vec3(.898,.594,.411),gold);
  const strand=mix(body.mul(shadow).add(through),scatter,bubbles);
  const discernible=smoothstep(633,2860,range).oneMinus().mul(sea.exposure);
  return mix(body,strand,discernible);
}
