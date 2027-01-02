import { image, random, air } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';
import { frondCoverage, sway } from './fswind.mjs';

export const name = 'fsfrond';
export const params = { atlas:image, grain:random, ...lighting, haze:'float' };

export function surface(ctx) {
  const { TSL,p,caster } = ctx;
  const position=sway(ctx);
  if (caster) return {position};
  const { vec2,vec3,attribute,texture,normalize,Fn,If,Discard,mix,smoothstep,
    positionWorld,cameraPosition,dot,pow,max } = TSL;
  const finish = Fn(() => {
    const light = attribute('larch','vec3');
    const uv = attribute('spray','vec2');
    const leaves = texture(p.atlas,uv).toVar();
    const solid = smoothstep(1.003,1.07,uv.x);
    const trunk = smoothstep(1.96,1.99,uv.x);
    // Ground bark texture in the actual trunk, keeping small scars,
    // long cracks and grey lichen independent of the ring seams.
    const pos=positionWorld;
    const growth=texture(p.grain,vec2(pos.z.mul(.697).add(pos.x.mul(.626)),
      pos.y.mul(.838).add(pos.x.mul(.223))).div(256));
    const bark = vec2(pos.x.mul(17.28).add(pos.z.mul(26.81)).add(growth.b.mul(2.77)),
      pos.y.mul(3.61).add(pos.x.mul(1.521)).add(growth.w.mul(1.113)));
    const cedar = texture(p.grain,bark.div(256)).toVar();
    const fibre = texture(p.grain,bark.mul(vec2(2.56,3.119)).add(cedar.yz.mul(1.322)).div(256)).toVar();
    const ridges = cedar.x.mul(.446).add(fibre.z.mul(.737));
    const moss=texture(p.grain,positionWorld.xz.mul(.0161).add(positionWorld.y.mul(.0087)));
    const chip=texture(p.grain,bark.mul(vec2(5.61,11.13)).add(fibre.zy.mul(1.34)).div(256));
    const furrow=smoothstep(.262,.837,ridges).mul(fibre.x.mul(.561).add(.349));
    const bleached=mix(vec3(.243,.136,.071),vec3(.201,.177,.142),moss.y);
    const fibreLight=chip.x.mul(.649).add(fibre.w.mul(.46)).add(.481);
    const varnish=mix(vec3(.019,.014,.01),bleached,furrow.mul(fibreLight));
    const lichen=smoothstep(.68,.864,moss.y.mul(.413).add(growth.r.mul(.314))
      .add(chip.w.mul(.166)).add(cedar.g.mul(.138)));
    const wood=mix(varnish,vec3(.262,.319,.171).mul(fibreLight),lichen);
    const green=mix(vec3(.027,.061,.009),vec3(.157,.214,.052),smoothstep(.16,.78,uv.y));
    const straw=mix(vec3(.186,.083,.023),vec3(.478,.292,.114),smoothstep(.18,.9,uv.y));
    const blades=mix(green,straw,smoothstep(1.179,1.537,uv.x));
    const leaf = mix(vec3(.031,.073,.012),vec3(.111,.194,.046),smoothstep(1.76,1.89,uv.x));
    const shine = smoothstep(1.908,1.951,uv.x).mul(.091);
    const scrub = mix(blades,leaf.add(shine),smoothstep(1.71,1.761,uv.x));
    const dye = mix(leaves.rgb,mix(scrub,wood,trunk),solid);
    const beam = sunlight(ctx,.055);
    const look = normalize(positionWorld.sub(cameraPosition));
    const glow = pow(max(0,dot(look,p.sun)),6).mul(.501).mul(trunk.oneMinus());
    const bounce = vec3(.389,.482,.637).mul(light.x);
    const warmth = vec3(2.18,1.11,.417).mul(beam).mul(light.y.add(glow));
    const autumn = vec3(light.z,1,light.z.mul(-.478).add(1.371));
    const dappling=mix(vec3(.683,.612,.732),vec3(1.287,1.122,.841),moss.x);
    const surface = dye.mul(bounce.add(warmth)).mul(autumn).mul(dappling);
    const color = air(ctx,surface).output.toVar();
    If(frondCoverage(TSL,p,uv,leaves.a).lessThan(.368),() => { Discard(); });
    return TSL.vec4(color.rgb,TSL.select(p.haze.greaterThanEqual(.999),color.a,p.haze));
  });
  return { position, output:finish() };
}
