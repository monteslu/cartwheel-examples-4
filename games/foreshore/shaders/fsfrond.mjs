import { image, random, air } from './fsair.mjs';
import { sunlight, lighting } from './fsshadow.mjs';

export const name = 'fsfrond';
export const params = { atlas:image, grain:random, ...lighting, haze:'float' };

export function surface(ctx) {
  const { TSL,p,caster } = ctx;
  if (caster) return {};
  const { vec2,vec3,attribute,texture,normalize,Fn,If,Discard,mix,smoothstep,
    positionWorld,cameraPosition,dot,pow,max } = TSL;
  const finish = Fn(() => {
    const light = attribute('larch','vec3');
    const uv = attribute('spray','vec2');
    const leaves = texture(p.atlas,uv).toVar();
    const trunk = smoothstep(1,1.91,uv.x);
    const bark = vec2(uv.x.mul(33.7),uv.y.mul(1.94));
    const cedar = texture(p.grain,bark.div(256)).toVar();
    const fibre = texture(p.grain,bark.mul(4.3).add(cedar.yz).div(256)).toVar();
    const ridges = cedar.x.mul(.667).add(fibre.z.mul(.507));
    const wood = mix(vec3(.042,.023,.019),vec3(.431,.348,.279),ridges.mul(ridges));
    const dye = mix(leaves.rgb,wood,trunk);
    const beam = sunlight(ctx,.055);
    const look = normalize(positionWorld.sub(cameraPosition));
    const glow = pow(max(0,dot(look,p.sun)),6).mul(.501).mul(trunk.oneMinus());
    const bounce = vec3(.389,.482,.637).mul(light.x);
    const warmth = vec3(2.18,1.11,.417).mul(beam).mul(light.y.add(glow));
    const autumn = vec3(light.z,1,light.z.mul(-.478).add(1.371));
    const surface = dye.mul(bounce.add(warmth)).mul(autumn);
    const color = air(ctx,surface).output.toVar();
    If(leaves.a.add(trunk).lessThan(.368),() => { Discard(); });
    return TSL.vec4(color.rgb,p.haze);
  });
  return { output:finish() };
}
