import { readFileSync } from 'node:fs';
import { ROOT, call } from './lib/romdev.mjs';

export const trace = (name) => readFileSync(ROOT + '/tests/' + name + '.inputs', 'utf8').trim().split('\n').map((row) => {
  const [direction, slide, tuck=1, brake=0] = row.split(' ').map(Number);
  const buttons = tuck ? { south: true } : {};
  if (direction) buttons[direction < 0 ? 'left' : 'right'] = true;
  if (slide) buttons.west = true;
  if (brake) buttons.l = true;
  return buttons;
});
export const race = trace('foreshore');
const cameras = new Set([55, 86, 124, 180, 218, 272, 312, 348, 394]);
export const controls = (i) => cameras.has(i) ? { ...race[i], north:true } : race[i];

// One romdev video capture for the entire input trace. Leave pause,
// application state and all camera changes under controller input.
export async function runMovie(h,path,opening,windows,tail=0,press=controls) {
  const steps=opening.map(({frames,...buttons})=>({frames,input:{ports:[buttons]}}));
  for(let i=0;i<windows;i++) steps.push({frames:6,input:{ports:[press(i)]}});
  if(tail) steps.push({frames:tail,input:{ports:[{}]}});
  const frames=steps.reduce((sum,step)=>sum+step.frames,0);
  const clip=await call('frame',{
    op:'video',frames,steps,path,video:{crf:17,preset:'veryfast',audioKbps:224},
  },h.session,{timeoutMs:840000});
  console.log('film',frames,clip.fileSha256,clip.audio?.peak);
}

// Input windows are absolute and the end is exclusive. A screenshot
// takes no tick. Additional views never change the actual run.
export async function rideTo(h,press,tick,end) {
  let frame=h.frame;
  const entries=[];
  while(tick<end) {
    const n=Math.min(end-tick,6-tick%6);
    const action=press(Math.floor(tick/6));
    const buttons=Object.keys(action);
    if(buttons.length)entries.push({frame,until:frame+n,buttons});
    tick+=n;
    frame+=n;
  }
  if(entries.length)await h.timeline(entries,frame);
  else {
    await call('input',{op:'set',ports:[{}]},h.session);
    await h.step(frame-h.frame);
  }
  return tick;
}
