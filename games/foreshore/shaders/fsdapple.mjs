import { image, random } from './fsair.mjs';
import { params as shadow, surface as depth } from './fsshadow.mjs';
import { frondCoverage, sway } from './fswind.mjs';

export const name = 'fsdapple';
export const params = { atlas:image, grain:random, ...shadow, squall:'vec2' };

// Shadow the branch and each of its sprays through the same cutout as
// the colour pass. In particular a whole card never darkens the asphalt.
export function surface(ctx) {
  const { TSL,p,caster } = ctx;
  const position=sway(ctx);
  if (caster) return {position};
  const { attribute,texture,Fn,If,Discard } = TSL;
  const write = Fn(() => {
    const uv = attribute('spray','vec2');
    const alpha = frondCoverage(TSL,p,uv,texture(p.atlas,uv).a);
    If(alpha.lessThan(.368),() => { Discard(); });
    return depth(ctx).output;
  });
  return { position, output:write() };
}
