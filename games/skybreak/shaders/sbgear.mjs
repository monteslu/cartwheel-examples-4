import { material, paint } from './sbride.mjs';

export const name = 'sbgear';
export const params = { ...paint };
export const surface = (context) => material(context, false, true);
