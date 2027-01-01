import { material, frames, light } from './sbride.mjs';

export const name = 'sbform';
export const params = { ...frames, ...light };
export const surface = (context) => material(context, true, false);
