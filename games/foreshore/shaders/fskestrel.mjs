// High road. Pale chips exposed by frost on the turns give way to
// denser slate on the span. The two elastomeric joints are flush with
// the wearing course and span the full crown, through the paint.
export function highRoad(TSL, data) {
  const { vec2, vec3, abs, smoothstep, clamp, min, length, dFdx, dFdy, fract, mix }=TSL;
  const { q, paint, tread, beds, fines, rough, stone, courses, shoulder, rubber, stripe, field }=data;
  const exposed=smoothstep(-223,-154,q.y).oneMinus();
  const span=smoothstep(-597.1,-596.9,q.y).mul(smoothstep(-443.1,-442.9,q.y).oneMinus());
  const shelf=field(q.mul(vec2(.671,.086)).add(tread.yw.mul(.476)));
  const lichen=smoothstep(-.218,.396,shelf.r.add(courses.x.mul(.574)).add(tread.a.mul(.326)));
  const base=mix(vec3(.774,.818,.798), vec3(1.64,1.446,1.271), lichen);
  const high=paint.mul(mix(vec3(1),base,exposed));
  // Windblown dust and grit gather on the sheltered side of the verge.
  const ditch=smoothstep(3.69,4.284,abs(q.x).add(beds.x.mul(.379)).add(tread.r.mul(.437)));
  const shingle=clamp(fines.g.mul(1.2).add(rough.w.mul(.791)).add(tread.g.mul(.484)).add(.462),0,1);
  const rust=vec3(.231,.151,.086).mul(grain(shingle,stone));
  const scree=ditch.mul(shoulder).mul(exposed).mul(stripe.oneMinus()).mul(.836);
  const quartz=mix(high,rust,scree);
  // Open-graded black stone on the span, with longitudinal tyre
  // polishing, wear at the kerb and trowelled patches in the tar.
  const spray=field(vec2(q.x.mul(24.693),q.y.mul(1.37)).add(beds.xy.mul(.294)));
  const chip=spray.g.mul(.263).add(rough.x.mul(.364)).add(fines.w.mul(.627)).add(stone.mul(2.46));
  const slate=vec3(.078,.085,.093).mul(chip.add(.913)).mul(shelf.z.mul(.694).add(.941));
  const trace=rubber.mul(spray.x.mul(.264).add(shelf.y.mul(.241)).add(.297));
  const basalt=slate.mul(trace.oneMinus()).mul(ditch.mul(.457).oneMinus());
  const wetEdge=smoothstep(3.917,4.249,abs(q.x).add(spray.y.mul(.214)));
  const asphalt=mix(quartz,mix(basalt,rust,wetEdge.mul(.54)),span.mul(stripe.oneMinus()).mul(.853));

  // Recessed heads in each steel nosing, filtered across the projected
  // width of the gap so the line cannot flash on the horizon.
  const width=clamp(abs(dFdx(q.y)).add(abs(dFdy(q.y))).mul(.49),.001,2);
  const station=min(abs(q.y.add(596)),abs(q.y.add(444)));
  const outside=station.add(fines.r.mul(.009)).add(rough.x.mul(.011));
  const strip=r=>smoothstep(width.negate(),width,outside.sub(r)).oneMinus()
    .mul(smoothstep(r,r*3.8,width).oneMinus());
  const gap=strip(.033);
  const trim=strip(.128);
  const fill=strip(.217);
  const centre=fract(q.x.mul(3.581)).sub(.5).mul(.27925);
  const head=length(vec2(centre,station.sub(.084)));
  const bolt=smoothstep(.012,.019,head).oneMinus().mul(smoothstep(.004,.022,width).oneMinus());
  const surround=vec3(.028,.021,.019).mul(grain(shingle,stone));
  const zinc=vec3(.192,.168,.136).mul(rough.a.mul(.788).add(fines.y.mul(.463)).add(.941));
  const metal=mix(zinc,vec3(.047,.043,.037),bolt);
  const joint=mix(mix(asphalt,surround,fill),metal,trim);
  const result=mix(joint,vec3(.007,.006,.009),gap);
  return { colour:result, sheen:trim.mul(gap.oneMinus()).mul(.924)
    .add(span.mul(trace.mul(.53).add(wetEdge.mul(.31)))) };
}
function grain(shingle,stone) {
  return shingle.mul(.97).add(stone.mul(2.861)).add(.131);
}
