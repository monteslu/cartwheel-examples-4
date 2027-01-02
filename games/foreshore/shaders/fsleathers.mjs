import { air, random, image, canopy } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';
import { hide } from './fshide.mjs';
import { lamps, lowBeams } from './fslamps.mjs';
export const name = 'fsleathers';
export const params = { ...lighting, ...lamps, grain: random, panorama: image,
  courseView:{texture:true,wrap:'clamp',filter:'linear',mipmaps:false},
  helmetEye:'vec4', helmetAxis:'vec3', team: 'vec4', enamel:'vec4', crown:'vec4', edge:'vec4', echo:'float', motion:'float' };

// Seams, piping and numbers use the leather's bind coordinates, so the
// pieces stay sewn when elbows fold or a glove drops to the pavement.
function suit({ TSL, p }, a, tailoring) {
  const { vec2, vec3, abs, dot, clamp, mix, min, max, smoothstep } = TSL;
  const ink = vec3(.014,.019,.03);
  const red = p.team.rgb;
  // The grid wears different cuts as well as colours. Gold has black
  // upper sleeves, violet a diagonal sash, and green a dark bib.
  // Keep the number strokes and the reflective piping clear of each.
  const kit = id => max(0,abs(p.enamel.w.sub(id)).oneMinus()).toVar();
  const blue = kit(0).mul(p.team.w), gold = kit(1), violet = kit(2), green = kit(3);
  const white = vec3(.831,.767,.641);
  const x = abs(a.x), y = a.y;
  const pixel = clamp(max(TSL.length(TSL.dFdx(a)),TSL.length(TSL.dFdy(a))).mul(.353),.0011,.009).toVar();
  const stripe = (d,w) => smoothstep(pixel.negate(),pixel,abs(d).sub(w)).oneMinus().mul(min(1,TSL.float(w*1.4).div(pixel)));
  const stripePair = d => max(stripe(d,.0017),stripe(d.sub(.005),.0012));
  const arm = smoothstep(.131,.741,tailoring.x);
  const length = tailoring.y.mul(.724).sub(.094);
  const back = smoothstep(-.068,-.031,a.z).oneMinus();
  const shoulder = y.sub(1.454).add(x.mul(.41));
  const shoulderCap = smoothstep(1.378,1.405,y).mul(smoothstep(.143,.184,x));
  const bib = y.sub(1.192).sub(x.mul(.249));
  const bibWidth = x.sub(.154).sub(y.sub(1.382).mul(.11));
  const bibEdge = max(bib.negate(),bibWidth);
  const jacketMask = smoothstep(-.007,.007,bibEdge).oneMinus();
  const border = stripe(bibEdge.add(.009),.0034).mul(smoothstep(1.471,1.512,y).oneMinus());
  const collar = smoothstep(1.496,1.535,y).mul(smoothstep(.077,.13,x).oneMinus());
  // A stitched shoulder yoke closes over both sleeves. The dark
  // stretch inserts carry the arm from the armpit into the elbow cap.
  const bicep = length.add(a.z.mul(.291)).sub(.167).add(violet.mul(a.z).mul(.49))
    .add(blue.mul(.037)).sub(gold.mul(.027)).toVar();
  const racingStripe = stripe(bicep,.014).mul(arm);
  const elbow = smoothstep(-.038,-.029,bicep).oneMinus().mul(arm);
  const seam = max(stripe(bicep.add(.027),.004), stripePair(bicep.sub(.024)));
  const cuff = stripePair(length.sub(.469).add(a.z.mul(.272)));
  const bands = max(stripe(bicep.add(.056),.009).mul(gold),
    stripe(bicep.sub(.053),.014).mul(blue));
  const armFlash = max(max(seam,cuff),bands).mul(arm);
  const yoke = smoothstep(.004,.014,shoulder).mul(smoothstep(.203,.271,x).oneMinus());
  const yokePiping = stripe(shoulder,.004).mul(smoothstep(.184,.311,x).oneMinus());
  const dart = stripePair(x.sub(.103).add(y.sub(1.127).mul(.36))).mul(back);
  const high = max(max(shoulderCap,elbow),max(racingStripe,jacketMask));
  const dark = max(gold.mul(elbow),green.mul(jacketMask).mul(back));
  const main = mix(ink,red,high.mul(dark.oneMinus()));
  const bibCap = mix(main,red.mul(.418),yoke);
  const sash = y.sub(1.294).add(a.x.mul(.482)).add(a.z.mul(.159));
  const diagonal = max(stripe(sash,.021),stripe(sash.sub(.041),.006));
  const insert = max(shoulderCap.mul(green),diagonal.mul(violet).mul(arm.oneMinus()));
  const cap = mix(bibCap,white.mul(.752),insert);
  const zip = a.x.abs().mul(1).add(smoothstep(-.03,.019,a.z).oneMinus());
  const zipFront = stripe(zip,.006).mul(smoothstep(1.007,1.061,y));
  const binder = max(max(armFlash,yokePiping),border);
  const sleeves = mix(mix(cap,white,binder),ink,max(collar,zipFront));
  const belt = y.sub(a.z.mul(.093)).sub(1.013);
  const elastic = smoothstep(.041,.064,belt).mul(smoothstep(.181,.207,belt).oneMinus());
  const lumbar = x.sub(y.sub(.978).mul(.167)).sub(.091);
  const inset = smoothstep(.004,.014,lumbar).oneMinus().mul(elastic).mul(back);
  const pleats = TSL.sin(belt.mul(412).add(x.mul(7))).mul(.012).add(.033).mul(inset);
  const zipLip = max(stripe(lumbar,.0024).mul(back),dart).mul(elastic);
  const waist = mix(ink.add(pleats),vec3(.089,.083,.076),zipLip);
  // The seat is double-thickness suede. Run a separate elastic band
  // around the waist and a tapered race panel over each thigh. These
  // lines follow the foam cut into the bind mesh, clear of the cups.
  const seat = y.sub(.876).sub(x.sub(.101).mul(.412)).sub(a.z.mul(.146)).toVar();
  const seatYoke = max(seat.sub(.069),x.sub(.17)).toVar();
  const thigh = smoothstep(.536,.634,y).mul(smoothstep(.836,.914,y).oneMinus()).toVar();
  const pad = x.sub(.133).sub(y.sub(.733).mul(.214)).add(a.z.mul(.312)).toVar();
  const flash = smoothstep(.002,.011,pad).mul(thigh);
  const knee = smoothstep(.402,.491,y).mul(smoothstep(.54,.613,y).oneMinus());
  const lower = y.sub(.327).add(x.mul(.38)).sub(a.z.mul(.53)).toVar();
  const ankle = smoothstep(.191,.269,y).mul(smoothstep(.353,.463,y).oneMinus());
  const calf = stripe(lower,.021).mul(ankle);
  const leather = waist.add(vec3(.014,.017,.023).mul(arm.oneMinus()));
  const carbon = vec3(.018,.022,.029);
  const shadow = smoothstep(-.031,.036,seatYoke).oneMinus().mul(back).mul(smoothstep(.623,.784,y));
  const leg = mix(leather,mix(ink.add(.022),carbon,shadow),max(shadow,knee));
  const outside = smoothstep(.036,.048,pad).oneMinus().mul(thigh);
  const blueKnee = stripe(lower.add(.036),.009).mul(blue).mul(ankle);
  const goldPad = max(calf,max(blueKnee,mix(flash,outside.mul(flash),gold)));
  const facing = mix(leg,red.mul(.71),goldPad);
  const tab = max(stripe(lower.sub(.042),.0036).mul(ankle),stripe(pad.add(.012),.0031).mul(thigh));
  const tip = y.sub(.643).sub(x.sub(.158).mul(.472)).add(a.z.mul(.14));
  const piping = max(tab,max(stripe(tip,.005),stripe(tip.sub(.014),.002)).mul(flash));
  const seatThread = stripePair(seat.add(.003)).mul(back).mul(smoothstep(.714,.851,y));
  const panel = mix(mix(facing,vec3(.154,.116,.087),seatThread),white,piping);
  // Floating belt above the hip pads. The pale welt catches the
  // light either side of a gull embroidered in the centre back.
  const waistband=y.sub(1.059).add(a.z.mul(.037)).add(x.mul(.064)).toVar();
  const band = smoothstep(-.006,.004,waistband).mul(smoothstep(.035,.041,waistband).oneMinus());
  const join = smoothstep(.116,.137,belt);
  const waistEdge = max(stripePair(waistband.add(.009)),stripe(waistband.sub(.032),.0026));
  const sideGusset = tailoring.z.mul(back).mul(arm.oneMinus());
  const ribs = y.mul(311).add(a.z.mul(42)).add(x.mul(51));
  const rib = TSL.sin(ribs).mul(.017).add(.032).mul(sideGusset);
  const gusset = mix(panel,ink.add(rib),sideGusset.mul(.731));
  const beltColour = mix(red.mul(.231),red.mul(.634),smoothstep(.012,.016,waistband));
  const belted = mix(mix(gusset,beltColour,band),white.mul(.582),waistEdge);
  const patch = max(x.sub(.047),waistband.sub(.018).abs().sub(.024));
  const wing = TSL.sin(x.mul(62)).mul(.012).add(.011);
  const gull = stripe(waistband.sub(wing),.006).mul(smoothstep(.019,.044,x).oneMinus());
  const stitched = mix(belted,mix(ink,white,gull),smoothstep(-.001,.004,patch).oneMinus().mul(back));
  const body = mix(stitched,sleeves,max(join,arm));
  // A woven breast yoke runs across the shoulders and stops at the
  // centre zip. The smaller race patch sits above it, on the left.
  const front = smoothstep(.015,.048,a.z).mul(arm.oneMinus()).toVar();
  const breast = front.mul(smoothstep(1.154,1.213,y)).mul(smoothstep(1.455,1.511,y).oneMinus());
  const seamHeight = y.sub(1.299).sub(x.mul(.377)).add(a.z.mul(.057));
  const unzipped = smoothstep(.007,.013,x).mul(breast);
  const stormFlap = smoothstep(-.027,-.014,seamHeight).oneMinus().mul(unzipped);
  const binding = max(stripe(seamHeight,.008),stripe(seamHeight.add(.021),.0028));
  const zipEdge = stripe(x.sub(.008),.0018).mul(breast);
  const breastplate = mix(body,body.mul(.37).add(ink.mul(.88)),stormFlap);
  const chest = mix(breastplate,white,max(zipEdge.mul(.48),binding.mul(unzipped)));

  // Cut the race numbers from individual strokes in cloth coordinates.
  const v = mix(y.sub(1.33),y.sub(1.406).mul(1.86),front);
  const outward = a.x.mul(p.team.w.mul(-2).add(1));
  const u = mix(outward,outward.negate().sub(.081).mul(1.86),front);
  const q = vec2(u.sub(v.mul(.174)),v).toVar();
  const stroke = (x1,y1,x2,y2) => {
    const rel = q.sub(vec2(x1,y1));
    const d = vec2(x2-x1,y2-y1);
    const k = clamp(dot(d,rel).div(dot(d,d)),0,1);
    const dist = rel.sub(d.mul(k)).abs();
    return max(dist.x,dist.y);
  };
  const bar = (x,y) => stroke(x-.023,y,x+.023,y);
  const right = (x,lo,hi) => stroke(x+.023,lo,x+.023,hi);
  const left = (x,lo,hi) => stroke(x-.023,lo,x-.023,hi);
  const l = -.042, r=.042;
  const seven = min(bar(l,.06),stroke(l+.023,.053,l-.017,-.06));
  const four = min(min(right(l,-.06,.06),left(l,-.009,.06)),bar(l,-.009));
  const bowls = min(min(bar(r,.06),bar(r,0)),bar(r,-.06));
  const three = min(bowls,right(r,-.06,.06));
  const six = min(bowls,min(left(r,-.06,.06),right(r,-.06,0)));
  const number=TSL.Fn(()=>{
  const shape = mix(min(seven,three),min(four,six),p.team.w).toVar();
  TSL.If(p.enamel.w.greaterThan(.5),()=>{
    const crossbars=min(min(bar(l,.06),bar(l,0)),bar(l,-.06));
    const two=min(crossbars,min(left(l,-.06,0),right(l,0,.06)));
    const eight=min(bowls,min(left(r,-.06,.06),right(r,-.06,.06)));
    const nine=min(crossbars,min(right(l,-.06,.06),left(l,0,.06)));
    const one=min(stroke(r,-.06,r,.06),stroke(r-.022,.037,r,.06));
    const five=min(crossbars,min(right(l,-.06,0),left(l,0,.06)));
    const last=min(min(right(r,-.06,.06),left(r,-.009,.06)),bar(r,-.009));
    shape.assign(TSL.select(p.enamel.w.lessThan(1.5),min(two,eight),
      TSL.select(p.enamel.w.lessThan(2.5),min(nine,one),min(five,last))));
  });
  return shape;
  })();
  const face = max(back,smoothstep(.88,1,front));
  const field = mix(chest,ink,smoothstep(.016,.019,number).oneMinus().mul(face));
  return mix(field,white,smoothstep(.011,.014,number).oneMinus().mul(face));
}

// Helmet coordinates follow the mould rather than the moving head.
// A sloped speed stripe on the pearl lid, a dark crown on Gold and
// separate swept cheek panels on the other three helmets.
function raceLid({TSL,p},q,pearl) {
  const {vec3,abs,min,max,mix,smoothstep,clamp}=TSL;
  const id=i=>max(0,abs(p.enamel.w.sub(i)).oneMinus());
  const blue=id(0).mul(p.team.w), gold=id(1), violet=id(2), mint=id(3);
  const x=abs(q.x), y=q.y, z=q.z;
  const width=clamp(TSL.fwidth(q.y).mul(.49),.00095,.007).toVar();
  const stroke=(v,w)=>smoothstep(width.negate(),width,abs(v).sub(w)).oneMinus();
  const white=vec3(.793,.743,.646), graphite=vec3(.011,.015,.022);
  const colour=mix(pearl,p.enamel.rgb,max(p.team.w,clamp(p.enamel.w,0,1)));
  const base=y.sub(.048).sub(z.mul(.279)).add(x.sub(.072).mul(.283));
  const rise=y.sub(.079).sub(z.mul(.188)).add(q.x.mul(.227));
  const angle=mix(base,rise,violet);
  const block=stroke(angle,.019).mul(violet.oneMinus());
  const hatch=stroke(angle.add(.027),.0026);
  const crest=mix(colour,graphite,clamp(smoothstep(.075,.081,y).mul(gold)
    .add(smoothstep(-.005,.003,angle).oneMinus().mul(mint)),0,1));
  const flare=mix(crest,p.team.rgb,max(block,stroke(angle.sub(.007),.012).mul(violet)));
  const dark=mix(flare,graphite,stroke(angle.sub(.024),.0031));
  const seal=stroke(y.add(.097).add(z.mul(.207)),.0061).mul(smoothstep(.061,.093,x));
  const flash=max(hatch,max(seal,stroke(y.sub(.039).add(z.mul(.372)),.017).mul(blue)));
  return mix(dark,white,flash);
}

export function surface(ctx) {
  const { TSL, p, caster } = ctx;
  if (caster) return {};
  const { vec2,vec3,vec4,attribute,varying,normalize,modelWorldMatrix,mix,texture,max,
    abs,smoothstep,dot,positionWorld,cameraPosition,pow,clamp,atan,length } = TSL;
  const raw = attribute('facet','vec4');
  const tint = attribute('dye','vec4');
  const bind = attribute('cut','vec3');
  const face = normalize(varying(modelWorldMatrix.mul(vec4(raw.xyz,0)).xyz));
  const eye = normalize(cameraPosition.sub(positionWorld));
  const coat = smoothstep(.1,.68,tint.a).oneMinus();
  const glass = smoothstep(.1,.4,abs(tint.a.sub(2))).oneMinus();
  const material = id=>smoothstep(.11,.42,abs(tint.a.sub(id))).oneMinus();
  const pearl = material(8);
  const shell = max(material(1),pearl);
  const team = material(3);
  const suede = material(4), reinforcement = material(5);
  const nylon = material(6), screw = material(7);
  const fabric = max(coat,max(suede.mul(.844),reinforcement));
  const skin = mix(vec3(1),p.team.rgb,team);
  // Pearl, marine, gold, violet and sea-green shells. Keep the
  // contrasting strip and brass trim clear of the team enamel.
  const lacquer = max(p.team.w,clamp(p.enamel.w,0,1)).mul(shell).mul(smoothstep(.519,.717,tint.g));
  const enamel = mix(skin.mul(tint.rgb),p.enamel.rgb,lacquer);
  const finish = mix(enamel,raceLid(ctx,bind,tint.rgb),pearl);
  const dye = mix(finish,suit(ctx,bind,tint.rgb),coat).toVar();
  const ambient = clamp(raw.w,0,1).mul(.89).add(.11).toVar();
  // Cut each jacket from a different area of hide. No two riders
  // carry the same set of scuffs into a close passing shot.
  const off = p.enamel.w.mul(.2167).add(p.team.w.mul(.5431));
  const q = vec2(bind.x.add(bind.z.mul(.63)),bind.y.add(bind.z.mul(.37)))
    .add(vec2(off,off.mul(.3621)));
  // Broad scuffs follow the leather; a finer breakup catches the sun
  // on the outside of the hip, along the elbow and at the cuffs.
  const ripple = texture(p.grain,q.mul(vec2(.214,.029)).add(bind.zx.mul(.078))).xyz.sub(.5);
  const rub = texture(p.grain,q.mul(vec2(.297,1.16)).add(ripple.xy.mul(.005))).xyz.sub(.5);
  const outer = smoothstep(.083,.184,abs(bind.x)).mul(smoothstep(1.322,1.412,bind.y).oneMinus());
  const wear = smoothstep(.249,.433,rub.x.add(ripple.y.mul(.573))).mul(outer).mul(coat);
  const alt = vec2(bind.y.mul(.69).sub(bind.z),bind.x.add(bind.y.mul(.107))).add(off);
  const flank=texture(p.grain,alt.mul(vec2(.197,.083)).add(ripple.xy.mul(.00371))).xyz.sub(.5);
  const pores=texture(p.grain,alt.mul(1.31).add(flank.yz.mul(.0039))).xyz.sub(.5);
  const leather = texture(p.grain,q.mul(2.77)).xyz.sub(.5).mul(.73).add(pores.mul(.417));
  const grain = texture(p.grain,q.mul(.383)).xyz.sub(.5);
  const beads = smoothstep(.154,.344,grain.y.add(leather.x.mul(.46))).mul(p.squall.x);
  // The hard slide disc picks up long, directional gouges. Leather
  // wears across the hips and elbow caps and stays darker in seams.
  const cut = texture(p.grain,q.mul(vec2(1.81,.126)).add(ripple.xy.mul(.018))).xyz.sub(.5);
  const rash = smoothstep(.137,.387,cut.x.add(leather.g.mul(.297)).add(grain.r.mul(.214)));
  const score = rash.mul(nylon.add(reinforcement.mul(.716)).add(wear.mul(.623)));
  const seam = abs(bind.y.sub(1.057).add(bind.z.mul(.081)).add(bind.x.mul(.114)));
  const crush = smoothstep(.027,.146,seam).oneMinus().mul(coat);
  const crinkle = ripple.y.mul(.061).add(cut.z.mul(.023)).add(.003);
  const pinch = abs(seam.add(crinkle).sub(.085));
  const rolled = smoothstep(.002,.011,pinch).oneMinus().mul(crush);
  const folds = hide(TSL,bind,tint.rgb,p.team.rgb,face,eye,flank,rub,pores);
  const saddle = coat.mul(folds.patch);
  const normal = normalize(face.sub(folds.gradient.mul(coat)).add(leather.mul(.192)
    .add(grain.mul(.071)).add(rub.mul(.075)).mul(fabric))
    .add(cut.mul(nylon.mul(.211).add(score.mul(.145))))
    .add(vec3(.014,.189,-.051).mul(rolled))
    .add(grain.mul(beads.mul(.136)).mul(max(shell,glass)))).toVar();
  const rim = pow(clamp(dot(normal,eye),0,1).oneMinus(),3.3);
  const light = max(0,dot(normal,p.sun));
  const up = clamp(normal.y.mul(.5).add(.5),0,1);
  const sky = mix(vec3(.197,.151,.146),vec3(.596,.694,.901),up);
  const beam = vec3(2.187,1.043,.436);
  const sun = sunlight(ctx,.032);
  const gloss = max(screw,max(shell,glass));
  const half = normalize(p.sun.add(eye));
  const highlight = pow(max(0,dot(normal,half)),gloss.mul(108).add(28)).mul(gloss.mul(.64).add(.149)).mul(fabric.mul(.59).oneMinus());
  const flex = texture(p.grain,q.mul(.137)).b.sub(.5);
  const grainTone = leather.g.mul(.36).add(flex.mul(.17)).add(rub.b.mul(.11)).mul(fabric).add(1);
  const armour=coat.mul(folds.mount);
  const backing=mix(mix(dye,folds.tone,saddle),folds.armour,armour);
  const dyed = backing.mul(grainTone).mul(rolled.mul(.173).oneMinus())
    .mul(folds.shadow.mul(coat).oneMinus())
    .add(vec3(.077,.065,.054).mul(wear)).add(vec3(.115,.083,.063).mul(score));
  const body = dyed.mul(sky.mul(ambient).add(beam.mul(sun).mul(light)));
  const sheen = pow(max(.001,dot(normal,half)),18).mul(coat).mul(.131).mul(sun);
  const soft = pow(clamp(normal.y.mul(.5).add(.5),.001,1),3).mul(.076).mul(coat);
  const spec = beam.mul(highlight).mul(sun);
  const flare = sky.mul(rim).mul(gloss.mul(.33).add(.126));
  const ray = normal.mul(dot(normal,eye).mul(2)).sub(eye);
  const u = clamp(atan(ray.x,ray.z.negate()).mul(.298).add(.54),.001,.999);
  const v = clamp(atan(ray.y,max(.0001,length(ray.xz))).mul(-.529).add(.575),.001,.998);
  const mirror = canopy(ctx,ray,texture(p.panorama,vec2(u,v)).rgb.mul(mix(vec3(.335,.537,.659),vec3(.932,.779,.653),up)));
  const rain = p.squall.x.mul(coat).mul(rim.mul(.268).add(.061)).mul(up.mul(.753).add(.247));
  const grazing = pow(clamp(dot(normal,eye),0,1).oneMinus(),2.1);
  const polish = grazing.mul(.23).add(.027).mul(coat).mul(wear.mul(.6).oneMinus());
  const leatherSheen = mirror.mul(soft.add(sheen).add(rain).add(polish).mul(ambient));
  // A dark face shield reflects the sky at a grazing angle and
  // picks up the warm road below the horizon. Keep the horizon in
  // the reflected direction as the rider turns to look back.
  const incidence = dot(ray,p.crown.xyz).toVar();
  const skyline = smoothstep(-.183,.016,incidence);
  // Intersect the reflected sight line with the local road. Keep
  // distant paint soft at the grazing angles of the curved shield.
  const height = dot(positionWorld,p.crown.xyz).add(p.crown.w);
  const travel = clamp(height.div(max(.071,incidence.negate())),0,14).toVar();
  const point = positionWorld.add(ray.mul(travel)).toVar();
  const d = abs(point.x.sub(p.edge.x).add(point.z.add(p.edge.y).mul(p.edge.z))).toVar();
  const twin = p.edge.w;
  const dash = abs(TSL.fract(point.z.mul(-.1).add(.35)).sub(.5));
  const line = smoothstep(.027,.105,abs(d.sub(twin.mul(.112)))).oneMinus()
    .mul(max(twin,smoothstep(.16,.231,dash).oneMinus()));
  const kerb = smoothstep(.036,.104,abs(d.sub(3.928))).oneMinus();
  const roadPaint = vec3(.226,.087,.018).mul(line).add(vec3(.181,.164,.147).mul(kerb));
  const grit = texture(p.grain,point.xz.mul(.067)).g.mul(.247).add(.844);
  const roadLight = mix(vec3(.017,.019,.032),vec3(.083,.044,.021),smoothstep(-.91,-.151,incidence));
  const slope = mix(roadLight,vec3(.038,.053,.082),p.squall.x);
  const angle = pow(max(.001,dot(eye,normal)),2.2);
  // At the edge of the curved shield the thin coating shifts towards
  // blue. The central tint differs across the field of five riders.
  const grade=clamp(bind.y.mul(2.47).add(.44).add(angle.mul(.49)),0,1);
  const warm=mix(vec3(.989,.473,.154),vec3(.47,.759,1),p.team.w.mul(.81));
  const tintLayer=mix(vec3(.318,.392,.537),warm,grade);
  const film = mix(vec3(.149,.361,.637),tintLayer,angle.mul(.679).add(.314));
  const floorLight = slope.add(roadPaint.mul(smoothstep(2.26,6.17,travel).oneMinus())).mul(grit)
    .add(mirror.mul(film).mul(grazing.mul(.613).add(.059)));
  // A wide view reflected off the helmet brings actual moving riders,
  // trees, barrier and traffic onto the face shield. Reproject from
  // this point on the bulb of the shield. Ground rays converge at the
  // seal, sky rays beyond the verge.
  const delta=positionWorld.sub(p.helmetEye.xyz);
  const path=mix(clamp(travel,1.74,13),8.57,smoothstep(-.258,.13,incidence));
  const axis=normalize(ray.mul(path).add(delta));
  const z=dot(axis,p.helmetAxis);
  const across=axis.z.mul(p.helmetAxis.x).sub(axis.x.mul(p.helmetAxis.z));
  const uv=vec2(across.mul(9/16),axis.y.negate()).mul(.350104).div(max(.002,z)).toVar();
  const edge=max(abs(uv.x),abs(uv.y));
  const st=uv.add(.5);
  const sample=texture(p.courseView,st).rgb.mul(.574)
    .add(texture(p.courseView,st.add(vec2(.0014,.0027))).rgb.mul(.213))
    .add(texture(p.courseView,st.sub(vec2(.0014,.0027))).rgb.mul(.213));
  const use=smoothstep(.349,.498,edge).oneMinus().mul(smoothstep(.129,.363,z))
    .mul(smoothstep(3.191,8.689,length(delta)).oneMinus()).mul(p.helmetEye.w);
  const shade=mix(floorLight,mirror.mul(film),skyline);
  const live=sample.mul(film.mul(.79).add(.207)).mul(1.041);
  const image=mix(shade,live,use.mul(.897));
  // An amber film deepens towards the brow and catches a cool second
  // image around the flexible rubber seal.
  const brow=smoothstep(.012,.059,bind.y);
  const gasket=abs(bind.y.sub(.021).sub(bind.z.mul(.094)));
  const rimLight=smoothstep(.001,.003,gasket).oneMinus();
  const visor = image.mul(brow.mul(.567).oneMinus()).add(mirror.mul(rim).mul(.378))
    .add(vec3(.049,.131,.188).mul(rimLight)).mul(ambient.mul(.711).add(.289));
  const nap = saddle.mul(.753).add(wear.mul(.168)).oneMinus();
  const coatColour = mix(body.add(leatherSheen.mul(nap)),mirror,
    shell.mul(.118).add(screw.mul(.517)).add(armour.mul(.084)));
  const coated = mix(coatColour,visor,glass);
  const street = lowBeams(ctx,normal,eye,dye,gloss.mul(.718).add(.114));
  const hdr = coated.add(spec.mul(nap)).add(flare.mul(nap).add(street).mul(ambient)).toVar();
  const peak = max(max(hdr.r,hdr.g),hdr.b);
  const headroom = max(0,peak.sub(.713)).mul(.693).add(1);
  const out=air(ctx,hdr.div(headroom));
  const replay = smoothstep(0,.006,p.echo);
  const halo = vec3(.103,.678,.921).mul(rim.mul(.824).add(.262));
  const trace = out.output.rgb.mul(vec3(.681,1.131,1.269)).add(halo);
  return {output:vec4(mix(out.output.rgb,trace,replay),mix(TSL.select(p.motion.greaterThan(0),out.output.a.oneMinus().mul(p.motion).oneMinus(),0),p.echo,replay))};
}
