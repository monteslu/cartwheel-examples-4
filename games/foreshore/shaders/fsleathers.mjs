import { air, random, image } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';
export const name = 'fsleathers';
export const params = { ...lighting, grain: random, panorama: image, team: 'vec4' };

// Seams, piping and numbers use the leather's bind coordinates, so the
// pieces stay sewn when elbows fold or a glove drops to the pavement.
function suit({ TSL, p }, a) {
  const { vec2, vec3, abs, dot, clamp, mix, min, max, smoothstep } = TSL;
  const ink = vec3(.022,.026,.043);
  const red = p.team.rgb;
  const white = vec3(.954,.889,.73);
  const x = abs(a.x), y = a.y;
  const stripe = (d, w) => smoothstep(w-.0015,w+.0015,abs(d)).oneMinus();
  const line = y.add(x.mul(.443)).sub(1.125);
  const jacket = smoothstep(-.003,.003,line).mul(smoothstep(.164,.173,x).oneMinus());
  const seam = y.add(x.mul(.614)).sub(1.508);
  const trim = stripe(line.add(.028),.006).add(stripe(seam,.007));
  const side = stripe(x.add(y.mul(.049)).sub(.195),.004);
  const shoulder = smoothstep(1.412,1.471,y).mul(smoothstep(.088,.159,x));
  const sleeve = y.sub(x.mul(.48)).sub(1.159);
  const arm = smoothstep(.195,.29,x);
  const band = stripe(sleeve,.054).mul(arm);
  const sleeveEdge = stripe(sleeve.add(.067),.006).mul(arm);
  const piping = clamp(trim.add(sleeveEdge).add(side.mul(jacket)),0,1);
  const team = mix(ink,red,max(max(shoulder,band),jacket));
  const paint = mix(team,white,piping);
  const shoes = smoothstep(.121,.127,y).oneMinus();
  const sole = smoothstep(.024,.032,y).oneMinus();
  const stripeHeel = stripe(y.sub(.056),.006);
  const foot = mix(ink,mix(white,red,stripeHeel),max(sole,stripeHeel));
  const outer = x.sub(.169).sub(y.sub(.7).mul(.064));
  const leg = stripe(outer,.012).mul(smoothstep(.48,.686,y)).mul(smoothstep(.95,.99,y).oneMinus());
  // A separate stretch panel creases beneath the belt. The leather
  // around the hips and shins is doubled over and topstitched.
  const seat = y.add(x.mul(.342)).sub(.937);
  const backPanel = smoothstep(-.087,-.027,a.z).oneMinus();
  const fold = smoothstep(.003,.018,seat).mul(smoothstep(.116,.137,seat).oneMinus())
    .mul(backPanel);
  const rib = TSL.sin(seat.mul(560)).mul(.006).add(.022).mul(fold);
  const padded = vec3(.032,.041,.057).add(rib);
  const lip = stripe(seat,.005).add(stripe(seat.add(.011),.0015)).mul(backPanel);
  const belt = stripe(y.add(x.mul(.182)).sub(1.017),.011);
  const strip = max(leg,lip.mul(.611));
  const lower = mix(mix(padded,red,strip),foot,shoes);
  const leathers = mix(lower,paint,smoothstep(1.009,1.038,y));
  const body = mix(leathers,red.mul(.842),belt);

  // Slanted racing numbers 73 and 46 cut from individual strokes.
  const v = y.sub(1.33);
  const q = vec2(a.x.sub(v.mul(.174)),v).toVar();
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
  const number = mix(min(seven,three),min(four,six),p.team.w);
  const back = smoothstep(-.068,-.031,a.z).oneMinus();
  const field = mix(body,ink,smoothstep(.016,.019,number).oneMinus().mul(back));
  return mix(field,white,smoothstep(.011,.014,number).oneMinus().mul(back));
}

export function surface(ctx) {
  const { TSL, p, caster } = ctx;
  if (caster) return {};
  const { vec2,vec3,vec4,attribute,varying,normalize,modelWorldMatrix,mix,texture,max,
    abs,smoothstep,dot,positionWorld,cameraPosition,pow,clamp,atan,length } = TSL;
  const raw = attribute('facet','vec3');
  const tint = attribute('dye','vec4');
  const bind = attribute('cut','vec3');
  const face = normalize(varying(modelWorldMatrix.mul(vec4(raw,0)).xyz));
  const eye = normalize(cameraPosition.sub(positionWorld));
  const coat = smoothstep(.1,.68,tint.a).oneMinus();
  const glass = smoothstep(.1,.4,abs(tint.a.sub(2))).oneMinus();
  const shell = smoothstep(.1,.4,abs(tint.a.sub(1))).oneMinus();
  const team = smoothstep(.1,.4,abs(tint.a.sub(3))).oneMinus();
  const skin = mix(vec3(1),p.team.rgb,team);
  const dye = mix(skin,suit(ctx,bind),coat).mul(tint.rgb).toVar();
  const q = vec2(bind.x.add(bind.z.mul(.63)),bind.y.add(bind.z.mul(.37)));
  const leather = texture(p.grain,q.mul(2.77)).xyz.sub(.5);
  const grain = texture(p.grain,q.mul(.383)).xyz.sub(.5);
  const normal = normalize(face.add(leather.mul(.135).add(grain.mul(.059)).mul(coat))).toVar();
  const rim = pow(clamp(dot(normal,eye),0,1).oneMinus(),3.3);
  const light = max(0,dot(normal,p.sun));
  const up = clamp(normal.y.mul(.5).add(.5),0,1);
  const sky = mix(vec3(.197,.151,.146),vec3(.596,.694,.901),up);
  const beam = vec3(2.187,1.043,.436);
  const sun = sunlight(ctx,.044);
  const gloss = max(shell,glass);
  const half = normalize(p.sun.add(eye));
  const highlight = pow(max(0,dot(normal,half)),gloss.mul(108).add(28)).mul(gloss.mul(.64).add(.149)).mul(coat.mul(.59).oneMinus());
  const body = dye.mul(leather.g.mul(.164).mul(coat).add(1)).mul(sky.add(beam.mul(sun).mul(light)));
  const spec = beam.mul(highlight).mul(sun);
  const flare = sky.mul(rim).mul(gloss.mul(.33).add(.126));
  const ray = normal.mul(dot(normal,eye).mul(2)).sub(eye);
  const u = clamp(atan(ray.x,ray.z.negate()).mul(.298).add(.54),.001,.999);
  const v = clamp(atan(ray.y,max(.0001,length(ray.xz))).mul(-.529).add(.575),.001,.998);
  const mirror = texture(p.panorama,vec2(u,v)).rgb.mul(mix(vec3(.335,.537,.659),vec3(.932,.779,.653),up));
  const coated = mix(body,mirror,glass.mul(.837).add(shell.mul(.104)));
  const out=air(ctx,coated.add(spec).add(flare));
  return {output:vec4(out.output.rgb,p.team.w)};
}
