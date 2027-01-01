import { ghost, tint } from './sbghost.mjs';
export const name = 'sbgwheel';
export const params = tint;
export const surface = ctx => ghost(ctx, false);
