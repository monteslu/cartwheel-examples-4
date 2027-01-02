import { image, random, air, canopy } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';
import { lamps, lowBeams } from './fslamps.mjs';

export const name = 'fsboard';
export const params = {
  ...lighting, ...lamps, grain:random, panorama:image, front:'vec4', rear:'vec4', pressure:'vec4', echo:'float', motion:'float',
};

// The same clipped shadow from the rider reaches the deck and wheels.
// The tread is in wheel space. Grip and veneer follow the board instead.
export function surface(ctx) {
  const { TSL, p, caster } = ctx;
  if (caster) return {};
  const { vec2, vec3, vec4, attribute, varying, positionGeometry, positionWorld, cameraPosition,
    modelWorldMatrix, texture, smoothstep, clamp, abs, pow, min, max, mix, dot, normalize,
    length, atan, sign, sin } = TSL;
  const panel = attribute('panel','vec4');
  const rim = attribute('rim','vec3');
  const q = varying(positionGeometry);
  const eye = normalize(cameraPosition.sub(positionWorld));
  const face = normalize(varying(modelWorldMatrix.mul(vec4(rim,0)).xyz));
  const kind = id => smoothstep(.04,.3,abs(panel.w.sub(id))).oneMinus();
  const veneer = kind(0), grip = kind(1), tyre = kind(2);
  const metal = kind(3).add(kind(5)), chrome = kind(5);
  const sideWall = kind(6), print = kind(7);
  const grain = st => texture(p.grain,st.div(256)).rgb.sub(.5);
  const uv = vec2(q.x.add(q.y.mul(.39)),q.z.add(q.y.mul(.69)));
  const fine = grain(uv.mul(685));
  const cut = grain(uv.mul(337));
  const salt = grain(uv.mul(63));
  const palm = grain(uv.mul(19));
  const wood = grain(vec2(q.x.mul(68).add(salt.g.mul(.17)),q.y.mul(909).add(q.z.mul(8))));
  const grit = clamp(fine.x.mul(.52).add(cut.y.mul(.41)).add(salt.r.mul(.11)).add(.62),.15,1.2);
  const flake = smoothstep(.69,.917,grit);
  const edge = smoothstep(.355,.439,abs(q.z));
  const scuff = smoothstep(.08,.49,salt.b.add(palm.x.mul(.45))).mul(edge).mul(grip);
  const flecks = vec3(.091,.077,.063).mul(flake).mul(grip);
  const colour = mix(panel.rgb,vec3(.29,.175,.075),scuff.mul(.44));
  // The shoulders stay bright longer than the cylindrical contact patch.
  const band = smoothstep(.014,.029,abs(q.x));
  const run = length(q.yz);
  const ring = sin(run.mul(1771)).mul(.032).add(.937);
  const dust = max(0,palm.x.mul(.38).add(cut.z.mul(.27)).add(.58)).mul(tyre).mul(band.oneMinus());
  // The rolling edge picks up grey asphalt while a cleaner annulus
  // keeps its translucent colour. The thin pale tooling mark breaks
  // up where the urethane has rubbed through at the outside lip.
  const rub = grain(vec2(q.y.mul(266),q.z.mul(331)).add(q.x.mul(51)));
  const rimWear = smoothstep(.039,.047,run.add(rub.r.mul(.004))).mul(sideWall);
  const dustTone = vec3(.139,.121,.096).mul(rub.g.mul(.52).add(1));
  const urethane = mix(colour,dustTone,max(dust,rimWear.mul(.567)));
  const faceSeal = smoothstep(.024,.029,q.x.abs()).mul(sideWall);
  const tool = smoothstep(.00038,.0019,abs(run.sub(.0374))).oneMinus();
  const hub = smoothstep(.020,.026,run).oneMinus();
  const side = mix(urethane,vec3(.031,.024,.021),hub.mul(sideWall).mul(.62));
  const tread = mix(side,vec3(.651,.564,.452),tool.mul(faceSeal).mul(rub.x.mul(.31).add(.43)));
  const printing = mix(tread,vec3(.837,.691,.486),print.mul(.52));
  const tint = printing.mul(wood.y.mul(.43).mul(veneer).add(1))
    .mul(fine.z.mul(.301).mul(grip).add(1)).mul(mix(1,ring,metal.add(sideWall))).add(flecks);
  const straight = face.mul(sign(dot(face,eye)));
  const n = normalize(straight.add(fine.mul(grip.mul(.427).add(tyre.mul(.081)).add(.029))));
  const half = normalize(p.sun.add(eye));
  const glare = pow(max(.001,dot(n,half)),metal.mul(91).add(37));
  const fresnel = pow(clamp(dot(n,eye),0,1).oneMinus(),3);
  const ray = n.mul(dot(n,eye).mul(2)).sub(eye);
  const u = clamp(atan(ray.x,ray.z.negate()).mul(.298).add(.54),.001,.999);
  const v = clamp(atan(ray.y,max(.0001,length(ray.xz))).mul(-.529).add(.575),.001,.998);
  const reflected = canopy(ctx,ray,texture(p.panorama,vec2(u,v)).rgb);
  const shadow = sunlight(ctx,.021);
  const sun = vec3(2.34,1.16,.541).mul(shadow);
  const sky = mix(vec3(.193,.176,.159),vec3(.603,.721,.918),n.y.mul(.5).add(.5));
  const shine = metal.mul(.739).add(sideWall.mul(.191)).add(.09);
  const lit = tint.mul(sky.add(sun.mul(max(0,dot(n,p.sun))))).add(sun.mul(shine).mul(glare));
  const reflection = chrome.mul(.34).add(metal.mul(.18)).add(sideWall.mul(.042))
    .add(fresnel.mul(.088)).add(.018);
  // These are the actual ankle and toe locations from each pose. As
  // the heel comes up the contact shade shrinks towards the toe.
  const sole = (ends,heel,toe) => {
    const delta = ends.zw.sub(ends.xy);
    const rel = q.xz.sub(ends.xy);
    const f = clamp(dot(delta,rel).div(max(.0001,dot(delta,delta))),0,1);
    const h = max(0,mix(heel,toe,f));
    const width = h.mul(.174).add(.051);
    const distance = length(rel.sub(delta.mul(f)));
    return smoothstep(width.mul(.57),width.add(.047),distance).oneMinus()
      .mul(smoothstep(.001,.175,h).oneMinus());
  };
  const shoe = max(sole(p.front,p.pressure.x,p.pressure.y),sole(p.rear,p.pressure.z,p.pressure.w));
  const contact = shoe.mul(grip).mul(.858).oneMinus();
  const street = lowBeams(ctx,n,eye,tint,shine);
  const surface = air(ctx,mix(lit,reflected,reflection).add(street).mul(contact)).output;
  const replay = smoothstep(0,.006,p.echo);
  const trace = surface.rgb.mul(vec3(.649,1.043,1.161)).add(vec3(.01,.192,.266));
  return {output:vec4(mix(surface.rgb,trace,replay),mix(TSL.select(p.motion.greaterThan(0),surface.a.oneMinus().mul(p.motion).oneMinus(),0),p.echo,replay))};
}
