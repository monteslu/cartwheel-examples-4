import { sunlight, lighting } from './fsshadow.mjs';
import { image, random, air } from './fsair.mjs';
import { lamps, lowBeams } from './fslamps.mjs';
import { wetSeal } from './fsrunoff.mjs';
import { highRoad } from './fskestrel.mjs';
import { freight } from './fsfreight.mjs';
import { chalk } from './fschalk.mjs';
export const name = 'fsseal';
export const params = {
  aggregate:image, grain:random, ...lighting, frontTyres:'vec4', rearTyres:'vec4', racer:'vec4', rival:'vec4', echo:'vec4', frontPair:'vec4',backPair:'vec4',palms:'vec4',blueFront:'vec4',blueRear:'vec4',
  tracks:{...random,mipmaps:false}, ...lamps,
  packFilm:{...random,mipmaps:false}, gold:'vec4', violet:'vec4', mint:'vec4',
  puddleEye:'vec4', puddleF:'vec3', puddleR:'vec3', puddleU:'vec3',
  puddle:{texture:true,wrap:'clamp',filter:'linear',mipmaps:false},
};

// Asphalt, repairs and the paint on top are one layer, so the lettering
// of a worn stripe stays on the actual crown of the road in every bend.
export function surface(ctx) {
  const { TSL, caster, p } = ctx;
  if (caster) return {};
  const { vec2, vec3, normalize, max, min, dFdx, dFdy, attribute, texture, clamp,
    smoothstep, abs, fract, positionWorld, cameraPosition, pow, mix, dot, length } = TSL;
  const seal = attribute('seal', 'vec3');
  const geometry=attribute('radial','vec4');
  const normal = normalize(vec3(geometry.x,1,geometry.z));
  const bend = geometry.y;
  const q = seal.xy;
  const field = (st) => texture(p.grain,st.div(256)).sub(.5).toVar();
  const beds = field(q.mul(vec2(.52,.113)));
  const tread = field(q.mul(vec2(2.36,.87)).add(beds.xz.mul(.71)));
  const fines = field(q.mul(15.4));
  const rough = field(q.mul(74));
  const micro = field(q.mul(144));
  const view = normalize(cameraPosition.sub(positionWorld)).toVar();
  const face = max(.001,dot(view,normal));
  const lane = q.x.sub(bend.mul(.362)).add(beds.w.mul(.26)).add(tread.x.mul(.058));
  const rut = abs(abs(lane).sub(2.014));
  const rubber = smoothstep(.052,.519,abs(rut.sub(.798))).oneMinus();
  const shoulder = smoothstep(3.29,4.19, abs(q.x).add(tread.w.mul(.495)).add(beds.r.mul(.552)));
  const sealA = texture(p.aggregate, q.mul(.176).add(beds.zw.mul(.103))).r;
  const sealB = texture(p.aggregate, vec2(q.x.mul(.251).add(q.y.mul(.157)),q.y.mul(.251).sub(q.x.mul(.157)))).r;
  const stone = mix(sealA,sealB,tread.z.add(.5)).toVar();
  // Exposed 6–18 mm stones and flecks of quartz. Four lattice corners
  // contribute to a pixel. The displaced centres stay far enough from
  // the next cell that their support never ends at a grid boundary.
  const pixel=max(length(dFdx(q)),length(dFdy(q))).toVar();
  const near=smoothstep(.0038,.022,pixel).oneMinus();
  const bed=q.mul(47.3).add(beds.xz.mul(8.27)).add(fines.yw.mul(.38)).toVar();
  const origin=TSL.floor(bed);
  const local=fract(bed).toVar();
  let gravel=TSL.float(0), quartz=TSL.float(0);
  let facets=vec2(0,0);
  for (const [x,y] of [[0,0],[1,0],[0,1],[1,1]]){
    const corner=vec2(x,y);
    const cell=texture(p.grain,origin.add(corner).add(.5).div(256)).level(0).toVar();
    const v=local.sub(corner).add(cell.xy.sub(.5).mul(.597)).toVar();
    const scale=cell.z.mul(.321).add(.197);
    const shape=max(abs(v.x),abs(v.y)).mul(.43).add(length(v).mul(.57));
    const amount=smoothstep(scale.mul(.511),scale,shape).oneMinus().toVar();
    gravel=gravel.add(amount.mul(cell.a.sub(.342)));
    quartz=quartz.add(amount.mul(smoothstep(.885,.983,cell.w)));
    facets=facets.add(v.mul(amount).mul(cell.a.add(.25)));
  }
  const chips=gravel.sub(.092).mul(near).toVar();
  const sand = stone.sub(.16).add(rough.g.mul(.118)).add(micro.b.mul(.156)).add(chips.mul(.316)).toVar();
  const noise = beds.x.mul(.13).add(tread.r.mul(.1)).add(fines.b.mul(.1));
  // Courses of the older, pale aggregate run underneath later
  // repairs. The binder is burnished on packed wheel paths.
  const courses=field(vec2(q.x.mul(.462).add(q.y.mul(.019)),q.y.mul(.033)).add(beds.yw.mul(.322)));
  const age=clamp(courses.r.mul(1.26).add(beds.w.mul(.613)).add(.429),0,1);
  const tint=mix(vec3(.077,.079,.089),vec3(.181,.159,.147),age);
  const grit=tint.mul(sand.mul(2.19).add(noise).add(.976))
    .add(vec3(.119,.103,.089).mul(quartz).mul(near));
  const ochre = mix(vec3(.107,.086,.072),vec3(.228,.156,.089),courses.g.add(.5));
  const wash = shoulder.mul(smoothstep(-.396,.343,tread.r.add(beds.y.mul(.738)).add(fines.y.mul(.27))));
  const soil=ochre.mul(stone.mul(5.91).add(.213)).add(vec3(.173,.136,.117).mul(quartz).mul(near));
  const surface = mix(grit,soil, wash.mul(.913));
  const streaks = field(q.mul(vec2(21, .71)).add(tread.wy.mul(.27)));
  const polish = streaks.x.mul(.204).add(courses.g.mul(.294)).add(.351);
  const track = rubber.mul(polish);
  // Isolated resurfaced patches shift with the lane. A thin tar seam
  // shifts in and out of the discoloured strip left by the road crew.
  const work = beds.z.add(beds.y.mul(.52)).add(tread.w.mul(.27));
  const seam = abs(work.add(fines.r.mul(.051)).add(rough.w.mul(.014)).sub(.31));
  const line = smoothstep(.002,.019,seam).oneMinus().mul(smoothstep(0,.131,tread.g));
  const fill = smoothstep(.278,.369,work).mul(.29);
  const cracks = abs(tread.z.add(beds.g.mul(.42)).add(fines.x.mul(.102)).add(rough.z.mul(.026)));
  const crack = smoothstep(.003,.024,cracks).oneMinus().mul(smoothstep(.124,.361,beds.r));
  // Ravelled edges follow the longitudinal joint. Occasional sealant
  // carries a narrow, darker highlight along the old repair.
  const cut=abs(q.x.sub(beds.z.mul(.276)).add(tread.y.mul(.045)).add(fines.w.mul(.026)));
  const split=smoothstep(.003,.021,cut).oneMinus().mul(smoothstep(-.16,.21,beds.y));
  // Rain runs from the rock cutting down to the outer drain. Damp
  // stretches darken between the tyre paths and catch the last light.
  const flow = field(vec2(q.x.mul(.941).sub(q.y.mul(.063)),q.y.mul(.122)).add(beds.zy.mul(.577)));
  const hollow = flow.x.add(courses.w.mul(.927)).add(tread.y.mul(.223)).add(fines.y.mul(.173));
  const damp = smoothstep(.319,.582,hollow).mul(rubber.mul(.61).oneMinus())
    .mul(smoothstep(-.31,.57,shoulder.add(beds.r))).mul(wash.mul(.66).oneMinus());
  const dry = smoothstep(.14,.394,beds.x.sub(tread.b.mul(.21)));
  const branch = abs(beds.r.sub(tread.g.mul(.461)).add(fines.r.mul(.082)).add(rough.g.mul(.036)));
  const fissure = smoothstep(.001,.017,branch).oneMinus().mul(dry);
  // The seam coordinates come from the same survey as the crown,
  // wheel contacts and haptics. Edge cracks wander a few centimetres
  // from the cut and the exposed pitch is polished by the tyre paths.
  const repair=attribute('repair','vec4');
  const ragged=fines.w.mul(.047).add(rough.b.mul(.032)).add(micro.r.mul(.023));
  const margin=abs(repair.xy).sub(repair.zw).add(tread.yx.mul(.094)).add(ragged);
  const corner=TSL.fract(repair.z.mul(.619).add(repair.w.mul(.391)));
  const lapped=margin.x.add(margin.y).add(corner.mul(.391)).add(beds.x.mul(.189));
  const piece=max(max(margin.x,margin.y),lapped).add(rough.r.mul(.029)).toVar();
  const blur=min(pixel.mul(.572),.146);
  const joint=abs(piece).add(ragged.mul(.66));
  const lip=smoothstep(.013,blur.add(.068),joint).oneMinus().mul(smoothstep(.007,.126,pixel).oneMinus());
  const newStone=smoothstep(blur.add(.018).negate(),blur.add(.016),piece).oneMinus();
  const tar=lip.mul(smoothstep(-.171,.274,fines.z.add(tread.w)).mul(.453).add(.546));
  const patchAge=clamp(repair.w.mul(.082).add(repair.z.mul(.029)).add(courses.y.mul(.481)),0,1);
  const binder=mix(vec3(.041,.047,.059),vec3(.129,.114,.109),patchAge)
    .mul(sand.mul(2.133).add(noise).add(.959));
  // Loose fan of stone and wind-blown red dirt below the cutting.
  // Drainage collects on the downhill lip, then follows the camber.
  const drain=field(vec2(q.x.mul(1.39),q.y.mul(.239)).add(beds.zx.mul(.83)));
  const nearEdge=q.x.negate().add(beds.g.mul(1.31)).add(tread.r.mul(.44));
  const apron=smoothstep(2.47,3.98,nearEdge)
    .mul(smoothstep(.179,.542,drain.x.add(courses.x.mul(.861)).add(fines.x.mul(.287))));
  const bleed=smoothstep(.14,.38,abs(piece.sub(.157))).oneMinus()
    .mul(smoothstep(.037,.163,repair.y)).mul(smoothstep(-.08,.449,tread.x.add(fines.z.mul(.418))));
  const swept=mix(surface,binder,newStone.mul(wash.mul(.739).oneMinus()));
  const dust=clamp(apron.mul(.85).add(bleed.mul(.286)),0,1);
  const skin=mix(swept,soil,dust);
  const wear=clamp(line.mul(.61).add(crack.mul(.692)).add(split.mul(.74)).add(fissure.mul(.56))
    .mul(newStone.mul(.767).oneMinus()).add(tar.mul(.707)),0,.919);
  const asphalt=skin.mul(track.oneMinus()).mul(fill.mul(newStone.oneMinus()).oneMinus())
    .mul(wear.oneMinus()).mul(damp.mul(.437).oneMinus());
  const chip = rough.r.mul(.014).add(fines.y.mul(.0079)).add(micro.x.mul(.009));
  const roller=q.x.add(beds.r.mul(.024)).add(tread.z.mul(.012)).toVar();
  const scuff = smoothstep(-.229,-.015,sand.add(rough.b.mul(.504)).add(fines.r.mul(.302))
    .add(tread.r.mul(.193)).add(.053));
  const footprint = clamp(abs(dFdx(q.x)).add(abs(dFdy(q.x))), .001,.095);
  const stripe = (d, width) => smoothstep(footprint.negate(),footprint,d.add(chip).sub(width)).oneMinus();
  const edge = stripe(abs(abs(roller).sub(3.928)), .061);
  const dash = abs(fract(q.y.mul(.1).add(.35)).sub(.5));
  const broken = stripe(dash,.19);
  const twin = stripe(abs(abs(roller).sub(.112)),.054);
  const middle = mix(stripe(abs(roller),.063).mul(broken),twin,geometry.w);
  const paint = mix(vec3(.779,.761,.693),vec3(.863,.394,.051),middle)
    .mul(tread.x.mul(.173).add(beds.a.mul(.149)).add(.978));
  const stencil = max(edge,middle).mul(scuff).mul(wear.oneMinus()).mul(wash.mul(.417).oneMinus())
    .mul(dust.mul(.822).oneMinus()).mul(newStone.mul(.213).oneMinus());
  // Narrow, powdery wheel deposits pick out the high points in the
  // road. Each board leaves its own sliding window of marks. The
  // channels must not wrap onto the road in front of the other one.
  const behind = body => {
    const age = body.y.sub(q.y);
    return smoothstep(-.81,-.51,age).mul(smoothstep(9,12,age).oneMinus());
  };
  const deposit = texture(p.tracks,vec2(q.x.mul(.1).add(.5),q.y.mul(.0625)));
  const slide = TSL.Fn(()=>{
  const amount=max(deposit.r.mul(behind(p.racer)),deposit.g.mul(behind(p.rival))).toVar();
  TSL.If(p.gold.y.greaterThan(0),()=>{
    const streaks=texture(p.packFilm,vec2(q.x.mul(.08).add(.4),q.y.mul(.0625))).rgb;
    const age=vec3(behind(p.gold),behind(p.violet),behind(p.mint));
    const film=streaks.mul(age);
    amount.assign(max(amount,max(film.r,max(film.g,film.b))));
  });
  return amount;
  })();
  const fleck = clamp(rough.y.mul(.47).add(micro.r.mul(.41)).add(fines.x.mul(.34))
    .add(stone.mul(.48)).add(.22),0,.825).mul(wear.oneMinus());
  const traffic=freight(TSL,{q,bend,field,pixel,beds,tread,courses,fines,rough,rubber,
    stone,newStone,stencil,shoulder,wash});
  const tarred=mix(asphalt,paint.mul(stone.mul(1.48).add(.61)),stencil);
  const shoulderStone=mix(tarred,traffic.terra,traffic.stones.mul(.84));
  const gritSalt=vec3(.062,.059,.052).mul(traffic.sparkle);
  const painted=shoulderStone.mul(traffic.shade.oneMinus()).add(gritSalt);
  const pass=highRoad(TSL,{q,paint:painted,tread,beds,fines,rough,stone,courses,shoulder,rubber,
    stripe:stencil,field});
  // Dry wheels deposit urethane dust. A sliding wheel in the rain
  // squeezes water out instead, exposing a narrow stripe of asphalt.
  const marked = chalk(ctx,pass.colour,q,pixel,tread,beds,fines,rough,stone,wear);
  const albedo = mix(marked,vec3(.67,.424,.296),slide.mul(fleck).mul(p.squall.x.oneMinus()));
  // A worn centre line and the rarely swept verge reflect differently.
  const detail = smoothstep(.044,.296,face);
  const ripple = rough.xw.mul(.143).add(micro.yz.mul(.131)).add(fines.xy.mul(.059))
    .add(facets.mul(near).mul(.312)).mul(detail).mul(stencil.mul(.524).oneMinus());
  const N = normalize(normal.add(vec3(ripple.x,0,ripple.y).mul(damp.mul(.67).oneMinus())));
  const H = normalize(p.sun.add(view));
  const smooth = clamp(rubber.mul(.68).add(newStone.mul(.24)).add(tar.mul(.69)).add(fill).add(line.mul(.94))
    .add(beds.b.mul(.42)).add(damp.mul(1.23)).add(stencil.mul(.254)).add(pass.sheen).add(traffic.wheel.mul(.243)).sub(traffic.dust.mul(.498)),0,1);
  const sky = mix(vec3(.214,.232,.349),vec3(.789,.332,.194),pow(max(0,dot(p.sun,view.negate())),8));
  const bounce=traffic.matt.mul(.78).oneMinus().mul(clamp(tread.r.mul(.247)
    .add(beds.z.mul(.148)).add(fines.g.mul(.227)).add(.941),.481,1.184));
  const reflected = sky.mul(pow(face.oneMinus(),4).mul(.312).add(.028))
    .mul(damp.mul(1.71).add(1)).mul(bounce);
  const glint = pow(max(0,dot(N,H)),smooth.mul(132).add(25)).mul(smooth.mul(.31).add(.082).add(damp.mul(.863)));
  const diffuse = vec3(.502,.576,.821).add(vec3(1,.53,.279).mul(max(0,dot(N,p.sun))).mul(2.57));
  const sun = vec3(1,.457,.188).mul(glint).mul(bounce);
  const direct = sunlight(ctx,.028,true).mul(seal.z);
  const light = mix(vec3(.279,.341,.469),diffuse,direct);
  const cloth = albedo.mul(light).add(reflected.mul(smooth.mul(.92).add(.5)).mul(direct.mul(.714).add(.286))).add(sun.mul(direct));
  // Moving ambient occlusion under each pair of trucks and a car's
  // underbody feeds a narrow, darker core into the longer cast shadows.
  const contact = (body,w,h) => {
    const d = q.sub(body.xy);
    const side = d.x.mul(body.z).sub(d.y.mul(body.w));
    const along = d.y.mul(body.z).add(d.x.mul(body.w));
    return smoothstep(.17,1,length(vec2(side.div(w),along.div(h)))).oneMinus();
  };

  const patch = point => length(positionWorld.xz.sub(point));
  const wheels = axle => min(patch(axle.xy),patch(axle.zw));
  const distance = min(min(wheels(p.frontPair),wheels(p.backPair)),
    min(wheels(p.blueFront),wheels(p.blueRear)));
  const tyre = smoothstep(.016,.047,distance).oneMinus().mul(.59)
    .add(smoothstep(.018,.107,distance).oneMinus().mul(.36));
  const palm = smoothstep(.03,.142,min(patch(p.palms.xy),patch(p.palms.zw))).oneMinus();
  const packed=TSL.Fn(()=>{
  const ao = max(contact(p.racer,.49,.91),contact(p.rival,.49,.91)).toVar();
  const rolling = max(palm,tyre).toVar();
  TSL.If(p.gold.y.greaterThan(0),()=>{
    // The right edge of this rider's tyre trace carries the live
    // contact shadows from the moving trucks and palm.
    for (const [board,component] of [[p.gold,'r'],[p.violet,'g'],[p.mint,'b']]) {
      const rel=clamp(q.sub(board.xy),-1.22,1.22);
      const uv=rel.mul(vec2(.08,.125)).add(vec2(.9,.15625));
      rolling.assign(max(rolling,texture(p.packFilm,uv)[component]));
      ao.assign(max(ao,contact(board,.49,.91)));
    }
  });
  return vec2(ao,rolling);
  })().toVar();
  const ao=packed.x,rolling=packed.y;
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
  const thread = ax => min(length(positionWorld.xz.sub(ax.xy)),length(positionWorld.xz.sub(ax.zw)));
  const tyres = smoothstep(.076,.304,min(thread(p.frontTyres),thread(p.rearTyres))).oneMinus();
  const occlusion = clamp(rolling.add(mat).add(tyres),0,1);
  const throwLight = lowBeams(ctx,N,view,albedo,smooth.mul(.117).add(.025));
  const ghost = q.sub(p.echo.xy).div(vec2(.413,.619));
  const halo = smoothstep(.04,1,length(ghost)).oneMinus().mul(max(p.echo.z,0));
  const tide = vec3(.009,.172,.278).mul(halo);
  const wet = wetSeal(ctx,q,bend,face,albedo,stone,stencil,tread,throwLight,
    pow(max(0,dot(p.sun,view.negate())),8),light,slide,pixel);
  const finish = mix(cloth.add(throwLight),wet,p.squall.x);
  return air(ctx,finish.mul(occlusion.mul(.973).oneMinus()).add(tide));
}
