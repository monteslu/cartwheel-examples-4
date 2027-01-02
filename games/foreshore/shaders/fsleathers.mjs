import { air, random, image, canopy } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';
import { lamps, lowBeams } from './fslamps.mjs';
export const name = 'fsleathers';
export const params = { ...lighting, ...lamps, grain: random, panorama: image, team: 'vec4', enamel:'vec4', echo:'float', motion:'float' };

// Seams, piping and numbers use the leather's bind coordinates, so the
// pieces stay sewn when elbows fold or a glove drops to the pavement.
function suit({ TSL, p }, a, tailoring) {
  const { vec2, vec3, abs, dot, clamp, mix, min, max, smoothstep } = TSL;
  const ink = vec3(.014,.019,.03);
  const red = p.team.rgb;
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
  const bicep = length.add(a.z.mul(.291)).sub(.167).toVar();
  const racingStripe = stripe(bicep,.014).mul(arm);
  const elbow = smoothstep(-.038,-.029,bicep).oneMinus().mul(arm);
  const seam = max(stripe(bicep.add(.027),.004), stripePair(bicep.sub(.024)));
  const cuff = stripePair(length.sub(.469).add(a.z.mul(.272)));
  const armFlash = max(seam,cuff).mul(arm);
  const yoke = smoothstep(.004,.014,shoulder).mul(smoothstep(.203,.271,x).oneMinus());
  const yokePiping = stripe(shoulder,.004).mul(smoothstep(.184,.311,x).oneMinus());
  const dart = stripePair(x.sub(.103).add(y.sub(1.127).mul(.36))).mul(back);
  const high = max(max(shoulderCap,elbow),max(racingStripe,jacketMask));
  const main = mix(ink,red,high);
  const cap = mix(main,red.mul(.418),yoke);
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
  // The thigh armour is inset into the leather. Its double stitching
  // runs down the outside of each leg, clear of the flexible knee.
  const pad = x.sub(.143).sub(y.sub(.733).mul(.147)).add(a.z.mul(.22));
  const thigh = smoothstep(.504,.637,y).mul(smoothstep(.814,.919,y).oneMinus());
  const reinforcement = smoothstep(.012,.022,pad).mul(thigh);
  const welt = stripe(pad.add(.004),.006).mul(thigh);
  const knee = smoothstep(.381,.53,y).mul(smoothstep(.536,.619,y).oneMinus());
  const calf = stripePair(x.sub(.141).add(a.z.mul(.21))).mul(smoothstep(.302,.418,y).oneMinus());
  const leather = waist.add(vec3(.016,.019,.023).mul(arm.oneMinus()));
  const leg = mix(leather,ink.add(.026),max(reinforcement,knee));
  const lower = mix(leg,red,max(welt,calf.mul(.412)));
  const waistSeam = y.sub(1.109).add(a.z.mul(.139)).add(x.mul(.12));
  const beltLip = stripePair(waistSeam).mul(arm.oneMinus());
  const join = smoothstep(.126,.148,belt);
  const sideGusset = tailoring.z.mul(back).mul(arm.oneMinus());
  const rib = TSL.sin(y.mul(387).add(a.z.mul(63))).mul(.011).add(.024).mul(sideGusset);
  const waistPanel = mix(lower,ink.add(rib),sideGusset.mul(.759));
  const hip=smoothstep(.773,.889,y).mul(smoothstep(.946,1.084,y).oneMinus()).mul(back);
  const crescent=x.sub(.14).add(y.sub(.818).mul(.281)).add(a.z.mul(.147));
  const facing=smoothstep(-.02,.028,crescent).mul(hip);
  const suede=mix(waistPanel,vec3(.041,.036,.041),facing);
  const tape=stripe(crescent.sub(.016),.0068).mul(hip);
  const panel=mix(suede,red.mul(.623),tape);
  const body = mix(mix(panel,sleeves,max(join,arm)),vec3(.083,.079,.075),beltLip);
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
  const shell = smoothstep(.1,.4,abs(tint.a.sub(1))).oneMinus();
  const team = smoothstep(.1,.4,abs(tint.a.sub(3))).oneMinus();
  const suede = smoothstep(3.52,3.81,tint.a);
  const fabric = max(coat,suede.mul(.844));
  const skin = mix(vec3(1),p.team.rgb,team);
  // Pearl, marine, gold, violet and sea-green shells. Keep the
  // contrasting strip and brass trim clear of the team enamel.
  const lacquer = max(p.team.w,clamp(p.enamel.w,0,1)).mul(shell).mul(smoothstep(.519,.717,tint.g));
  const enamel = mix(skin.mul(tint.rgb),p.enamel.rgb,lacquer);
  const dye = mix(enamel,suit(ctx,bind,tint.rgb),coat).toVar();
  const ambient = clamp(raw.w,0,1).mul(.89).add(.11).toVar();
  const q = vec2(bind.x.add(bind.z.mul(.63)),bind.y.add(bind.z.mul(.37)));
  const leather = texture(p.grain,q.mul(2.77)).xyz.sub(.5);
  const grain = texture(p.grain,q.mul(.383)).xyz.sub(.5);
  const beads = smoothstep(.154,.344,grain.y.add(leather.x.mul(.46))).mul(p.squall.x);
  const normal = normalize(face.add(leather.mul(.135).add(grain.mul(.059)).mul(fabric))
    .add(grain.mul(beads.mul(.136)).mul(max(shell,glass)))).toVar();
  const rim = pow(clamp(dot(normal,eye),0,1).oneMinus(),3.3);
  const light = max(0,dot(normal,p.sun));
  const up = clamp(normal.y.mul(.5).add(.5),0,1);
  const sky = mix(vec3(.197,.151,.146),vec3(.596,.694,.901),up);
  const beam = vec3(2.187,1.043,.436);
  const sun = sunlight(ctx,.032);
  const gloss = max(shell,glass);
  const half = normalize(p.sun.add(eye));
  const highlight = pow(max(0,dot(normal,half)),gloss.mul(108).add(28)).mul(gloss.mul(.64).add(.149)).mul(fabric.mul(.59).oneMinus());
  const flex = texture(p.grain,q.mul(.137)).b.sub(.5);
  const grainTone = leather.g.mul(.196).add(flex.mul(.095)).mul(fabric).add(1);
  const body = dye.mul(grainTone).mul(sky.mul(ambient).add(beam.mul(sun).mul(light)));
  const sheen = pow(max(.001,dot(normal,half)),18).mul(coat).mul(.131).mul(sun);
  const soft = pow(clamp(normal.y.mul(.5).add(.5),.001,1),3).mul(.076).mul(coat);
  const spec = beam.mul(highlight).mul(sun);
  const flare = sky.mul(rim).mul(gloss.mul(.33).add(.126));
  const ray = normal.mul(dot(normal,eye).mul(2)).sub(eye);
  const u = clamp(atan(ray.x,ray.z.negate()).mul(.298).add(.54),.001,.999);
  const v = clamp(atan(ray.y,max(.0001,length(ray.xz))).mul(-.529).add(.575),.001,.998);
  const mirror = canopy(ctx,ray,texture(p.panorama,vec2(u,v)).rgb.mul(mix(vec3(.335,.537,.659),vec3(.932,.779,.653),up)));
  const rain = p.squall.x.mul(coat).mul(rim.mul(.268).add(.061)).mul(up.mul(.753).add(.247));
  const leatherSheen = mirror.mul(soft.add(sheen).add(rain).mul(ambient));
  // A dark face shield reflects the sky at a grazing angle and
  // picks up the warm road below the horizon. Keep the horizon in
  // the reflected direction as the rider turns to look back.
  const skyline = smoothstep(-.083,.014,ray.y.add(normal.x.mul(.031))).toVar();
  const asphalt = mix(vec3(.061,.046,.041),vec3(.039,.049,.064),p.squall.x);
  const floorLight = asphalt.mul(up.mul(.84).add(.563)).add(mirror.mul(.117));
  const visor = mix(floorLight,mirror.mul(vec3(.379,.517,.632)),skyline)
    .add(mirror.mul(rim).mul(.417)).mul(ambient.mul(.711).add(.289));
  const coatColour = mix(body.add(leatherSheen),mirror,shell.mul(.094));
  const coated = mix(coatColour,visor,glass);
  const street = lowBeams(ctx,normal,eye,dye,gloss.mul(.718).add(.114));
  const hdr = coated.add(spec).add(flare.add(street).mul(ambient)).toVar();
  const peak = max(max(hdr.r,hdr.g),hdr.b);
  const headroom = max(0,peak.sub(.713)).mul(.693).add(1);
  const out=air(ctx,hdr.div(headroom));
  const replay = smoothstep(0,.006,p.echo);
  const halo = vec3(.103,.678,.921).mul(rim.mul(.824).add(.262));
  const trace = out.output.rgb.mul(vec3(.681,1.131,1.269)).add(halo);
  return {output:vec4(mix(out.output.rgb,trace,replay),mix(p.motion,p.echo,replay))};
}
