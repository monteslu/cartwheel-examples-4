import { material, paint } from './sbride.mjs';

export const name = 'sbgear';
export const params = { ...paint, lacquer: 'float', disc: 'float' };
export const surface = (context) => material(context, false, true);
