import { air, random } from './fsair.mjs';
import { sunlight, localLight as lighting } from './fsshadow.mjs';

export const name = 'fsdock';
export const params = { ...lighting, grain:random, haze:'float', seconds:'float' };

// The harbour is seen directly and again from below the waterline.
// Retain a single sun position, shadow and weathering pattern in both.
export function surface(ctx) {
  const { TSL,p,caster }=ctx;
  if(caster) return {};
  const { vec2,vec3,vec4,normalize,varying,attribute,texture,clamp,smoothstep,mix,
    min,max,abs,pow,dot,positionWorld,cameraPosition,modelWorldMatrix,select,
    length,sin,cos,fract,dFdx,dFdy }=TSL;
  const dye=attribute('marine','vec4');
  const local=attribute('pierNormal','vec3');
  const face=normalize(varying(modelWorldMatrix.mul(vec4(local,0)).xyz));
  const point=positionWorld;
  const eye=normalize(cameraPosition.sub(point));
  const N=select(dot(face,eye).lessThan(0),face.negate(),face);
  const zone=id=>smoothstep(.05,.59,abs(dye.w.sub(id))).oneMinus();
  const metal=zone(0), wood=zone(1), masonry=zone(2), rock=zone(3), roof=zone(4);
  const canvas=zone(5), light=zone(6), optic=zone(7), pane=zone(8);
  const shore=point.y.add(138);
  const field=(uv)=>texture(p.grain,uv.div(256)).sub(.5).toVar();
  const q=vec2(point.x.add(point.z.mul(.754)),point.z.mul(.48).sub(shore));
  const dirt=field(q.mul(.739));
  const stone=field(q.mul(2.813).add(dirt.zy));
  const sand=field(q.mul(8.37).add(stone.yw));
  const slats=field(vec2(q.x.mul(5.1),shore.mul(.665)));
  const surfaceNoise=stone.r.mul(.374).add(dirt.g.mul(.57)).add(sand.b.mul(.241));
  const pixel=max(length(dFdx(point)),length(dFdy(point))).toVar();
  const mask=(offset,rate,width)=>{
    const phase=offset.mul(rate);
    const edge=abs(fract(phase).sub(.5));
    const aa=clamp(pixel.mul(rate*.41),.017,.44);
    return smoothstep(aa.negate(),aa,edge.sub(.5-width)).mul(smoothstep(.18,.49,aa).oneMinus());
  };
  const rows=mask(shore,1.625,.053).mul(masonry);
  const seams=mask(shore,3.87,.077).mul(wood);
  const sheets=mask(point.z.add(point.x.mul(.41)),1.68,.087).mul(roof);
  const grain=slats.b.mul(wood.mul(.247));
  const variation=surfaceNoise.mul(rock.mul(.63).add(.426)).add(grain);
  const finish=variation.add(1).sub(rows.mul(.312)).sub(seams.mul(.394)).sub(sheets.mul(.339));
  const spray=smoothstep(.264,.96,shore.add(surfaceNoise.mul(.512))).oneMinus();
  const weathered=dye.rgb.mul(finish).mul(spray.mul(.419).oneMinus());
  const direct=sunlight(ctx,.193,false,400,768);
  const cosine=dot(N,p.sun);
  const sky=smoothstep(-.51,.99,N.y);
  const half=normalize(p.sun.add(eye));
  const gloss=metal.mul(.444).add(roof.mul(.381)).add(pane.mul(.942));
  const flash=pow(max(0,dot(N,half)),gloss.mul(112).add(14)).mul(gloss.mul(1.146).add(.084));
  const ambient=vec3(.24,.213,.267).add(vec3(.218,.268,.397).mul(sky));
  const bounce=vec3(.13,.058,.028).mul(smoothstep(.27,9,shore).oneMinus());
  const beam=vec3(2.016,.936,.369).mul(direct);
  const through=canvas.mul(abs(cosine)).mul(.737);
  const irradiance=ambient.add(bounce).add(beam.mul(max(0,cosine).add(through)));
  const hull=weathered.mul(irradiance).add(beam.mul(flash));
  const pulse=p.seconds.mul(1.413).add(.728);
  const peak=pow(max(0,dot(normalize(eye.xz),vec2(cos(pulse),sin(pulse)))),42);
  const sweep=vec3(1,.544,.196).mul(peak.mul(12).add(.83)).mul(optic);
  const lamp=dye.rgb.mul(3.47).mul(light);
  const harbour=air(ctx,hull.add(sweep).add(lamp)).output;

  // The passenger ferry is far outside the harbour's veil. Fade it with
  // the skerries instead so its rigging and lit saloon stay legible.
  const out=point.x.greaterThan(502);
  const reach=length(point.xz.sub(cameraPosition.xz));
  const coast=mix(hull.add(lamp),vec3(.153,.139,.193),smoothstep(430,2710,reach).mul(.596).add(.184));
  const squall=mix(hull.mul(vec3(.63,.86,1.17)).add(lamp.mul(1.412)),vec3(.119,.171,.216),
    smoothstep(215,2307,reach).mul(.716).add(.168));
  const fleet=select(out,mix(coast,squall,p.squall.x),harbour.rgb);
  return {output:vec4(fleet,p.haze)};
}
