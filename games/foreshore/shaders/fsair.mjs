// Radiance in linear colour. North is -Z. The disc in the distant sky,
// the sea's glitter, the specular lobe on the road and the rider's rim
// light all follow this same direction through each hairpin.
export const image = { texture:true, filter:'linear', wrap:'repeat', mipmaps:true, srgb:true };
export const random = { ...image, srgb:false };

// Broad reflection from the same cool cloud deck and its lit break
// on the horizon. The front of a helmet can face away from the sun.
export function canopy({ TSL, p }, direction, clear) {
  const { vec3, mix, smoothstep, max, dot, pow } = TSL;
  const height = smoothstep(-.081,.171,direction.y);
  const falloff = smoothstep(.078,.693,direction.y);
  const silver = mix(vec3(.221,.284,.391),vec3(.047,.079,.128),falloff);
  const angle = pow(max(0,dot(p.sun,direction)),34);
  const cloud = silver.add(vec3(.537,.342,.199).mul(angle));
  const reflection = mix(vec3(.037,.047,.065),cloud,height);
  return mix(clear,reflection.add(clear.mul(.119)),p.squall.x);
}

export function air({ TSL, p }, surface, extra = 0) {
  const { positionWorld, cameraPosition, normalize, length, smoothstep, mix, dot, max, vec3, vec4, pow } = TSL;
  const path = positionWorld.sub(cameraPosition).toVar();
  const ray = normalize(path);
  const range = length(path).toVar();
  const angle = max(0, dot(ray, p.sun));
  const gold = pow(angle, 9).toVar();
  const low = mix(vec3(.094,.097,.167), vec3(.391,.18,.109), gold);
  const far = mix(vec3(.214,.147,.186), vec3(.512,.205,.141), gold);
  const veil = mix(low, far, smoothstep(80,315,range));
  const haze = smoothstep(3,467,range).mul(.714).add(smoothstep(2,173,range).mul(.193));
  const warm = vec3(.122,.044,.012).mul(pow(angle,48)).mul(.31);
  const dry = mix(surface.add(extra),veil,haze).add(warm);
  // A lower cool ceiling throws diffuse light into the cut. The
  // silver band below it remains visible through a shaft of rain.
  const silver = mix(vec3(.103,.149,.199), vec3(.259,.253,.247), gold);
  const depth = smoothstep(9,395,range).mul(.55).add(smoothstep(3,131,range).mul(.193));
  const scattering = silver.mul(vec3(.108,.147,.183)).mul(smoothstep(14,191,range));
  const wet = mix(surface.add(extra).mul(vec3(.732,.879,1.051)),silver,depth).add(scattering);
  // The opaque frame stores reciprocal range in its fourth channel.
  // Transparent panels and mirrors override this with coverage.
  const depthCode=TSL.float(.84).div(max(1,range)).oneMinus();
  return { output:vec4(mix(dry,wet,p.squall.x),depthCode) };
}
