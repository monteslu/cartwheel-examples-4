import { image, random, air } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';

export const name = 'fsbank';
export const params = { moss:image, rock:image, grain:random, ...lighting };

export function surface(ctx) {
  const { TSL,p,caster } = ctx;
  if (caster) return {};
  const { vec2,vec3,attribute,positionWorld,cameraPosition,texture,normalize,abs,max,
    min,dot,pow,mix,smoothstep,clamp } = TSL;
  const bank = attribute('bank','vec3');
  const slope = normalize(bank).toVar();
  const ledge = attribute('ledge','vec2');
  const q = positionWorld;
  const st = vec2(q.x.add(q.z.mul(.583)),q.y.sub(q.z.mul(.692)));
  const field = (v) => texture(p.grain,v.div(256)).sub(.5).toVar();
  const zone = field(st.mul(.046));
  const shelf = field(st.mul(.301).add(zone.zx));
  const folds = field(st.mul(.889).add(shelf.zx.mul(.71)));
  const cuts = field(st.mul(3.87).add(folds.yz.mul(.358)));
  const dust = field(st.mul(29.3));

  // Project each face in its own orthonormal frame. A shallow projection
  // charts the larger seams, a second follows the sharper fracture edges.
  const shift = shelf.xw.mul(.109).add(folds.xy.mul(.027)).add(cuts.yz.mul(.004));
  const weights = pow(abs(slope),vec3(4)).toVar();
  const triplanar = (u,v,d) => {
    const stone = (a,b) => texture(p.rock,vec2(a.mul(u).sub(b.mul(v)),a.mul(v).add(b.mul(u))).add(d)).rgb;
    return stone(q.z,q.y).mul(weights.x)
        .add(stone(q.x,q.z).mul(weights.y)).add(stone(q.x,q.y).mul(weights.z))
        .div(dot(weights,vec3(1))).toVar();
  };
  const wall = triplanar(.11,.084,shift);
  const plate = triplanar(.217,-.207,shift.yx.mul(1.311));
  const classMask = smoothstep(-.239,.159,folds.z.add(shelf.r.mul(.867)).add(zone.b.mul(.23)));
  const aggregate = mix(wall,plate,classMask.mul(.696).add(.178)).toVar();
  const fracture = smoothstep(.011,.14,min(aggregate.g,wall.g.mul(1.31)));
  const salt = max(0,plate.r.sub(.249)).mul(classMask.oneMinus());
  const stone = aggregate.mul(fracture.mul(.469).add(.65)).add(salt.mul(.368));

  // Tilted strata and iron-rich rust in the crevices. Variable spacing
  // across different cuts keeps a bench from turning into a contour line.
  const dip = q.y.mul(.383).add(q.z.mul(.109)).sub(q.x.mul(.076))
    .add(zone.z.mul(2.281)).add(shelf.y.mul(.414)).add(folds.g.mul(.097)).add(cuts.r.mul(.028));
  const bed = field(vec2(dip.mul(2.385),q.z.mul(.121).sub(q.x.mul(.112))));
  const fissure = smoothstep(.034,.342,bed.r.mul(.754).add(folds.x.mul(.296)));
  const band = smoothstep(-.211,.376,bed.w.add(zone.y.mul(.343)));
  const grey = vec3(.638,.68,.762).add(shelf.r.mul(.199));
  const ochre = vec3(1.147,.849,.629).add(dust.b.mul(.186));
  const rust = smoothstep(-.192,.338,shelf.a.add(folds.z.mul(.578)).add(zone.y.mul(.691)));
  const tint = mix(grey,ochre,rust).mul(band.mul(.387).add(.812));
  const outcrop = stone.mul(tint).mul(fissure.mul(.374).oneMinus());

  // Ground cover follows slope and collects beside wet channels. Orange
  // and silver lichens colonise the exposed faces above the grass line.
  const turf = texture(p.moss,q.xz.mul(.41).add(q.y.mul(.228)).add(shift)).rgb;
  const mat = texture(p.moss,vec2(q.z.add(q.x.mul(.38)),q.x.sub(q.z.mul(.38)))
    .mul(.683).add(q.y.mul(.17)).add(shelf.xy.mul(.451))).rgb;
  const meadow = mix(turf,mat,smoothstep(-.321,.271,folds.b)).mul(vec3(.961,.621,.48));
  const plot = slope.y.add(folds.x.mul(.373)).add(shelf.z.mul(.464)).add(cuts.w.mul(.167));
  const living = smoothstep(.49,.874,plot).mul(smoothstep(.148,.821,ledge.x));
  const moss = smoothstep(.25,.413,cuts.g.add(dust.r.mul(.46)).add(folds.x.mul(.51)))
    .mul(smoothstep(.007,.263,shelf.w.add(slope.y.mul(.31))));
  const lichens = mix(vec3(.274,.117,.019),vec3(.348,.38,.264),smoothstep(-.161,.207,shelf.r));
  const rock = mix(outcrop,lichens,moss.mul(.372));
  const cover = mix(rock,meadow.mul(shelf.b.mul(.67).add(.813)),living);
  const pebbles = mix(vec3(.081,.071,.066),vec3(.253,.232,.217),smoothstep(-.234,.355,dust.x));
  const earth = mix(pebbles,cover,smoothstep(.029,.719,ledge.x.add(cuts.z.mul(.193))));

  const relief = folds.xyz.mul(.171).add(cuts.xyz.mul(.319)).add(dust.xyz.mul(.31));
  const N = normalize(slope.add(relief));
  const shade = smoothstep(-.331,.43,folds.w.add(slope.y.mul(.427)).add(cuts.r.mul(.223)));
  const eye = normalize(cameraPosition.sub(positionWorld));
  const beam = sunlight(ctx,.035);
  const sky = mix(vec3(.14,.144,.194),vec3(.417,.536,.719),slope.y.mul(.5).add(.5));
  const sun = max(0,dot(N,p.sun)).mul(beam);
  const sheen = pow(max(0,dot(N,normalize(eye.add(p.sun)))),29).mul(.064).mul(living.oneMinus());
  const sea = smoothstep(-138,-131,q.y);
  const spray = vec3(1,.512,.28).mul(sheen).mul(beam);
  const lit = earth.mul(sky.add(vec3(1.641,.821,.397).mul(sun)))
    .mul(shade.mul(.362).add(.638)).mul(ledge.y);
  // Below the bridge, laps of cooled rock are exposed in an eroded
  // cross section. Broad seams stay legible at the far side of the gap.
  const gorge = smoothstep(192,206,ledge.x);
  const slabs = field(vec2(q.y.mul(.317).add(q.x.mul(.073)).add(q.z.mul(.051))
    .add(zone.b.mul(1.8)).add(shelf.r.mul(.52)),q.x.mul(.053).sub(q.z.mul(.086))));
  const cut = field(vec2(q.x.mul(.216).add(q.z.mul(.171)).add(q.y.mul(.044)),
    q.y.mul(.083).add(slabs.a.mul(.117))));
  const tintRock = mix(vec3(.46,.562,.647),vec3(1.611,1.23,.944),
    smoothstep(-.309,.361,slabs.b.add(cut.z.mul(.71))));
  const rim = smoothstep(-.18,.348,cut.b.add(slabs.g.mul(.47))).mul(.58).add(.697);
  const gorgeWall = lit.mul(tintRock).mul(rim);
  const rockLight=mix(lit,gorgeWall,gorge).mul(sea.mul(.581).add(.419)).add(spray);
  // The waterline is independent of the distant terrain tessellation.
  // A broken band of surf surges up the rock with each successive wave.
  const heave=TSL.sin(p.squall.y.mul(1.63).add(q.x.mul(.114)).add(q.z.mul(.238))
    .add(zone.x.mul(5.83)).add(shelf.w.mul(1.294)));
  const crest=heave.mul(.593).add(folds.b.mul(.692)).add(.19);
  const height=q.y.add(138).sub(crest);
  const white=smoothstep(-.193,.315,folds.x.add(cuts.w.mul(.587)).add(shelf.r.mul(.507)));
  const foam=vec3(.293,.451,.477).mul(white.mul(.79).add(.531));
  const wash=smoothstep(.083,2.68,height.add(shelf.a.mul(1.311)).add(folds.g.mul(.754))).oneMinus();
  const finish=TSL.Fn(()=>{
    const color=air(ctx,mix(rockLight,foam,wash)).output.toVar();
    TSL.If(height.lessThan(0),()=>{ TSL.Discard(); });
    return color;
  });
  return {output:finish()};
}
