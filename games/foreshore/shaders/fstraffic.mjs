import { air, image, random, canopy } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';

export const name = 'fstraffic';
export const params = {
  ...lighting, panorama:image, grain:random,
  surround:{texture:true, wrap:'clamp', filter:'linear', mipmaps:false},
  flank:{texture:true, wrap:'clamp', filter:'linear', mipmaps:false}, probeEye:'vec4', closing:'float',
};

// The main probe faces uphill along +Z and looks 29 degrees up.
// Correct for the height of each paint sample and use the wider sky
// when a reflected ray leaves both cameras.
function reflected(ctx, ray) {
  const { TSL, p }=ctx;
  const { vec2,vec3,mix,clamp,max,abs,atan,length,positionWorld,
    smoothstep,normalize,dot,texture,select,cross }=TSL;
  const u=clamp(atan(ray.x,ray.z.negate()).mul(.298).add(.54),.001,.999);
  const v=clamp(atan(ray.y,max(.00001,length(ray.xz))).mul(-.529).add(.575),.001,.999);
  const coast=texture(p.panorama,vec2(u,v)).rgb;
  const skyTint=vec3(.212,.296,.417).mul(smoothstep(-.31,.717,ray.y)).add(vec3(.061,.046,.051));
  const sky=mix(skyTint,coast,smoothstep(-.21,.56,ray.x).mul(.693));
  const offscreen=canopy(ctx,ray,mix(vec3(.039,.035,.045),sky,smoothstep(-.13,.04,ray.y)));
  const toBody=positionWorld.sub(p.probeEye.xyz).toVar();
  const ground=clamp(TSL.float(1.04).div(max(.041,ray.y.negate())),2.35,16);
  const look=normalize(ray.mul(ground).add(toBody)).toVar();
  const ahead=dot(normalize(vec3(0,.563,1)),look);
  const up=dot(normalize(vec3(0,1,-.563)),look);
  const projection=vec2(look.x.div(1.6),up).mul(-.30043).div(max(.01,ahead)).toVar();
  const edge=max(abs(projection.x),abs(projection.y));
  const weight=smoothstep(.326,.495,edge).oneMinus().mul(smoothstep(.153,.314,ahead));
  const nearby=texture(p.surround,projection.add(.5)).rgb;
  // At the door, the view reflected back towards the pass leaves the
  // upper probe. Blend the same rays through the second wider bearing.
  const sign=select(p.probeEye.w.lessThan(0),-1,1);
  const f=normalize(vec3(sign,.159,-.617));
  const r=normalize(vec3(.617,0,sign)), top=normalize(cross(r,f));
  const depth=dot(look,f);
  const side=vec2(dot(look,r).div(1.6),dot(look,top).negate())
    .mul(.30043).div(max(.01,depth)).toVar();
  const rim=max(abs(side.x),abs(side.y));
  const sideWeight=smoothstep(.354,.498,rim).oneMinus().mul(smoothstep(.14,.293,depth));
  const sweep=texture(p.flank,side.add(.5)).rgb;
  const lane=mix(mix(offscreen,sweep,sideWeight),nearby,weight);
  const active=smoothstep(2.91,5.12,length(toBody)).oneMinus().mul(abs(p.probeEye.w));
  return mix(offscreen,lane,active);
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
  const tyre=zone(6);
  const gloss=clamp(glass.add(rim.mul(.85)).add(enamel.mul(.722))
    .add(tyre.mul(p.squall.x.mul(.152).add(.057))),0,1);
  const sky=smoothstep(-.51,.92,N.y);
  const sun=sunlight(ctx,.032);
  const diffuse=vec3(.124,.115,.148).add(vec3(.276,.32,.482).mul(sky));
  const beam=vec3(1.218,.712,.328).mul(sun);
  const cover=diffuse.add(beam.mul(max(0,dot(p.sun,N))));
  const fleck=varying(positionGeometry);
  const planar=vec2(fleck.x.add(fleck.y.mul(.638)),fleck.z.sub(fleck.y.mul(.814)));
  const variation=texture(p.grain,planar.mul(.436)).r.sub(.5);
  // A thin clear coat over a coloured metallic base. The shoulder
  // catches a broader, tinted lobe than a polished wheel lip.
  const orangePeel=texture(p.grain,planar.mul(.117).add(variation.mul(.0024))).rgb.sub(.5);
  const flakes=texture(p.grain,planar.mul(2.37)).xyz.sub(.5);
  const enamelNoise=variation.mul(.072).add(flakes.g.mul(.131)).mul(enamel).add(1);
  const ambient=mix(vec3(.286,.342,.469),vec3(.459,.492,.597),sky);
  const tunnel=mix(cover,ambient.add(beam.mul(max(0,dot(p.sun,N))).mul(.733)),enamel);
  const body=dye.rgb.mul(tunnel).mul(glow.oneMinus()).mul(enamelNoise);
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
  const rayWet=ray.add(spots.yzw.sub(.5).mul(beads).mul(.518))
    .add(orangePeel.mul(enamel).mul(.0079));
  const mirror=reflected(ctx,rayWet).toVar();
  const base=gloss.mul(.074).add(rim.mul(.663)).add(glass.mul(.82))
    .add(enamel.mul(sky.mul(.101).add(.079)));
  const coat=clamp(base.add(fresnel.mul(gloss).mul(.931)),0,1);
  const vertical=smoothstep(.18,.92,fleck.y);
  const grime=variation.mul(.263).add(.746).mul(vertical.oneMinus()).add(vertical);
  const pigment=mix(body.mul(grime),body.mul(grime).mul(cosine.mul(.36).add(.643)),enamel);
  const clear=mix(pigment,mirror,coat);
  const h=max(0,dot(N,normalize(p.sun.add(eye))));
  const lobe=pow(h,gloss.mul(260).add(13));
  const soft=dye.rgb.mul(pow(h,39)).mul(enamel).mul(flakes.g.mul(.327).add(.644));
  const flash=beam.mul(soft.add(lobe.mul(gloss.mul(2.88).add(.067))));
  const lamps=dye.rgb.mul(glow.mul(p.squall.x.mul(5.39).add(3.65)));
  const shade=lining.mul(.174).add(rubber.mul(.247)).oneMinus();
  const shine=vec3(.141,.197,.284).mul(beads).mul(sky.mul(.682).add(.318));
  // Two moulded sidewall ribs, a polished bead and darker recessed
  // rubber in wheel space. Water picks up the moving light on the rim.
  const radius=TSL.length(fleck.yz);
  const mould=(r,width)=>smoothstep(.00041,width,abs(radius.sub(r))).oneMinus();
  const lip=mould(.29,.0039).mul(.41).add(mould(.238,.0028).mul(.294))
    .sub(mould(.276,.0068).mul(.452)).add(mould(.218,.0042).mul(.715));
  const tyreLight=lip.add(variation.mul(.502)).add(.517).mul(tyre).add(tyre.oneMinus());
  const metal=clear.mul(shade).add(flash).mul(tyreLight).add(lamps).add(shine);
  const final=air(ctx,metal).output;
  const shadeBand=smoothstep(1.113,1.384,fleck.y).mul(.129);
  const pane=clamp(fresnel.mul(.613).add(.214).add(shadeBand).add(variation.mul(.009)),.179,.798);
  // Opposing traffic has a higher closing speed. Keep the alpha of
  // the transparent glazing independent from the opaque body.
  const opaque=max(.16,final.a.oneMinus().mul(p.closing).oneMinus());
  return {output:vec4(final.rgb,mix(opaque,pane,glass))};
}
