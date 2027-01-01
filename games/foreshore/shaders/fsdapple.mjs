import { image } from './fsair.mjs';
import { params as shadow, surface as depth } from './fsshadow.mjs';

export const name = 'fsdapple';
export const params = { atlas:image,...shadow };

// Shadow the branch and each of its sprays through the same cutout as
// the colour pass. In particular a whole card never darkens the asphalt.
export function surface(ctx) {
  const { TSL,p,caster } = ctx;
  if (caster) return {};
  const { attribute,texture,Fn,If,Discard,smoothstep } = TSL;
  const write = Fn(() => {
    const uv = attribute('spray','vec2');
    const alpha = texture(p.atlas,uv).a.add(smoothstep(1,1.91,uv.x));
    If(alpha.lessThan(.368),() => { Discard(); });
    return depth(ctx).output;
  });
  return { output:write() };
}
