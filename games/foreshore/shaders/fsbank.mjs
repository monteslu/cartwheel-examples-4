import { image,random,air } from './fsair.mjs';
import { sunlight,lighting } from './fsshadow.mjs';

export const name = 'fsbank';
export const params = { moss:image, rock:image, grain:random, ...lighting };

export function surface(ctx) {
  const { TSL,p,caster } = ctx;
  if(caster)return {};
  const { vec2,vec3,attribute,positionWorld,cameraPosition,texture,normalize,abs,max,
    dot,pow,mix,smoothstep,clamp } = TSL;
  const bank = attribute('bank','vec3');
  const slope = normalize(bank).toVar();
  const ledge = attribute('ledge','vec2');
  const q = positionWorld;
  const st = vec2(q.x.add(q.z.mul(.311)),q.y.sub(q.z.mul(.583)));
  const field = (v) => texture(p.grain,v.div(256)).sub(.5).toVar();
  const shelf = field(st.mul(.267));
  const folds = field(st.mul(.913).add(shelf.zx.mul(.78)));
  const cuts = field(st.mul(3.87).add(folds.yz.mul(.43)));
  const dust = field(st.mul(29.3));
  const shift = shelf.xw.mul(.23).add(folds.xy.mul(.049)).add(cuts.yz.mul(.006));
  // Project two orientations of the stone at unrelated scales on all
  // three faces. Lichen collects on upward shelves between the bands.
  const u = q.x.mul(.41).sub(q.z.mul(.26)).add(q.y.mul(.19));
  const v = q.y.mul(-.434).sub(q.x.mul(.051)).sub(q.z.mul(.097));
  const stone = (z) => texture(p.rock,z.add(shift)).rgb;
  const wx = pow(abs(slope.x),3), wy=pow(abs(slope.y),3), wz=pow(abs(slope.z),3);
  const wall = stone(vec2(q.z.mul(.25).sub(q.y.mul(.143)),q.y.mul(.25).add(q.z.mul(.143))));
  const top = stone(q.xz.mul(.158).add(q.zx.mul(vec2(.081,-.081))));
  const outcrop = stone(q.xy.mul(vec2(-.212,.168)));
  const rock = wall.mul(wx).add(top.mul(wy)).add(outcrop.mul(wz)).div(wx.add(wy).add(wz));
  const veins = stone(vec2(u,v));
  const chunk = mix(rock,veins,smoothstep(-.38,.32,folds.z.add(shelf.r.mul(.83))).mul(.74));
  const turf = texture(p.moss,q.xz.mul(.54).add(q.y.mul(.316)).add(shift)).rgb;
  const mat = texture(p.moss,vec2(v.sub(u.mul(.44)),u.add(v.mul(.44))).mul(2).add(shelf.xy)).rgb;
  const meadow = mix(turf,mat,smoothstep(-.35,.41,folds.b));
  const plot = slope.y.add(folds.x.mul(.428)).add(shelf.z.mul(.42)).add(cuts.w.mul(.164));
  const living = smoothstep(.625,.924,plot).mul(smoothstep(.086,.853,ledge.x));
  const grey = vec3(.68,.573,.477).add(shelf.r.mul(.17));
  const ochre = vec3(.891,.647,.458).add(dust.b.mul(.17));
  const stoneTint = mix(grey,ochre,smoothstep(-.21,.35,shelf.a.add(folds.z.mul(.54))));
  const mossTint = vec3(.982,.598,.56).mul(shelf.b.mul(.67).add(.88));
  const blend = mix(chunk.mul(stoneTint),meadow.mul(mossTint),living);
  const pebbles = mix(vec3(.114,.086,.066),vec3(.267,.247,.221),smoothstep(-.19,.296,dust.x));
  const earth = mix(pebbles,blend,smoothstep(.063,.752,ledge.x.add(cuts.z.mul(.194))));
  const vein = abs(q.y.mul(2.114).sub(q.z.mul(.43)).add(folds.w).add(cuts.x.mul(.31)).fract().sub(.5));
  const seam = smoothstep(.008,.145,vein).oneMinus().mul(smoothstep(.0,.35,shelf.y));
  const cut = folds.y.mul(.19).add(cuts.g.mul(.21)).add(1).sub(seam.mul(.33));
  const base = earth.mul(cut);
  const relief = folds.xyz.mul(.192).add(cuts.xyz.mul(.31)).add(dust.xyz.mul(.22));
  const N = normalize(slope.add(relief));
  const shade = smoothstep(-.26,.39,folds.w.add(bank.y.mul(.43)).add(cuts.r.mul(.21)));
  const eye = normalize(cameraPosition.sub(positionWorld));
  const beam = sunlight(ctx,.041);
  const sky = mix(vec3(.16,.137,.162),vec3(.454,.511,.689),slope.y.mul(.5).add(.5));
  const sun = max(0,dot(N,p.sun)).mul(beam);
  const sheen = pow(max(0,dot(N,normalize(eye.add(p.sun)))),31).mul(.059).mul(living.oneMinus());
  const salt = smoothstep(-138,-131,q.y);
  const spray = vec3(1,.515,.241).mul(sheen).mul(beam);
  const lit = base.mul(sky.add(vec3(1.29,.569,.214).mul(sun))).mul(shade.mul(.39).add(.61));
  return air(ctx,lit.mul(salt.mul(.58).add(.42)).add(spray));
}
