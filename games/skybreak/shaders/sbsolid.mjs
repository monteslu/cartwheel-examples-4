import { material, light } from './sbride.mjs';

export const name = 'sbsolid';
export const params = { ...light };
export const surface = (context) => material(context, false, false);
