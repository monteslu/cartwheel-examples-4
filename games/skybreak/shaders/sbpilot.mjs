import { covered } from './sbsample.mjs';
import { enamel, trophyBands, trophyFinish } from './sbenamel.mjs';
// The brake lever pivots at the master cylinder. The index knuckle
// flexes with it. The long hydraulic hoses flex under fork compression.
import { spatter } from './sbspatter.mjs';
export const name = 'sbpilot';
export const params = {
  sun: 'vec3', sky: 'vec3', beam: 'vec3', pressure: 'vec4', lacquer: 'float', clay: 'float', trophy: 'float',
  grain: { texture: true, wrap: 'repeat', filter: 'linear', mipmaps: true },
};

export function surface({ TSL, p, base, caster }) {
  if (caster) return {};
  const { vec2, vec3, vec4, attribute, cameraPosition, positionWorld, normalize,
    modelWorldMatrix, mix, dot, clamp, smoothstep, max, pow, abs, texture, sin } = TSL;
  const rest = base.position;
  const flex = attribute('flex', 'vec4');
  const pull = mix(p.pressure.x, p.pressure.y, smoothstep(-.12, .12, rest.x));
  const position = rest.add(flex.xyz.mul(pull)).add(vec3(0, flex.w.mul(p.pressure.z), 0));
  const axis = attribute('facet', 'vec3');
  const hinge = smoothstep(0, .008, abs(flex.z)).mul(pull).mul(.256)
    .mul(smoothstep(-.05, .05, rest.x).mul(2).sub(1));
  const bend = vec3(axis.x.sub(axis.z.mul(hinge)), axis.y, axis.z.add(axis.x.mul(hinge)));
  const n = normalize(covered(TSL, modelWorldMatrix.mul(vec4(bend, 0)).xyz));
  const view = normalize(cameraPosition.sub(positionWorld)).toVar();
  const finish = covered(TSL, attribute('polish', 'vec4'));
  const gloss = finish.x, metal = finish.y, soft = finish.z, air = finish.w;
  // The coordinates stay on the grip and glove when the levers move.
  const sample = covered(TSL, vec2(rest.x.add(rest.y.mul(.42)), rest.z.sub(rest.y.mul(.91))));
  const mask = normalize(covered(TSL, axis));
  const weights = mask.mul(mask).toVar();
  const local = covered(TSL, rest);
  const grit = (scale) => {
    const coord = local.mul(scale);
    const side = texture(p.grain, coord.yz).mul(weights.x);
    const upper = texture(p.grain, coord.xz).mul(weights.y);
    const front = texture(p.grain, coord.xy).mul(weights.z);
    return side.add(upper).add(front).sub(.5).toVar();
  };
  const detail = grit(4.92);
  const grain = grit(2.59);
  const carbon = smoothstep(.36, .46, gloss).mul(smoothstep(.53, .62, gloss).oneMinus());
  const weave = sin(sample.x.add(sample.y).mul(2060)).mul(sin(sample.x.sub(sample.y).mul(1850)));
  const thread = weave.mul(carbon).mul(.26);
  const scuff = smoothstep(.24, .46, grain.x.add(detail.w.mul(.31)));
  // In soft parts the metal channel identifies the dyed panel.
  // Weave in object space so the threads stay under the same seam.
  const cloth = smoothstep(.83, .96, soft);
  const panel = smoothstep(.076, .09, metal).mul(smoothstep(.109, .126, metal).oneMinus()).mul(cloth);
  const red = vec3(.434, .011, .026);
  const gold = vec3(.693, .339, .019);
  const yarn = mix(red, gold, smoothstep(1, 2, p.pressure.w));
  const dyed = mix(covered(TSL, attribute('pigment', 'vec3')), yarn, panel.mul(smoothstep(0, 1, p.pressure.w)));
  const twill = sample.x.mul(2813).add(sample.y.mul(1426)).add(grain.b.mul(.7));
  const visible = smoothstep(1.12, 3.1, TSL.fwidth(twill)).oneMinus();
  const knit = sin(twill).mul(cloth).mul(visible).mul(.093);
  const rough = mix(.042, .18, soft).mul(gloss.mul(.6).oneMinus());
  const normal = normalize(n.add(detail.xyz.mul(rough)).add(grain.zxy.mul(rough.mul(.48)))).toVar();
  const top = normal.y.mul(.5).add(.5);
  const env = mix(vec3(.18, .163, .097), p.sky, top);
  const direct = max(0, dot(normal, p.sun));
  const broad = dot(normal, normalize(p.sun.add(view)));
  const spec = pow(max(0, broad), gloss.mul(gloss).mul(158).add(13)).mul(gloss.mul(1.25).add(.032));
  const fresnel = pow(clamp(abs(dot(normal, view)).oneMinus(), 0, 1), 4);
  const mirror = normal.mul(dot(normal, view).mul(2)).sub(view);
  const skyline = smoothstep(-.12, .155, mirror.y);
  const reflection = mix(vec3(.038, .036, .019), mix(p.sky, vec3(.32, .312, .30), .67), skyline);
  const sheen = mix(.01, .123, metal).add(gloss.mul(.079)).add(fresnel.mul(.59));
  const fleck = detail.r.mul(.45).add(grain.g.mul(.29)).add(thread).add(knit);
  // Fine dust gathers in creases in the fabric and at the edges of
  // the metalwork. Oil and wear leave a tighter line of reflected sky.
  const dry = smoothstep(.116, .486, grain.b.add(.24).mul(detail.z.add(.68))).mul(.23);
  const dirt = vec3(.134, .088, .047).mul(dry).mul(soft.add(.16));
  const grainLine = pow(max(0, mirror.y.sub(.23).abs().mul(3.95).oneMinus()), 3);
  const clearCoat = grainLine.mul(gloss).mul(air).mul(.088);
  // Carbon remains visible through a thin tinted coat. The clamp,
  // hoses, lettering, brake levers and glove use their own materials.
  const tube = carbon.mul(smoothstep(2,3,p.lacquer)).mul(smoothstep(.12,.22,soft).oneMinus());
  const finishTint = enamel(TSL,p.lacquer,dot(view,normal),normal.y);
  const reach = abs(covered(TSL, rest.x));
  const strip = smoothstep(.043,.048,reach).mul(smoothstep(.18,.207,reach).oneMinus());
  const tint = finishTint.mul(strip.mul(.32).add(.1));
  const baseCoat = mix(dyed,dyed.mul(.31).add(tint),tube);
  const inlay = trophyFinish(TSL,p.trophy,dot(normal,view)).crown;
  const rings = trophyBands(TSL, p.trophy, covered(TSL, rest));
  const coating = mix(baseCoat, inlay, rings.mul(carbon).mul(smoothstep(.13,.18,metal)));
  const pigment = coating.mul(fleck.add(1)).add(scuff.mul(.027)).add(dirt.mul(.76));
  const rim = p.sky.mul(.169).add(p.beam.mul(.046).mul(direct)).mul(cloth).mul(fresnel);
  const light = env.add(p.beam.mul(direct).mul(air));
  const shine = p.beam.mul(spec).mul(air).mul(1.26).add(reflection.mul(sheen));
  const color = pigment.mul(light).add(rim).add(shine.mul(soft.mul(.74).oneMinus()).add(clearCoat)).mul(air);
  // Zero marks bike coverage in the lens pass. Depth is still opaque.
  const wet = spatter(TSL, p, local, color, light, shine.add(env.mul(.6)), .91);
  return { position, output: vec4(wet, 0) };
}
