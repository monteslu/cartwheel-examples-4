// Radiance in linear colour. North is -Z. The disc in the distant sky,
// the sea's glitter, the specular lobe on the road and the rider's rim
// light all follow this same direction through each hairpin.
export const image = { texture:true, filter:'linear', wrap:'repeat', mipmaps:true, srgb:true };
export const random = { ...image, srgb:false };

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
  return { output:vec4(mix(surface.add(extra),veil,haze).add(warm),1) };
}
