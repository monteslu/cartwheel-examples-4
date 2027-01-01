import { air, image, random } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';

export const name = 'fstraffic';
export const params = { ...lighting, panorama:image, grain:random };

// Coated paint, polished rims, rubber, glazing and the two lamps use
// the same directional lighting. Reflections travel over them as the
// car rounds a corner, including the dark southern side of the hill.
export function surface(ctx) {
  const { TSL,p,caster }=ctx;
  if(caster)return {};
  const { vec2,vec3,vec4,normalize,varying,attribute,texture,clamp,smoothstep,mix,
    max,abs,atan,pow,dot,length,positionWorld,cameraPosition,modelWorldMatrix,select }=TSL;
  const dye=attribute('finish','vec4');
  const local=attribute('slope','vec3');
  const normal=normalize(varying(modelWorldMatrix.mul(vec4(local,0)).xyz));
  const eye=normalize(cameraPosition.sub(positionWorld));
  const N=select(dot(normal,eye).lessThan(0),normal.negate(),normal);
  const zone=id=>smoothstep(.02,.52,abs(dye.w.sub(id))).oneMinus();
  const glass=zone(1), rubber=zone(2), rim=zone(3), glow=zone(4);
  const gloss=clamp(glass.mul(.94).add(rim.mul(.74)).add(zone(0).mul(.61)),0,1);
  const light=dot(N,p.sun);
  const sky=smoothstep(-.58,.81,N.y);
  const sun=sunlight(ctx,.048);
  const diffuse=vec3(.211,.166,.183).add(vec3(.32,.389,.523).mul(sky));
  const beam=vec3(1.747,.84,.354).mul(sun);
  const cover=diffuse.add(beam.mul(max(0,light)));
  const body=dye.rgb.mul(cover).mul(glow.oneMinus());
  const fresnel=pow(clamp(dot(N,eye),0,1).oneMinus(),4);
  const ray=N.mul(dot(N,eye).mul(2)).sub(eye);
  const u=clamp(atan(ray.x,ray.z.negate()).mul(.298).add(.54),.001,.999);
  const v=clamp(atan(ray.y,max(.00001,length(ray.xz))).mul(-.529).add(.575),.001,.999);
  const coast=texture(p.panorama,vec2(u,v)).rgb;
  const veil=smoothstep(-.31,.117,ray.x.add(ray.y.mul(1.73)));
  const skyTint=vec3(.228,.366,.528).mul(smoothstep(-.31,.717,ray.y)).add(vec3(.069,.056,.066));
  const mirror=mix(skyTint,coast,smoothstep(.12,.66,ray.x).mul(.57));
  const reflection=mirror.mul(veil.mul(.78).add(.22));
  const coat=gloss.mul(fresnel.mul(.56).add(.137).add(glass.mul(.414)).add(rim.mul(.217)));
  const clear=mix(body,reflection,coat);
  const lobe=pow(max(0,dot(N,normalize(p.sun.add(eye)))),gloss.mul(161).add(15));
  const flash=beam.mul(lobe).mul(gloss.mul(1.396).add(.067));
  const under=smoothstep(-.23,.25,ray.y);
  const metal=clear.add(flash).add(dye.rgb.mul(glow).mul(4.5));
  return air(ctx,metal.mul(under.mul(rubber).mul(.16).add(1)));
}
