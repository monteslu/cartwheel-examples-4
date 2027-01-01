// A dedicated variant keeps cartography off the other six descents.
import { paintCrag, params as land } from './sbcrag.mjs';
export const name = 'sbcrown';
export const params = { ...land, paths: { texture: true, wrap: 'clamp', filter: 'linear', mipmaps: true } };
export function surface(ctx) { return paintCrag(ctx, true); }
