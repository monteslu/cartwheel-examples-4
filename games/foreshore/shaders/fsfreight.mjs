// Tyres unload on the apex, then bite as the driver straightens up.
// A vehicle's two wheel paths share a trajectory, not the same wear.
// The more regular polished bands underneath still match the lines
// where race.c finds less standing water.
export function freight(TSL, { q, bend, field, pixel, beds, tread, courses, fines, rough,
  rubber, stone, newStone, stencil, shoulder, wash }) {
  const { vec2, vec3, mix, min, clamp, smoothstep, abs, dFdx, dFdy } = TSL;
  // Sample each side of the crown independently, keeping one smooth
  // path through crossover turns. Fine sidewall streaks fade over
  // the projected lateral footprint rather than the length of a pixel.
  const right = smoothstep(-.687,.891,q.x);
  const line = field(vec2(q.y.mul(.0347),right.mul(10.7).add(21.71)));
  const roll = field(vec2(q.y.mul(.00943).add(41.877),right.mul(6.13).add(13.46)));
  const angle = mix(-2.085,2.017,right).add(bend.mul(.293)).add(roll.z.mul(.698));
  const centre = angle.add(line.y.mul(.591)).add(line.a.mul(roll.r).mul(.53));
  const offset = q.x.sub(centre).toVar();
  const width = roll.g.mul(.124).add(.819);
  const lane = abs(offset).sub(width).toVar();
  const support = smoothstep(.41,.893,abs(q.x));
  const contact = field(vec2(lane.mul(9.23),q.y.mul(.291)).add(tread.xy.mul(.237)));
  const pattern = field(vec2(lane.mul(54.1).add(line.g.mul(.734)),q.y.mul(.661)));
  const area = min(abs(dFdx(lane)).add(abs(dFdy(lane))),.281);
  const band = (w,edge) => smoothstep(w,area.add(w+edge),abs(lane)).oneMinus();
  const pressure = smoothstep(-.204,.299,line.r.add(roll.w.mul(.491)).add(courses.g.mul(.317)));
  const debris = smoothstep(-.251,.261,contact.z.add(tread.g.mul(.31)).add(fines.g.mul(.263)));
  const abrasion = contact.g.mul(.49).add(pattern.b.mul(.733)).add(debris.mul(.481)).add(.576);
  const tractor = band(.064,.068).mul(.527).add(band(.124,.174).mul(.26))
    .mul(pressure).mul(abrasion).mul(support).mul(smoothstep(.044,.206,area).oneMinus());
  // Across some bends a faint, wider scrub still cuts through
  // fresher tyre stains. Never extend this onto the new repairs.
  const apex = abs(q.x.sub(angle).sub(line.z.mul(1.891)).add(roll.w.mul(3.91)));
  const oval = abs(apex.sub(.76)).add(tread.g.mul(.049));
  const brake = smoothstep(.117,.402,line.b.add(roll.g.mul(.451)).add(abs(bend).mul(.157)));
  const rub = smoothstep(.069,.148,oval).oneMinus().mul(brake).mul(support)
    .mul(clamp(pattern.g.mul(.387).add(contact.r.mul(.529)).add(.684),0,1));
  const ruts = clamp(tractor.mul(.53).add(rub.mul(.41)),0,.697)
    .mul(newStone.mul(.718).oneMinus()).mul(wash.oneMinus()).toVar();
  const polished = clamp(pressure.mul(.417).add(contact.x.mul(.489)).add(.384),.122,1);
  const grit = clamp(fines.z.mul(.533).add(rough.g.mul(.319)).add(stone.mul(1.79)).add(.213),.083,1);
  const base = clamp(rubber.mul(.41).add(ruts.mul(.79)),0,1);
  const wheel = clamp(base.mul(polished).add(line.g.mul(.287)).add(.039),0,1);
  // Crushed stone, oxide and salt washed out of the cutting. A
  // concentration of dark clasts forms at the edge of the fan.
  const fan = field(vec2(q.x.mul(1.291).add(q.y.mul(.0743)),q.y.mul(.251))
    .add(beds.rg.mul(1.38)).add(tread.rb.mul(.81)));
  const shingle = field(q.mul(vec2(6.253,4.522)).add(fan.zy.mul(.841)));
  const mound = fan.r.add(shingle.z.mul(.438)).add(beds.g.mul(.653))
    .add(fines.b.mul(.374)).add(rough.x.mul(.173));
  const fans = smoothstep(2.616,4.091,abs(q.x).add(mound.mul(.936)).add(tread.y.mul(.37)));
  const stones = smoothstep(.103,.517,mound).mul(fans)
    .mul(newStone.mul(.571).oneMinus()).mul(stencil.mul(.647).oneMinus()).toVar();
  const edge = smoothstep(.02,.183,abs(mound.sub(.189))).oneMinus().mul(fans);
  const iron = mix(vec3(.121,.089,.061),vec3(.294,.239,.187),shingle.x.add(.5));
  const terra = iron.mul(grit.mul(1.431).add(.369));
  const salt = smoothstep(.193,.479,fan.b.add(shingle.y.mul(.427)).add(fines.z.mul(.387)));
  const dust = clamp(salt.mul(fans).mul(shoulder.mul(.763).add(.229)).add(stones.mul(.47)),0,1);
  const sparkle = grit.mul(dust).mul(smoothstep(.021,.114,pixel).oneMinus());
  const shade = ruts.add(edge.mul(.347)).add(wheel.mul(.121)).mul(stencil.mul(.341).oneMinus());
  const matt = clamp(shade.mul(.519).add(stones.mul(.761)).add(shoulder.mul(.273))
    .add(wash.mul(.369)),0,.884);
  return { ruts, wheel, stones, terra, dust, sparkle, shade, matt };
}
