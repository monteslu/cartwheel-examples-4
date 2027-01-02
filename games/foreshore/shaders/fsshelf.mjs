import { image, random } from './fsair.mjs';

export const name = 'fsshelf';
export const params = { sun:'vec3', grain:random, stone:image, squall:'vec2' };

// Above the waterline, exposed seams and low scrub run along the
// geological strike. There is more salt haze near the foot of the escarpment.
export function surface({ TSL,p,caster }) {
  if(caster)return {};
  const { vec2,vec3,vec4,attribute,normalize,dot,texture,smoothstep,abs,max,mix,
          clamp,pow,positionWorld,cameraPosition,length }=TSL;
  const rock=attribute('marine','vec4');
  const face=normalize(attribute('pierNormal','vec3'));
  const pos=positionWorld;
  const h=pos.y.add(138);
  const field=uv=>texture(p.grain,uv.div(256)).sub(.5).toVar();
  const dust=field(pos.xz.mul(.033));
  const cracks=field(vec2(pos.z.sub(pos.x.mul(.479)),h.mul(.364).add(pos.z.mul(.137))).mul(.29)
    .add(dust.rg.mul(.531)));
  const shelf=field(vec2(pos.z.mul(.167).add(pos.x.mul(.112)),h.sub(pos.z.mul(.083)).mul(.716))
    .add(cracks.bg.mul(.83)));
  const grain=texture(p.stone, vec2(pos.x.add(pos.z.mul(.537)),h.sub(pos.z.mul(.347))).mul(.049)
    .add(dust.rb.mul(.064)));
  const colour=mix(vec3(.114,.096,.093),vec3(.261,.191,.157),rock.g);
  const fracture=clamp(cracks.g.mul(.683).add(shelf.r.mul(.561)).add(grain.r.mul(1.368)).add(.691),.231,1.51);
  const outcrop=colour.mul(fracture);
  const needle=vec3(.029,.045,.033).mul(shelf.a.mul(.36).add(cracks.r.mul(.45)).add(1));
  const exposed=smoothstep(.8,7,h).mul(smoothstep(.31,.806,face.y.add(cracks.b.mul(.513)).add(dust.g.mul(.351))));
  const cover=mix(outcrop,needle,exposed);
  const slip=smoothstep(.416,3.18,h.add(shelf.g.mul(1.17))).oneMinus();
  const salt=smoothstep(.03,.92,h.add(cracks.a.mul(.89))).oneMinus();
  const mat=mix(cover,vec3(.047,.038,.044),slip).add(vec3(.239,.217,.211).mul(salt));
  const up=clamp(face.y.mul(.65).add(.329),0,1);
  const sky=vec3(.294,.327,.473).mul(up.mul(.713).add(.364));
  const sun=max(0,dot(face,p.sun).add(shelf.g.mul(.394)).sub(.113));
  const cut=rock.r.mul(.586).add(.418);
  const lit=mat.mul(sky.add(vec3(1.458,.697,.371).mul(sun).mul(cut)));
  const v=pos.sub(cameraPosition);
  const reach=length(v.xz);
  const ray=normalize(v);
  const toward=pow(max(0,dot(ray,p.sun)),7);
  const gold=vec3(.629,.234,.086);
  const marine=mix(vec3(.171,.146,.204),gold,toward);
  const above=smoothstep(2,81,h.add(dust.r.mul(6.78))).oneMinus();
  const haze=smoothstep(279,3631,reach).mul(.723).add(.099);
  const band=above.mul(smoothstep(261,2721,reach)).mul(.19);
  const tint=mix(lit,marine,clamp(haze.add(band),0,.913));
  const rain=mix(vec3(.113,.162,.213),vec3(.291,.293,.303),toward);
  const storm=mix(lit.mul(vec3(.32,.53,.79)),rain,clamp(haze.mul(1.3).add(band).add(.137),0,.99));
  return { output:vec4(mix(tint,storm,p.squall.x),1) };
}
