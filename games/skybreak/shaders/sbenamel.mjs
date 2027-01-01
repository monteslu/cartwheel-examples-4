// The handlebar and main triangle come out of the same paint booth.
// A clear coat changes the hue of the Aurora flakes at a grazing angle.
export function enamel(TSL, earned, cosine, lift) {
  const { mix, vec3, abs, smoothstep } = TSL;
  const silver = vec3(0.724, 0.75, 0.761);
  const glacier = vec3(0.052, 0.457, 0.932);
  const jade = vec3(0.019, 0.71, 0.443);
  const hue = smoothstep(0.19, 0.91, abs(cosine).add(lift.mul(0.117)));
  const polar = mix(vec3(0.879, 0.053, 0.293), vec3(0.302, 0.062, 0.97), smoothstep(0.08, 0.55, hue));
  const film = mix(polar, vec3(0.057, 0.904, 0.979), smoothstep(0.42, 0.93, hue));
  const base = mix(silver, glacier, smoothstep(3, 4, earned));
  return mix(mix(base, jade, smoothstep(4, 5, earned)), film, smoothstep(5, 6, earned));
}
