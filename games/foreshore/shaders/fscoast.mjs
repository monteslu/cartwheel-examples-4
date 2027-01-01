import { image, random } from './fsair.mjs';
export const name = 'fscoast';
export const params = { panorama:image, grain:random, sun:'vec3', seconds:'float',
  reflection:{texture:true,wrap:'clamp',filter:'linear',mipmaps:false}, horizon:'vec2' };

// The sea is a horizontal plane 138 m below the summit. Intersect it
// per ray so even the furthest silver glints stay in their proper place
// as the descent loses more than 110 m. The sky uses angular coordinates.
export function surface({ TSL, p, caster }) {
  if (caster) return {};
  const { vec2, vec3, vec4, atan, max, min, mix, clamp, length, texture,
    positionWorld, cameraPosition, normalize, dot, pow, smoothstep, abs } = TSL;
  const ray = normalize(positionWorld.sub(cameraPosition)).toVar();
  const angle = atan(ray.x, ray.z.negate());
  const elevation = atan(ray.y, max(.00001, length(ray.xz)));
  const forward = clamp(angle.mul(.298).add(.54), .001, .999);
  // The rearward view from the road has a cool afterglow. Keep the
  // solar disc in its one true direction through the side camera sweep.
  const v = clamp(elevation.mul(-.529).add(.575), .001, .575);
  const front = texture(p.panorama, vec2(forward,v)).rgb;
  const rear = texture(p.panorama,vec2(ray.x.mul(.225).add(.31),v.mul(.817))).rgb;
  const violet = mix(vec3(.351,.147,.151),vec3(.079,.096,.174),smoothstep(-.028,.522,ray.y));
  const twilight = mix(violet,rear.mul(vec3(.669,.542,.692)),smoothstep(-.01,.231,ray.y).mul(.626));
  const clouds = mix(front,twilight,smoothstep(-.177,.42,ray.z));
  const halo = max(0, dot(p.sun,ray)).toVar();
  const golden = pow(halo,10);
  const light = vec3(1,.48,.16);
  const corona = light.mul(pow(halo,343)).mul(.23).add(light.mul(pow(halo,2670)).mul(.48));
  const sky = clouds.mul(vec3(1,.972,.942)).add(corona);

  const range = min(8400, cameraPosition.y.add(138).div(max(.002,ray.y.negate())));
  const q = cameraPosition.xz.add(ray.xz.mul(range)).toVar();
  const field = (st) => texture(p.grain, st.div(256)).sub(.5).toVar();
  const t = p.seconds;
  const drift = vec2(t.mul(.81),t.mul(-.37));
  const bays = field(q.mul(.044).add(drift.mul(.039)));
  const axis = vec2(q.x.mul(.72).add(q.y.mul(.37)), q.y.mul(.89).sub(q.x.mul(.47)));
  const wake = field(axis.mul(vec2(.11,.41)).add(drift).add(bays.yw.mul(1.6)));
  const ripple = field(axis.mul(vec2(.29,1.53)).add(vec2(t.mul(.43),t.mul(2.86))).add(wake.xy));
  const chop = field(q.mul(vec2(1.68,6.3)).add(drift.yx.mul(4.3)).add(ripple.zw));
  const slope = wake.xw.mul(.264).add(ripple.yz.mul(.29)).add(chop.yx.mul(.24));
  const N = normalize(vec3(slope.x,1,slope.y)).toVar();
  const half = normalize(p.sun.sub(ray));
  const spec = max(0,dot(N,half)).toVar();
  const broad = pow(spec,42).mul(.32);
  const flash = pow(spec,616).mul(3.1);
  const flicker = wake.z.mul(.32).add(ripple.r.mul(.42)).add(chop.z.mul(.46)).add(bays.g.mul(.24));
  const rim = pow(clamp(ray.y.add(1),0,1),2);
  const glass = mix(vec3(.016,.061,.093), vec3(.111,.112,.169), rim);
  const reflected = mix(glass,vec3(.38,.143,.093),golden.mul(rim));
  const glint = light.mul(broad.add(flash)).mul(smoothstep(-.08,-.016,ray.y).mul(.3).add(.7));
  const stripe = angle.sub(.589).add(wake.y.mul(.061)).add(ripple.w.mul(.052)).add(chop.r.mul(.076));
  const sheen = smoothstep(.029,.288,abs(stripe)).oneMinus().mul(smoothstep(-.51,.42,flicker));
  const shortWave = smoothstep(.36,.56,abs(wake.g.add(ripple.x.mul(.85)).add(chop.b.mul(.62))));
  const copper = light.mul(sheen).mul(shortWave.mul(1.95).add(.54));
  const water = copper.add(reflected.mul(flicker.mul(2.1).add(1)).add(glint));
  // A camera at the mirrored eye projects the actual town, breakwater
  // and sailboats. Short, anisotropic ripples break the reflected image
  // vertically while preserving the contact at each hull.
  const east = dot(ray.xz,p.horizon);
  const north = ray.x.mul(p.horizon.y).sub(ray.z.mul(p.horizon.x));
  const along = north.sub(ray.y.mul(.312)).mul(.954618).toVar();
  const up = north.mul(.312).add(ray.y).mul(.954618);
  const plane=vec2(east.mul(.331761),up.mul(.663522)).div(max(.028,along)).toVar();
  const limit=smoothstep(.381,.499,max(abs(plane.x),abs(plane.y))).oneMinus();
  const clip=limit.mul(smoothstep(.19,.31,along)).mul(smoothstep(-.087,-.004,ray.y).oneMinus());
  const wave = slope.mul(vec2(.013,.061)).add(wake.xz.mul(vec2(.0017,.009)));
  const uv = plane.add(.5).add(wave).toVar();
  const returnLight = texture(p.reflection,uv).mul(.656)
    .add(texture(p.reflection,uv.add(vec2(.00091,.00316))).mul(.18))
    .add(texture(p.reflection,uv.sub(vec2(.00088,.00293))).mul(.164)).toVar();
  const silver = returnLight.rgb.mul(vec3(.902,.823,.827));
  const strength=clip.mul(.719);
  const harbour=water.mul(strength.mul(returnLight.a).oneMinus()).add(silver.mul(strength));
  const mist = mix(vec3(.191,.154,.197),vec3(.521,.214,.136),golden);
  // At grazing angles the capped water intersection becomes a curtain
  // of vertical streaks. All detail merges into the air before the cap.
  const ocean = mix(harbour,mist,smoothstep(840,7430,range));
  return { output: vec4(mix(ocean,sky,smoothstep(-.006,0,ray.y)),1) };
}
