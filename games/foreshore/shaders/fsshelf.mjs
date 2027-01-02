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
  const normal=normalize(attribute('pierNormal','vec3'));
  const pos=positionWorld;
  const h=pos.y.add(138);
  const field=uv=>texture(p.grain,uv.div(256)).sub(.5).toVar();
  const dust=field(pos.xz.mul(.033));
  const cracks=field(vec2(pos.z.sub(pos.x.mul(.479)),h.mul(.364).add(pos.z.mul(.137))).mul(.29)
    .add(dust.rg.mul(.531)));
  const shelf=field(vec2(pos.z.mul(.167).add(pos.x.mul(.112)),h.sub(pos.z.mul(.083)).mul(.716))
    .add(cracks.bg.mul(.83)));
  // Fine cleavage along the strike catches small flecks of side light.
  // Flatter beds carry patchy vegetation between the bare ribs.
  const flint=field(vec2(pos.x.mul(.421).sub(pos.z.mul(.337)),pos.z.mul(.142)
    .add(h.mul(.851))).add(shelf.rg.mul(1.113)).add(dust.ba.mul(1.763)));
  const erosion=cracks.zyx.mul(.212).add(shelf.xyz.mul(.33)).add(flint.zxy.mul(.126));
  const face=normalize(normal.add(erosion));
  const grain=texture(p.stone, vec2(pos.x.add(pos.z.mul(.537)),h.sub(pos.z.mul(.347))).mul(.049)
    .add(dust.rb.mul(.064)));
  const colour=mix(vec3(.114,.096,.093),vec3(.261,.191,.157),rock.g);
  const fracture=clamp(cracks.g.mul(.683).add(shelf.r.mul(.561)).add(grain.r.mul(1.368)).add(.691),.231,1.51);
  const outcrop=colour.mul(fracture);
  const woods=mix(vec3(.019,.039,.027),vec3(.12,.123,.041),
    smoothstep(-.11,.437,flint.b.add(shelf.z.mul(.492)).add(dust.r.mul(.77))));
  const needle=woods.mul(shelf.a.mul(.613).add(cracks.r.mul(.677)).add(1));
  const exposed=smoothstep(1.6,9,h).mul(smoothstep(.291,.741,
    face.y.add(cracks.b.mul(.513)).add(dust.g.mul(.441)).add(flint.a.mul(.517))));
  const cover=mix(outcrop,needle,exposed);
  const lap=TSL.sin(pos.x.mul(.211).add(pos.z.mul(.329)).add(dust.b.mul(6.533))
    .add(p.squall.y.mul(1.862)).add(cracks.w.mul(2.378)));
  const wet=h.sub(lap.mul(.417)).add(flint.y.mul(.79)).add(shelf.g.mul(.83));
  const slip=smoothstep(.49,4.54,wet).oneMinus();
  const white=smoothstep(-.166,.23,shelf.r.add(cracks.y.mul(.767)).add(flint.z.mul(.932)));
  // Wave trains reach each face at a different phase. Keep the base
  // dark between sets and light up only the exposed, breaking reaches.
  const train=field(vec2(pos.x.mul(.048).sub(pos.z.mul(.079)).add(p.squall.y.mul(.153)),
    pos.z.mul(.027).add(pos.x.mul(.053)).add(p.squall.y.mul(.281))).add(dust.rg.mul(.366)));
  const surging=smoothstep(-.173,.351,train.g.add(lap.mul(.241)).add(dust.w.mul(.337)));
  const salt=smoothstep(.18,1.91,wet.add(cracks.a.mul(.89))).oneMinus();
  const foam=vec3(.133,.184,.227).mul(white.mul(1.32).add(.123)).mul(salt).mul(surging);
  const mat=mix(cover,vec3(.036,.034,.041),slip);
  const up=clamp(face.y.mul(.65).add(.329),0,1);
  const sky=vec3(.294,.327,.473).mul(up.mul(.713).add(.364));
  const sun=max(0,dot(face,p.sun).add(shelf.g.mul(.394)).sub(.113));
  const cut=rock.r.mul(.586).add(.418);
  // A broad rib carries warm afternoon light between successive
  // gullies. Keep a fine pattern on the exposed upper beds and let
  // vegetation take over in the cooler shade below the crests.
  const ridge=field(vec2(pos.x.mul(.0113).sub(pos.z.mul(.0076)).add(h.mul(.00471)),
    pos.z.mul(.00428).add(pos.x.mul(.00673)).add(h.mul(.0171))));
  const rill=field(vec2(pos.x.mul(.0179).add(pos.z.mul(.0423)).sub(h.mul(.0167)),
    pos.z.mul(.00711).sub(pos.x.mul(.0341)).add(h.mul(.0284))).add(ridge.zy.mul(1.31)));
  const cove=clamp(ridge.x.mul(.972).add(rill.z.mul(.443)).add(dust.z.mul(.226)).add(.527),0,1);
  const fissure=rill.a.mul(.209).add(shelf.w.mul(.087)).add(cracks.z.mul(.046)).add(face.y);
  const cap=smoothstep(-.043,.382,fissure).mul(cove);
  const cutLight=sun.mul(cut).mul(cove.mul(1.4).add(.773));
  const lit=mat.mul(sky.add(vec3(1.677,.786,.384).mul(cutLight)))
    .mul(cove.mul(.834).add(.611)).add(vec3(.166,.087,.051).mul(cap).mul(sun))
    .add(foam.mul(sun.mul(.721).add(.89)));
  const v=pos.sub(cameraPosition);
  const reach=length(v.xz);
  const ray=normalize(v);
  const toward=pow(max(0,dot(ray,p.sun)),7);
  const gold=vec3(.629,.234,.086);
  const marine=mix(vec3(.171,.146,.204),gold,toward);
  const air=field(vec2(pos.z.mul(.00638).add(pos.x.mul(.00571)),h.mul(.0371).add(pos.x.mul(.00041)))
    .add(vec2(p.squall.y.mul(.027),0)).add(ridge.rg.mul(.327)));
  const lift=ridge.z.mul(31).add(air.r.mul(23)).add(dust.b.mul(7.91));
  const above=smoothstep(2,109,h.add(lift)).oneMinus();
  const haze=smoothstep(234,3461,reach).mul(.642).add(.092);
  const band=above.mul(smoothstep(307,2468,reach)).mul(.233);
  const veil=mix(vec3(.321,.201,.221),vec3(.77,.316,.148),toward);
  const back=smoothstep(3031,4157,reach).mul(.618);
  const mist=clamp(band.mul(1.51).add(back),0,.871);
  const fog=mix(marine,veil,mist);
  const fogDepth=clamp(haze.add(band).sub(cap.mul(.057)),0,.936);
  const tint=mix(lit,fog,fogDepth);
  const rain=mix(vec3(.113,.162,.213),vec3(.291,.293,.303),toward);
  const storm=mix(lit.mul(vec3(.32,.53,.79)),rain,clamp(haze.mul(1.3).add(band).add(.137),0,.99));
  return { output:vec4(mix(tint,storm,p.squall.x),1) };
}
