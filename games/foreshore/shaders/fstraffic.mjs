import { air, image, random, canopy } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';

export const name = 'fstraffic';
export const params = {
  ...lighting, panorama:image, grain:random,
  surround:{texture:true, wrap:'clamp', filter:'linear', mipmaps:false}, probeEye:'vec4',
};

// The close camera faces uphill along +Z and looks 29 degrees up.
// Reproject the reflected ray with a small parallax correction at the
// paint surface. The wider sky fills in directions outside this frustum.
function reflected(ctx, ray) {
  const { TSL, p }=ctx;
  const { vec2,vec3,mix,clamp,max,abs,atan,length,positionWorld,
    smoothstep,normalize,dot,texture }=TSL;
  const u=clamp(atan(ray.x,ray.z.negate()).mul(.298).add(.54),.001,.999);
  const v=clamp(atan(ray.y,max(.00001,length(ray.xz))).mul(-.529).add(.575),.001,.999);
  const coast=texture(p.panorama,vec2(u,v)).rgb;
  const skyTint=vec3(.212,.296,.417).mul(smoothstep(-.31,.717,ray.y)).add(vec3(.061,.046,.051));
  const sky=mix(skyTint,coast,smoothstep(-.21,.56,ray.x).mul(.693));
  const offscreen=canopy(ctx,ray,mix(vec3(.039,.035,.045),sky,smoothstep(-.13,.04,ray.y)));
  const toBody=positionWorld.sub(p.probeEye.xyz).toVar();
  const look=normalize(ray.mul(16).add(toBody)).toVar();
  const ahead=dot(normalize(vec3(0,.563,1)),look);
  const up=dot(normalize(vec3(0,1,-.563)),look);
  const projection=vec2(look.x.div(1.6),up).mul(-.30043).div(max(.01,ahead)).toVar();
  const edge=max(abs(projection.x),abs(projection.y));
  const weight=smoothstep(.326,.495,edge).oneMinus().mul(smoothstep(.153,.314,ahead))
    .mul(smoothstep(2.91,5.12,length(toBody)).oneMinus()).mul(p.probeEye.w);
  const nearby=texture(p.surround,projection.add(.5)).rgb;
  return mix(offscreen,nearby,weight);
}

// The cabin and sheet metal are depth-writing meshes. Glazing uses
// this same lighting in a later transparent pass, with a transmission
// term that falls off rapidly at grazing angles.
export function surface(ctx) {
  const { TSL,p,caster }=ctx;
  if(caster)return {};
  const { vec2,vec3,vec4,normalize,varying,attribute,texture,clamp,smoothstep,mix,
    max,abs,pow,dot,positionGeometry,positionWorld,cameraPosition,modelWorldMatrix,select }=TSL;
  const dye=attribute('finish','vec4');
  const local=attribute('slope','vec3');
  const normal=normalize(varying(modelWorldMatrix.mul(vec4(local,0)).xyz));
  const eye=normalize(cameraPosition.sub(positionWorld));
  const N=select(dot(normal,eye).lessThan(0),normal.negate(),normal);
  const zone=id=>smoothstep(.02,.52,abs(dye.w.sub(id))).oneMinus();
  const enamel=zone(0), glass=zone(1), rubber=zone(2), rim=zone(3), glow=zone(4), lining=zone(5);
  const gloss=clamp(glass.add(rim.mul(.85)).add(enamel.mul(.722)),0,1);
  const sky=smoothstep(-.51,.92,N.y);
  const sun=sunlight(ctx,.032);
  const diffuse=vec3(.124,.115,.148).add(vec3(.276,.32,.482).mul(sky));
  const beam=vec3(1.218,.712,.328).mul(sun);
  const cover=diffuse.add(beam.mul(max(0,dot(p.sun,N))));
  const fleck=varying(positionGeometry);
  const planar=vec2(fleck.x.add(fleck.y.mul(.638)),fleck.z.sub(fleck.y.mul(.814)));
  const variation=texture(p.grain,planar.mul(.436)).r.sub(.5);
  const enamelNoise=variation.mul(.08).mul(enamel).add(1);
  const body=dye.rgb.mul(cover).mul(glow.oneMinus()).mul(enamelNoise);
  const cosine=clamp(dot(N,eye),.001,1).toVar();
  const fresnel=pow(cosine.oneMinus(),4.12);
  const ray=N.mul(cosine.mul(2)).sub(eye);
  // Water clings to the door mirrors, roof and unswept corners of
  // the windscreen. Offset the actual reflection through each bead.
  const waterline=vec2(fleck.x.add(fleck.z.mul(.391)),
    fleck.y.sub(fleck.z.mul(.73)).add(p.squall.y.mul(.026)));
  const spots=texture(p.grain,waterline.mul(.371)).toVar();
  const border=smoothstep(.514,.76,abs(fleck.x));
  const wiped=glass.mul(smoothstep(.232,.562,fleck.z)).mul(border.oneMinus());
  const beads=smoothstep(.717,.931,spots.x).mul(wiped.mul(.79).oneMinus())
    .mul(p.squall.x).mul(gloss);
  const rayWet=ray.add(spots.yzw.sub(.5).mul(beads).mul(.518));
  const mirror=reflected(ctx,rayWet).toVar();
  const base=gloss.mul(.091).add(rim.mul(.63)).add(glass.mul(.86));
  const coat=clamp(base.add(fresnel.mul(gloss).mul(.86)),0,1);
  const vertical=smoothstep(.18,.92,fleck.y);
  const grime=variation.mul(.263).add(.746).mul(vertical.oneMinus()).add(vertical);
  const clear=mix(body.mul(grime),mirror,coat);
  const h=max(0,dot(N,normalize(p.sun.add(eye))));
  const lobe=pow(h,gloss.mul(260).add(13));
  const flash=beam.mul(lobe).mul(gloss.mul(2.88).add(.067));
  const lamps=dye.rgb.mul(glow.mul(p.squall.x.mul(5.39).add(3.65)));
  const shade=lining.mul(.174).add(rubber.mul(.247)).oneMinus();
  const shine=vec3(.141,.197,.284).mul(beads).mul(sky.mul(.682).add(.318));
  const metal=clear.mul(shade).add(flash).add(lamps).add(shine);
  const final=air(ctx,metal).output;
  const pane=clamp(fresnel.mul(.653).add(.188).add(variation.mul(.012)),.167,.79);
  return {output:vec4(final.rgb,mix(1,pane,glass))};
}
