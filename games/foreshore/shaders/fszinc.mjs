import { air, random } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';
import { lamps, lowBeams } from './fslamps.mjs';

export const name = 'fszinc';
export const params = { ...lighting, ...lamps, grain:random };

// Galvanized guardrail. The longitudinal coordinate follows the veil of
// salt and grit at wheel height, independent of pitch and crossfall.
export function surface(ctx) {
  const { TSL,p,caster }=ctx;
  if (caster) return {};
  const { vec2,vec3,attribute,texture,positionWorld,cameraPosition,dot,
    normalize,abs,max,select,pow,smoothstep,mix,clamp }=TSL;
  const alloy=attribute('alloy','vec4');
  const normal=attribute('webNormal','vec3');
  const section=attribute('section','vec2');
  const station=section.x, level=section.y;
  const zone=i=>smoothstep(.06,.68,abs(alloy.a.sub(i))).oneMinus();
  const web=zone(0), channel=zone(1), bolt=zone(2), lap=zone(3), spacer=zone(4), lens=zone(5);
  const wave=web.add(lap);
  const eye=normalize(cameraPosition.sub(positionWorld));
  const face=select(dot(normal,eye).lessThan(0),normal.negate(),normal);
  const field=uv=>texture(p.grain,uv.div(256)).sub(.5).toVar();

  // Zinc spangles, sheltered dirt, broken tide marks and darker scuffs
  // are sampled at different scales. Neither road section nor post is
  // a texture origin. Streaks bridge the galvanized lap joints.
  const stretch=field(vec2(station.mul(.087),level.mul(1.19)));
  const spray=field(section.mul(vec2(.491,4.87)).add(stretch.rg.mul(.834)));
  const rust=field(vec2(station.mul(16.87).add(level.mul(1.29)),level.mul(6.18).sub(station.mul(3.53)))
    .add(stretch.ba.mul(2.87)).add(spray.gb.mul(.918)));
  const crystal=field(vec2(station.mul(144.79).add(level.mul(56.41)),level.mul(95.31).sub(station.mul(26.2)))
    .add(rust.zy.mul(.893)));
  const scour=field(vec2(station.mul(1.82),level.mul(57.12).add(station.mul(.0441))).add(spray.rg.mul(.739)));
  const sand=field(section.mul(vec2(14.1,143.71)).add(rust.zw.mul(.514)));
  const rough=crystal.r.mul(.314).add(crystal.b.mul(.376)).add(sand.a.mul(.175)).add(scour.r.mul(.179));
  const lead=spray.r.add(stretch.a.mul(.932)).add(rust.g.mul(.523));
  const gouge=smoothstep(.111,.436,scour.a.add(sand.g.mul(.85)))
    .mul(smoothstep(-.034,.371,spray.g.add(stretch.r.mul(.666))));
  const line=level.add(scour.b.mul(.016)).add(spray.g.mul(.031)).add(stretch.a.mul(.063));
  const rub=smoothstep(.002,.017,abs(line.sub(.639))).oneMinus()
    .mul(smoothstep(.013,.414,rust.r.mul(.362).add(spray.a).add(stretch.b)));
  const scrape=clamp(gouge.add(rub.mul(.906)),0,.958).mul(wave);
  const shelf=level.add(lead.mul(.062)).add(crystal.g.mul(.016)).add(scour.z.mul(.014));
  const salt=smoothstep(.416,.526,shelf).oneMinus().mul(wave);
  const scale=smoothstep(.391,.461,shelf).mul(smoothstep(.431,.493,shelf).oneMinus())
    .mul(smoothstep(-.136,.189,lead.add(rust.b.mul(.813)))).mul(wave);
  const flow=smoothstep(.263,.679,lead.add(rust.r.mul(.927)));
  const mud=smoothstep(.051,.387,level.add(rough.mul(.115))).oneMinus().mul(channel);
  const streak=clamp(flow.mul(.574).add(lap.mul(.167)).add(salt.mul(.743)).add(mud),0,.957);
  const under=vec3(.072,.032,.018).mul(rough.mul(1.14).add(1));
  const raw=alloy.rgb.mul(rough.add(1)).mul(spray.g.mul(.362).add(stretch.r.mul(.26)).add(1));
  const dull=mix(raw,under,streak).add(vec3(.399,.446,.465).mul(scale));
  const steel=mix(dull,vec3(.009,.011,.017),scrape);

  // Reflect the warm sky off the upper fold. The return flange picks up
  // bounce from the road and passing lights glint on the polished bolts.
  const fleck=vec3(crystal.g,crystal.a,sand.r).mul(.071).add(vec3(0,scour.r,rust.g).mul(.029));
  const N=normalize(face.add(fleck));
  const grazing=max(0,dot(N,eye));
  const reflected=N.mul(grazing.mul(2)).sub(eye);
  const top=clamp(N.y.mul(.51).add(.49),0,1);
  const sky=mix(vec3(.072,.049,.056),vec3(.423,.368,.419),top);
  const hot=pow(max(0,dot(p.sun,reflected)),7);
  const tint=mix(vec3(.144,.117,.179),vec3(.646,.278,.079),hot);
  const horizon=mix(vec3(.026,.021,.036),tint,smoothstep(-.32,.19,reflected.y));
  const shine=clamp(bolt.mul(.68).add(lap.mul(.47)).add(web.mul(.492))
    .add(channel.mul(.259)).add(lens.mul(.771)).add(rough.mul(.238)),.031,.965)
    .mul(streak.mul(.861).oneMinus()).mul(scrape.mul(.921).oneMinus());
  const flash=pow(max(0,dot(N,normalize(p.sun.add(eye)))),shine.mul(174).add(21));
  const beam=vec3(2.07,.947,.362).mul(sunlight(ctx,.113));
  const illum=sky.add(beam.mul(max(0,dot(N,p.sun))));
  const environment=horizon.mul(shine).add(beam.mul(flash).mul(shine.mul(1.24)));
  const emission=alloy.rgb.mul(lens).mul(1.41);
  const flat=steel.mul(illum).add(environment.mul(spacer.oneMinus())).add(emission);
  return air(ctx,flat,lowBeams(ctx,N,eye,steel,shine));
}
