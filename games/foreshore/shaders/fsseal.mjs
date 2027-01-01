import { sunlight, lighting } from './fsshadow.mjs';
import { image, random, air } from './fsair.mjs';
export const name = 'fsseal';
export const params = {
  aggregate:image, grain:random, ...lighting, frontTyres:'vec4', rearTyres:'vec4', racer:'vec4', rival:'vec4', axles:'vec4', contactPoint:'vec4',blueAxles:'vec4',blueContact:'vec4',
};

// Asphalt, repairs and the paint on top are one layer, so the lettering
// of a worn stripe stays on the actual crown of the road in every bend.
export function surface(ctx) {
  const { TSL, caster, p } = ctx;
  if (caster) return {};
  const { vec2, vec3, normalize, max, min, dFdx, dFdy, attribute, texture, clamp,
    smoothstep, abs, fract, positionWorld, cameraPosition, pow, mix, dot, length } = TSL;
  const seal = attribute('seal', 'vec3');
  const normal = normalize(attribute('radial','vec3'));
  const q = seal.xy;
  const field = (st) => texture(p.grain,st.div(256)).sub(.5).toVar();
  const beds = field(q.mul(vec2(.52,.113)));
  const tread = field(q.mul(vec2(2.36,.87)).add(beds.xz.mul(.71)));
  const fines = field(q.mul(15.4));
  const rough = field(q.mul(74));
  const micro = field(q.mul(144));
  const view = normalize(cameraPosition.sub(positionWorld)).toVar();
  const face = max(.001,dot(view,normal));
  const lane = q.x.add(beds.w.mul(.26)).add(tread.x.mul(.058));
  const rut = abs(abs(lane).sub(2.014));
  const rubber = smoothstep(.058,.53,abs(rut.sub(.798))).oneMinus();
  const shoulder = smoothstep(3.32,4.35, abs(q.x).add(tread.w.mul(.41)));
  const sealA = texture(p.aggregate, q.mul(.176).add(beds.zw.mul(.103))).r;
  const sealB = texture(p.aggregate, vec2(q.x.mul(.251).add(q.y.mul(.157)),q.y.mul(.251).sub(q.x.mul(.157)))).r;
  const stone = mix(sealA,sealB,tread.z.add(.5)).toVar();
  const sand = stone.sub(.16).add(rough.g.mul(.12)).add(micro.b.mul(.18)).toVar();
  const noise = beds.x.mul(.13).add(tread.r.mul(.1)).add(fines.b.mul(.1));
  const grit = vec3(.134,.124,.127).mul(sand.mul(2.45).add(noise).add(1));
  const surface = mix(grit,vec3(.149,.112,.084).mul(stone.mul(5).add(.31)), shoulder.mul(.84));
  const streaks = field(q.mul(vec2(21, .71)).add(tread.wy.mul(.27)));
  const track = rubber.mul(streaks.x.mul(.21).add(.25));
  // Isolated resurfaced patches shift with the lane. A thin tar seam
  // shifts in and out of the discoloured strip left by the road crew.
  const work = beds.z.add(beds.y.mul(.52)).add(tread.w.mul(.27));
  const seam = abs(work.add(fines.r.mul(.051)).add(rough.w.mul(.014)).sub(.31));
  const line = smoothstep(.002,.019,seam).oneMinus().mul(smoothstep(0,.131,tread.g));
  const fill = smoothstep(.278,.369,work).mul(.29);
  const cracks = abs(tread.z.add(beds.g.mul(.42)).add(fines.x.mul(.102)).add(rough.z.mul(.026)));
  const crack = smoothstep(.001,.012,cracks).oneMinus().mul(smoothstep(.17,.42,beds.r));
  // Hand-laid utility repairs follow the shoulder. Select incomplete
  // patches from station and lane, then chip the corners and vary the
  // aspect ratio, seams and colour of the new stone independently.
  const id = vec2(TSL.floor(q.x.mul(.25)),TSL.floor(q.y.mul(.083)));
  const select = texture(p.grain,id.add(vec2(.5,.5)).div(256)).level(0).toVar();
  const along = fract(q.y.mul(.083)).sub(.5).mul(12.05).add(select.z.sub(.5).mul(3.21));
  const across = abs(q.x).sub(2.761).add(select.x.sub(.5).mul(1.79));
  const jagged = fines.w.mul(.047).add(rough.b.mul(.032)).add(micro.r.mul(.023));
  const l = abs(along).sub(select.y.mul(2.58).add(.68)).add(jagged);
  const w = abs(across.add(along.mul(select.r.sub(.5)).mul(.11))).sub(select.z.mul(.67).add(.398)).add(jagged);
  const piece = max(l,w).add(rough.r.mul(.029));
  const repaired = smoothstep(.53,.75,select.a);
  const joint = abs(piece).add(jagged.mul(.66));
  const lip = smoothstep(.008,.043,joint).oneMinus().mul(repaired);
  const newStone = smoothstep(-.012,.008,piece).oneMinus().mul(repaired);
  const wear = TSL.clamp(line.mul(.496).add(crack.mul(.58)).add(lip.mul(.62)),0,.901);
  const asphalt = surface.mul(track.oneMinus()).mul(fill.oneMinus()).mul(wear.oneMinus()).mul(newStone.mul(.438).oneMinus());
  const chip = rough.r.mul(.008).add(fines.y.mul(.0045)).add(micro.x.mul(.005));
  const scuff = smoothstep(-.31,-.04,sand.add(rough.b.mul(.51)).add(fines.r.mul(.27)));
  const footprint = clamp(abs(dFdx(q.x)).add(abs(dFdy(q.x))), .001,.095);
  const stripe = (d, width) => smoothstep(footprint.negate(),footprint,d.add(chip).sub(width)).oneMinus();
  const edge = stripe(abs(abs(q.x).sub(3.928)), .053);
  const dash = abs(fract(q.y.mul(.1).add(.35)).sub(.5));
  const broken = stripe(dash,.19);
  const middle = stripe(abs(q.x),.063).mul(broken);
  const paint = mix(vec3(.8,.751,.616),vec3(.962,.44,.063),middle);
  const stencil = max(edge,middle).mul(scuff).mul(wear.oneMinus());
  const albedo = mix(asphalt,paint.mul(stone.mul(1.48).add(.61)),stencil);
  // A worn centre line and the rarely swept verge reflect differently.
  const detail = smoothstep(.061,.29,face);
  const ripple = rough.xw.mul(.11).add(micro.yz.mul(.094)).add(fines.xy.mul(.041)).mul(detail);
  const N = normalize(normal.add(vec3(ripple.x,0,ripple.y)));
  const H = normalize(p.sun.add(view));
  const smooth = clamp(rubber.mul(.68).add(newStone.mul(.24)).add(fill).add(line.mul(.94)).add(beds.b.mul(.42)),0,1);
  const sky = mix(vec3(.214,.232,.349),vec3(.789,.332,.194),pow(max(0,dot(p.sun,view.negate())),8));
  const reflected = sky.mul(pow(face.oneMinus(),4).mul(.36).add(.032));
  const glint = pow(max(0,dot(N,H)),smooth.mul(132).add(25)).mul(smooth.mul(.31).add(.082));
  const diffuse = vec3(.502,.576,.821).add(vec3(1,.53,.279).mul(max(0,dot(N,p.sun))).mul(2.57));
  const sun = vec3(1,.457,.188).mul(glint);
  const direct = sunlight(ctx,.028).mul(seal.z);
  const light = mix(vec3(.287,.359,.529),diffuse,direct);
  const cloth = albedo.mul(light).add(reflected.mul(smooth.mul(.92).add(.5)).mul(direct.mul(.714).add(.286))).add(sun.mul(direct));
  // Moving ambient occlusion under each pair of trucks and a car's
  // underbody feeds a narrow, darker core into the longer cast shadows.
  const contact = (body,w,h) => {
    const d = q.sub(body.xy);
    const side = d.x.mul(body.z).sub(d.y.mul(body.w));
    const along = d.y.mul(body.z).add(d.x.mul(body.w));
    return smoothstep(.17,1,length(vec2(side.div(w),along.div(h)))).oneMinus();
  };
  const ao = max(contact(p.racer,.49,.91),contact(p.rival,.49,.91));
  const wheels = (point, basis) => {
    const d = positionWorld.xz.sub(point);
    const side = abs(dot(d,basis.zw));
    const reach = abs(dot(d,vec2(basis.w,basis.z.negate())));
    const distance = length(vec2(side.sub(.123),reach));
    return smoothstep(.006,.089,distance).oneMinus().add(smoothstep(.05,.216,distance).oneMinus().mul(.39));
  };
  const pair = (axles,basis) => max(wheels(axles.xy,basis),wheels(axles.zw,basis));
  const tyre = max(pair(p.axles,p.contactPoint),pair(p.blueAxles,p.blueContact));
  const palm = smoothstep(.03,.142,length(positionWorld.xz.sub(p.contactPoint.xy))).oneMinus();
  const rolling = max(palm,tyre);
  // Low beams and tyre contact follow the nearest car through the
  // bends. The spot is wider and weaker at the end of each light cone.
  const front = p.frontTyres.xy.add(p.frontTyres.zw).mul(.5);
  const rear = p.rearTyres.xy.add(p.rearTyres.zw).mul(.5);
  const ahead = normalize(front.sub(rear));
  const centre = front.add(rear).mul(.5);
  const axleLine = normalize(p.frontTyres.zw.sub(p.frontTyres.xy));
  const r = positionWorld.xz.sub(centre);
  const d = vec2(dot(r,axleLine),dot(r,ahead));
  const underbody = smoothstep(.338,1,length(d.div(vec2(1.48,3.117)))).oneMinus();
  const mat = ao.mul(.48).add(underbody.mul(.886));
  const pairDistance = abs(d.x);
  const thread = ax => min(length(positionWorld.xz.sub(ax.xy)),length(positionWorld.xz.sub(ax.zw)));
  const tyres = smoothstep(.076,.304,min(thread(p.frontTyres),thread(p.rearTyres))).oneMinus();
  const occlusion = clamp(rolling.add(mat).add(tyres),0,1);
  const beam = max(0,d.y.sub(2.117));
  const reach = smoothstep(.003,2.31,beam).mul(smoothstep(3.26,14.09,beam).oneMinus());
  const lamp = abs(pairDistance.sub(.563)).div(beam.mul(.176).add(.206));
  const throwLight = reach.mul(smoothstep(.21,1,lamp).oneMinus()).mul(vec3(.102,.051,.016));
  return air(ctx,cloth.add(throwLight).mul(occlusion.mul(.973).oneMinus()));
}
