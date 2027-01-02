import { image, random } from './fsair.mjs';
import { swellFronts, windSea } from './fsswell.mjs';
import { inversion } from './fsinversion.mjs';
export const name = 'fscoast';
export const params = { panorama:image, grain:random, sun:'vec3', seconds:'float', squall:'vec2',
  reflection:{texture:true,wrap:'clamp',filter:'linear',mipmaps:false}, horizon:'vec2', packet:'vec2', launch:'vec4',
  chart:{texture:true,wrap:'clamp',filter:'linear',mipmaps:false} };

// The sea is a horizontal plane 138 m below the summit. Intersect it
// per ray so even the furthest silver glints stay in their proper place
// as the descent loses more than 110 m. The sky uses angular coordinates.
export function surface({ TSL, p, caster }) {
  if (caster) return {};
  const { vec2, vec3, vec4, atan, max, min, mix, clamp, length, texture,
    positionWorld, cameraPosition, normalize, dot, pow, smoothstep, abs } = TSL;
  const ray = normalize(positionWorld.sub(cameraPosition)).toVar();
  const angle = atan(ray.x, ray.z.negate());
  const elevation = atan(ray.y, max(.00001, length(ray.xz)));
  const forward = clamp(angle.mul(.298).add(.54), .001, .999);
  // The rearward view from the road has a cool afterglow. Keep the
  // solar disc in its one true direction through the side camera sweep.
  const v = clamp(elevation.mul(-.529).add(.575), .001, .575);
  const front = texture(p.panorama, vec2(forward,v)).rgb;

  const field = (st) => texture(p.grain, st.div(256)).sub(.5).toVar();
  const t = p.seconds;
  const rear=texture(p.panorama,vec2(ray.x.mul(.257).add(.318),v.mul(.825))).rgb;
  const halo = max(0, dot(p.sun,ray)).toVar();
  const golden = pow(halo,10);
  const light = vec3(1,.48,.16);
  const violet = mix(vec3(.297,.161,.193),vec3(.079,.096,.174),smoothstep(-.028,.522,ray.y));
  const twilight = mix(violet,rear.mul(vec3(.678,.656,.788)),smoothstep(-.062,.211,ray.y).mul(.877));
  const clouds = mix(front,twilight,smoothstep(-.203,.306,ray.z));
  // Wind streaks cross the unseen part of the sky. Project them onto a
  // cloud deck, compacting the distant bands into the marine inversion.
  const weather = ray.xz.div(max(.087,ray.y.add(.087))).toVar();
  const wind = vec2(t.mul(.00361),t.mul(-.00136)).mul(p.squall.x.mul(4.6).add(1));
  const stretch = vec2(weather.x.sub(weather.y.mul(.41)),weather.y.add(weather.x.mul(.31)));
  const bank = field(stretch.mul(vec2(.71,1.44)).add(wind));
  const rift = field(stretch.mul(vec2(2.31,4.23)).add(wind.mul(3.5)).add(bank.zw.mul(.912)));
  const veil = field(stretch.mul(vec2(7.37,14.61)).add(wind.mul(9.71)).add(rift.xy.mul(1.42)));
  const whorl = field(weather.mul(47.19).add(rift.zw).add(veil.yx.mul(1.64)).add(wind.mul(41.39)));
  const bronze = bank.r.mul(.9).add(rift.g.mul(.42)).add(veil.z.mul(.198)).add(whorl.a.mul(.079)).toVar();
  const under = smoothstep(-.131,.483,bronze);
  const edge = smoothstep(-.291,.135,bronze).mul(smoothstep(.061,.401,bronze).oneMinus());
  const density = smoothstep(.009,.051,ray.y).mul(smoothstep(.118,.382,ray.y).oneMinus())
    .mul(smoothstep(-.483,.027,ray.z)).mul(.78);
  const scud = mix(clouds,vec3(.117,.121,.161),under.mul(density));
  const litEdge = vec3(.334,.143,.071).mul(density).mul(edge).mul(bank.b.mul(1.131).add(.91));
  const beyond = scud.add(litEdge);
  const corona = light.mul(pow(halo,343)).mul(.23).add(light.mul(pow(halo,2670)).mul(.48));
  const orange = beyond.mul(vec3(1,.972,.942)).add(corona);
  // A break in the storm lights the water beyond the headlands.
  // Distant rain curves away under the deck and softens the shore.
  const rag = bank.g.mul(.917).add(rift.a.mul(.488)).add(veil.r.mul(.149)).add(whorl.g.mul(.097));
  const squallLine = smoothstep(.013,.199,ray.y.add(rag.mul(.104)).sub(golden.mul(.034)));
  const upper = mix(vec3(.034,.056,.103),vec3(.187,.231,.277),
    clamp(bronze.mul(.723).add(.419).add(edge.mul(.093)),0,1));
  const glimmer = smoothstep(.174,.932,halo).mul(halo).mul(golden);
  const sill = mix(vec3(.129,.212,.301),vec3(.757,.523,.343),glimmer);
  const rainFront = field(vec2(ray.x.mul(12.3).sub(ray.z.mul(11.8)).add(t.mul(.092)),
    ray.z.mul(6.6).add(ray.x.mul(9.7)).sub(t.mul(.03))).add(veil.yz.mul(.183)));
  const streak = field(vec2(ray.x.mul(54.9).sub(ray.z.mul(68)),ray.x.mul(31.72)
    .add(ray.z.mul(87.62))).add(t.mul(.397)).add(rainFront.yz.mul(2.1)));
  const squallShade = rainFront.y.mul(.331).add(streak.g.mul(.079)).add(whorl.z.mul(.027));
  const distant = mix(vec3(.107,.154,.197),vec3(.288,.276,.254),golden).mul(squallShade.add(1));
  const fringe = vec3(.151,.173,.203).mul(edge.mul(.53).add(rag.mul(.461)).add(.106));
  const edgeLight = sill.add(fringe).add(vec3(1,.708,.414).mul(pow(halo,212)).mul(.616));
  const scowl = mix(distant,mix(edgeLight,upper,squallLine),
    smoothstep(-.003,.076,ray.y.add(squallShade.mul(.122))));
  const sky = mix(orange,scowl,p.squall.x);
  const range = min(8400, cameraPosition.y.add(138).div(max(.002,ray.y.negate())));
  const plain = cameraPosition.xz.add(ray.xz.mul(range)).toVar();
  const groundSea=swellFronts(TSL,p,plain,ray,field);
  const q = groundSea.point;
  const drift = vec2(t.mul(.81),t.mul(-.37));

  // Broad patches of sheltered current and catspaws lie on the surface in
  // world space. Smaller ripples travel across them at separate speeds.
  const sweep = field(q.mul(.0033).add(drift.mul(.0029)));
  const bends = field(q.mul(vec2(.0089,.0173)).add(sweep.xz.mul(1.53)).add(drift.mul(.0216)));
  const bays = field(q.mul(.044).add(drift.mul(.039)).add(bends.zx.mul(1.47)));
  const axis = vec2(q.x.mul(.72).add(q.y.mul(.37)), q.y.mul(.89).sub(q.x.mul(.47)));
  const slick = smoothstep(-.324,.233,sweep.a.add(bends.y.mul(.73)).add(bays.g.mul(.438)));
  const swell = field(axis.mul(vec2(.038,.173)).add(drift.mul(.57)).add(bays.xz.mul(.583)));
  // A shorter sea returns from the opposite wall of the channel. Add
  // this across the main swell so the view along the wind has no long
  // parallel streaks. The capillary waves carry the broken highlights.
  const returnAxis=vec2(q.x.mul(.713).sub(q.y.mul(.654)),q.x.mul(.711).add(q.y.mul(.789)));
  const backwash=field(returnAxis.mul(vec2(.251,.092)).add(swell.xy.mul(1.171))
    .add(vec2(t.mul(.327),t.mul(.19))));
  const wake = field(axis.mul(vec2(.176,.414)).add(drift).add(swell.zw.mul(1.417))
    .add(bays.yw.mul(1.6)).add(backwash.wy.mul(.819)));
  const rip=field(returnAxis.mul(vec2(1.13,.56)).add(wake.xy).add(backwash.gr)
    .add(vec2(t.mul(1.831),t.mul(-.911))));
  const ripple = field(axis.mul(vec2(.494,1.53)).add(vec2(t.mul(.43),t.mul(2.86)))
    .add(wake.xy).add(rip.zw.mul(.463)));
  const chop = field(q.mul(vec2(2.61,5.3)).add(drift.yx.mul(4.3)).add(ripple.zw).add(rip.yx));
  const capillary=field(returnAxis.mul(vec2(4.01,7.19)).add(wake.zy)
    .add(vec2(t.mul(4.317),t.mul(2.186))).add(chop.zw));
  const crosswind = slick.mul(.469).add(.747);
  const slope = wake.xw.mul(.223).add(ripple.yz.mul(.231)).add(chop.yx.mul(.189))
    .add(rip.xw.mul(.173)).add(capillary.zw.mul(.111))
    .mul(crosswind).add(swell.zy.mul(.079)).add(backwash.rg.mul(.092)).add(groundSea.normal);
  const N = normalize(vec3(slope.x,1,slope.y)).toVar();
  const half = normalize(p.sun.sub(ray));
  const spec = max(0,dot(N,half)).toVar();
  const broad = pow(spec,42).mul(.32);
  const flash = pow(spec,616).mul(3.1);
  const flicker = wake.z.mul(.234).add(ripple.r.mul(.301)).add(chop.z.mul(.306))
    .add(bays.g.mul(.153)).add(rip.a.mul(.263)).add(capillary.r.mul(.278)).add(backwash.r.mul(.226));
  const rim = pow(clamp(ray.y.add(1),0,1),2);

  const lagoon = mix(vec3(.009,.048,.081),vec3(.016,.114,.112),
    smoothstep(-.211,.311,bends.r.add(sweep.b)).mul(smoothstep(213,529,abs(q.x)).oneMinus()));
  const lower = mix(vec3(.076,.09,.158), vec3(.198,.151,.174), smoothstep(.74,.992,rim));
  const glass = mix(lagoon,lower,rim);

  const reflected = mix(glass,vec3(.38,.143,.093),golden.mul(rim));
  const glint = light.mul(broad.add(flash)).mul(smoothstep(-.08,-.016,ray.y).mul(.3).add(.7));
  const stripe = angle.sub(.589).add(wake.y.mul(.061)).add(ripple.w.mul(.052)).add(chop.r.mul(.076));
  const sheen = smoothstep(.029,.288,abs(stripe)).oneMinus().mul(smoothstep(-.51,.42,flicker));
  const shortWave = smoothstep(.36,.56,abs(wake.g.add(ripple.x.mul(.85)).add(chop.b.mul(.62))));
  const copper = light.mul(sheen).mul(shortWave.mul(1.95).add(.54));

  const roll = flicker.mul(1.819).mul(crosswind).add(swell.g.mul(.359)).add(bends.a.mul(.282));
  const crest = swell.b.mul(.58).add(wake.g.mul(.413)).add(ripple.x.mul(.457)).add(backwash.g.mul(.501));
  const cap = smoothstep(.114,.491,rip.r.add(chop.b).add(capillary.g.mul(.65)));
  const sliver = smoothstep(.18,.64,crest).mul(cap.mul(1.32).add(.273));
  const sheenEdge = vec3(.199,.174,.176).mul(sliver).mul(slick).mul(rim);
  const body = copper.add(reflected.mul(max(.221,roll.add(.993))).add(glint)).add(sheenEdge);

  // The packet is travelling north. Both wake arms and the churn from
  // its propellers are born at the hull and decay with distance astern.
  const relative=q.sub(p.packet).toVar();
  const jet=relative.y.sub(31);
  const furrow=relative.y.add(31).toVar();
  const driftwood=bays.r.mul(1.812).add(wake.b.mul(2.87)).add(swell.r.mul(4.11));
  const bowline=abs(relative.x).sub(furrow.mul(.246)).add(driftwood).toVar();
  const spread=smoothstep(-7,16,furrow).mul(smoothstep(24,219,furrow).oneMinus());
  const arms=smoothstep(1.81,6.37,abs(bowline)).oneMinus().mul(spread);
  const width=smoothstep(9,141,jet).mul(9).add(7);
  const foam=smoothstep(1,width,abs(relative.x.add(driftwood))).oneMinus()
    .mul(smoothstep(-5,14,jet)).mul(smoothstep(0,173,jet).oneMinus());
  const froth=clamp(arms.mul(.817).add(foam),0,1).mul(clamp(flicker.mul(1.23).add(.681),.179,.97));
  const breaking=mix(vec3(.403,.391,.463),vec3(.693,.43,.29),golden);
  const silverlight=mix(lagoon.mul(.776),vec3(.119,.16,.198),rim);
  const rough=sliver.mul(.601).add(roll.mul(.534)).add(.816);
  const open=silverlight.mul(rough).add(vec3(.601,.629,.65).mul(broad).mul(1.124))
    .add(vec3(.396,.324,.251).mul(sheen).mul(shortWave.add(.233)));
  const comb=smoothstep(.34,.724,crest).mul(cap).mul(.687);
  const gale=mix(open,vec3(.371,.49,.531),clamp(comb.add(froth),0,1));
  const surface=mix(mix(body,breaking,froth),gale,p.squall.x);
  const water=windSea(TSL,p,groundSea,range,field,cap,crest,wake,golden,surface);


  // A camera at the mirrored eye projects the actual town, breakwater
  // and sailboats. Short, anisotropic ripples break the reflected image
  // vertically while preserving the contact at each hull.
  const east = dot(ray.xz,p.horizon);
  const north = ray.x.mul(p.horizon.y).sub(ray.z.mul(p.horizon.x));
  const along = north.sub(ray.y.mul(.312)).mul(.954618).toVar();
  const up = north.mul(.312).add(ray.y).mul(.954618);
  const plane=vec2(east.mul(.331761),up.mul(.663522)).div(max(.028,along)).toVar();
  const limit=smoothstep(.381,.499,max(abs(plane.x),abs(plane.y))).oneMinus();
  const clip=limit.mul(smoothstep(.19,.31,along)).mul(smoothstep(-.026,-.002,ray.y).oneMinus());
  const offing=groundSea.offing;
  const offshore=smoothstep(.036,.196,abs(ray.y)).oneMinus();
  const driftAngle=swell.yx.add(groundSea.normal.mul(2.717))
    .add(offing.xy.mul(.391)).mul(offshore).mul(vec2(.004,.017));
  const wave = slope.mul(vec2(.013,.061)).add(wake.xz.mul(vec2(.0017,.009)))
    .mul(smoothstep(.023,.176,abs(ray.y)).mul(.61).add(.39)).add(driftAngle);
  const uv = plane.add(.5).add(wave).toVar();
  const returnLight = texture(p.reflection,uv).mul(.656)
    .add(texture(p.reflection,uv.add(vec2(.00091,.00316))).mul(.18))
    .add(texture(p.reflection,uv.sub(vec2(.00088,.00293))).mul(.164)).toVar();
  const silver = returnLight.rgb.mul(vec3(.902,.823,.827));
  const strength=clip.mul(.704).mul(clamp(groundSea.height.mul(.368).add(wake.r.mul(.529)).add(.969),.42,1.239));
  const harbour=water.mul(strength.mul(returnLight.a).oneMinus()).add(silver.mul(strength));
  const mist=inversion(TSL,p,ray,golden,sky,field,angle,cameraPosition.y.add(138));
  // Low haze silhouettes the islands. Continue the wind pattern past
  // the last projected wave so no flat strip sits on the horizon.
  const attenuation=range.mul(mist.scatter.mul(1.17).add(p.squall.x.mul(.327)).add(1));
  const far=smoothstep(657,7340,attenuation).mul(.807).add(smoothstep(317,2419,range).mul(.193));
  const seaMist=mist.haze.mul(vec3(.877,.892,.966));
  // Bending swell fronts shoal against the very same triangles as
  // the headland and the outer islands. Break up the long wave with
  // intersecting shorter seas, leaving lace and backwash in the lee.
  const chartUV=plain.add(vec2(240,1788)).div(vec2(1536,3072)).toVar();
  const bed=texture(p.chart,chartUV).toVar();
  const distance=bed.r.mul(42).toVar();
  const onChart=smoothstep(.001,.018,min(min(chartUV.x,chartUV.y),
    min(chartUV.x.oneMinus(),chartUV.y.oneMinus())));
  const toe=bed.gb.mul(2).sub(1);
  const windward=smoothstep(-.907,.681,dot(toe,vec2(.87,.491)));
  const reach=mix(1,smoothstep(277,384,range).oneMinus(),bed.a);
  const inSea=onChart.mul(reach).mul(smoothstep(26,40,distance).oneMinus());
  const force=windward.mul(.51).add(.44).add(p.squall.x.mul(.497));
  const set=field(q.mul(.024).add(vec2(t.mul(.191),t.mul(.093))).add(bays.rg.mul(.92)));
  const runUp=distance.add(bays.r.mul(4.36)).add(set.z.mul(5.32)).add(swell.w.mul(1.75));
  const incoming=runUp.add(sweep.g.mul(6.73)).add(bends.g.mul(3.64)).add(groundSea.height.mul(4.17));
  const pulse=field(vec2(axis.y.mul(.052).add(bays.r),
    incoming.mul(.113).add(t.mul(.361)).add(set.b.mul(.41))));
  const breaker=smoothstep(-.13,.332,pulse.g.add(pulse.a.mul(.324)).add(wake.w.mul(.251)));
  const aeration=breaker.mul(14.3).add(7.37).mul(force).mul(groundSea.crest.mul(.341).add(1));
  const swash=smoothstep(0,1,runUp.div(aeration)).oneMinus();
  const foamLine=abs(runUp.sub(aeration.mul(.819)).add(wake.z.mul(2.869)));
  const curl=smoothstep(.46,3.28,foamLine).oneMinus().mul(breaker);
  const strands=field(q.mul(vec2(.73,.493)).add(backwash.zx.mul(1.88))
    .add(swell.yz).add(wake.zy).add(drift.mul(.82)));
  const holes=smoothstep(-.581,.231,strands.r.add(crest.mul(.588)).add(ripple.z.mul(.926)));
  const lace=clamp(swash.mul(.71).add(curl.mul(.793)).mul(holes.mul(.774).add(.364)),0,1);
  const bubbles=mix(mix(vec3(.32,.363,.449),vec3(.824,.586,.413),golden),vec3(.551,.653,.726),p.squall.x);
  const washTint=mix(vec3(.062,.109,.128),vec3(.093,.216,.249),force.mul(.579));
  const surf=mix(harbour, washTint, inSea.mul(smoothstep(2,32,runUp).oneMinus()).mul(.457));
  const ledge=smoothstep(.041,.381,groundSea.crest.add(swell.g.mul(.315)));
  const clear=smoothstep(7,21,runUp).mul(smoothstep(17,39,runUp).oneMinus()).mul(inSea);
  const shallow=mix(surf,vec3(.029,.186,.206),clear.mul(ledge.mul(.491).add(.234)));
  const whitewater=clamp(lace.mul(1.194).add(curl.mul(ledge).mul(.413)),0,1);
  // A pair of spreading bow waves break astern of the moving pilot
  // boat. Darker churn expands behind its screw and dissipates under
  // the shorter returning wind sea, independently of camera position.
  const travel=plain.sub(p.launch.xy);
  const behind=dot(travel,p.launch.zw).negate();
  const aft=behind.add(9.16);
  const away=length(p.launch.xy.sub(cameraPosition.xz));
  const fade=smoothstep(249,475,away).oneMinus().mul(smoothstep(-.63,5.53,aft))
    .mul(smoothstep(16,84,aft).oneMinus());
  const athwart=travel.y.mul(p.launch.z).sub(travel.x.mul(p.launch.w))
    .add(groundSea.height.mul(1.51)).add(backwash.b.mul(.849));
  const widthAt=max(.848,aft.mul(.038).add(.74));
  const delta=abs(athwart).sub(aft.mul(.294)).add(wake.x.mul(.691));
  const bow=smoothstep(.115,widthAt,abs(delta)).oneMinus().mul(.86);
  const prop=smoothstep(.087,widthAt.mul(1.71),abs(athwart)).oneMinus()
    .mul(smoothstep(5.89,10.14,behind)).mul(.934);
  const turbidity=clamp(crest.mul(.912).add(flicker.mul(.981)).add(strands.r.mul(.731)).add(.663),.113,1);
  const spray=max(prop,bow).mul(turbidity).mul(fade);
  const breakingLight=mix(shallow,bubbles,whitewater.mul(inSea));
  const waterline=mix(mix(breakingLight,bubbles.mul(1.12),spray),seaMist,far);
  const low=smoothstep(-.026,.009,mist.h.add(mist.scatter.mul(.017)));
  return { output:vec4(mix(waterline,mist.air,low),1) };
}
