// The warm shelf of air above the channel carries low cloud, breaking
// into wisps at the edge of the sun. Use a circle of bearings for each
// height so the film stays continuous across the rear camera seam.
export function inversion(TSL, p, ray, gold, sky, field, angle, altitude) {
  const {vec2,vec3,max,mix,smoothstep,abs,length,sqrt,clamp}=TSL;
  const eye=max(1,altitude);
  // Apparent sea horizon, allowing for terrestrial refraction.
  const dip=sqrt(eye.mul(2/7440000));
  const h=ray.y.add(dip).toVar();
  const d=ray.xz.div(max(.001,length(ray.xz))).toVar();
  const time=p.seconds.mul(p.squall.x.mul(2.7).add(1));
  const drift=vec2(time.mul(.00274),time.mul(-.00122));
  const belt=(radius,slope,phase)=>d.mul(h.mul(slope).add(radius)).add(phase);
  const swirl=field(belt(5.82,27.41,drift).add(vec2(72.44,38.19)));
  const eddy=field(belt(17.27,131.82,drift.mul(4.31)).add(swirl.yz.mul(1.31)));
  const shore=field(belt(41.96,311.8,drift.mul(8.36)).add(eddy.wy.mul(1.13)).add(swirl.xw.mul(3.56)));
  const rag=field(belt(119.7,806.7,drift.mul(19.86)).add(shore.xy.mul(1.18)).add(eddy.zw.mul(1.429)));
  const wisps=field(belt(314.08,1611.1,drift.mul(51.27)).add(shore.zw.mul(2.43)).add(rag.zx.mul(.89)));
  const wet=p.squall.x;
  const lift=swirl.r.mul(.0213).add(eddy.a.mul(.00563)).add(shore.y.mul(.0028));
  const puffs=eddy.b.mul(.73).add(shore.w.mul(.433)).add(rag.a.mul(.22)).add(wisps.g.mul(.099));
  const thickness=clamp(swirl.z.mul(.921).add(eddy.g.mul(.621)).add(.563),0,1);
  const top=lift.add(puffs.mul(.039)).add(thickness.mul(.021)).add(.011);
  const above=h.sub(top);
  const base=smoothstep(-.006,.008,h.add(shore.r.mul(.008)));
  const roof=smoothstep(-.021,.005,above).oneMinus();
  const wispy=smoothstep(-.157,.304,puffs.add(swirl.a.mul(.537)).add(lift.mul(4.1)));
  const cloud=wispy.mul(roof).mul(base).mul(thickness.mul(.6).add(.4));
  const line=smoothstep(.0011,.0087,abs(above)).oneMinus().mul(wispy);
  // Mist is most luminous when facing the sun. Its lower edge picks
  // up the cooler water colour, even under a layer of warmer air.
  const scatter=swirl.a.mul(.091).add(eddy.x.mul(.057)).add(shore.g.mul(.024)).add(rag.x.mul(.014));
  const amber=mix(vec3(.306,.201,.222),vec3(.739,.279,.127),gold);
  const marine=mix(vec3(.116,.175,.238),vec3(.363,.357,.337),gold);
  const tint=mix(amber,marine,wet).mul(scatter.add(1));
  const shadow=mix(vec3(.131,.111,.163),vec3(.434,.137,.096),gold);
  const edge=mix(vec3(.846,.33,.137),vec3(.479,.533,.592),wet);
  const shade=mix(shadow,marine.mul(.621),wet);
  const silk=shade.mul(puffs.mul(.21).add(1)).add(edge.mul(line).mul(.574));
  const dryAir=mix(tint,sky,smoothstep(-.009,.056,h.add(lift.mul(.293))));
  const air=mix(dryAir,silk,cloud.mul(.729));
  const streamer=smoothstep(-.032,.006,h.add(lift.mul(.39))).mul(smoothstep(.006,.031,h).oneMinus());
  const gleam=swirl.b.mul(.18).add(eddy.a.mul(.39)).add(shore.r.mul(.243)).add(rag.z.mul(.119));
  const streak=mix(vec3(.37,.146,.07),vec3(.164,.189,.21),wet);
  const beam=streak.mul(gleam.add(.191)).mul(streamer).mul(.251);
  const sunlight=smoothstep(.061,.218,abs(angle.sub(.589))).oneMinus();
  const haze=tint.add(beam).add(vec3(.276,.098,.03).mul(sunlight).mul(wet.oneMinus()));
  return {h,air:air.add(beam),haze,scatter};
}
