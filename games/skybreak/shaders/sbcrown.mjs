// A dedicated variant keeps cartography off the other six descents.
import { paintCrag, params as land } from './sbcrag.mjs';
export const name = 'sbcrown';
const map = { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true };
export const params = { ...land, paths: map, shade: map, mapBox: 'vec4', air: map };
export function surface(ctx) { return paintCrag(ctx, true); }
