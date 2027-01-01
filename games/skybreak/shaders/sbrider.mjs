import { material, frames, paint } from './sbride.mjs';

export const name = 'sbrider';
export const params = { ...frames, ...paint, jersey: 'float' };
export const surface = (context) => material(context, true, true);
