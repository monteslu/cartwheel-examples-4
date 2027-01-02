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
  const pearl = mix(mix(base, jade, smoothstep(4, 5, earned)), film, smoothstep(5, 6, earned));
  // A yellow interference layer over deep red metallic enamel. The
  // near-grazing band is brightest along the top of the down tube.
  const fire = mix(vec3(1.21, 0.069, 0.009), vec3(1.55, 0.81, 0.039), smoothstep(0.24, 0.93, hue));
  const solar = mix(fire, vec3(1.68, 1.37, 0.65), smoothstep(0.73, 1, hue).mul(0.74));
  // Fluorescent chartreuse faces with a thin cyan return around
  // the curved edges of the bar, chainstays and the head tube.
  const citrus = mix(vec3(0.012, 0.74, 0.89), vec3(0.33, 1.12, 0.025), smoothstep(0.09, 0.39, hue));
  const volt = mix(citrus, vec3(1.24, 1.43, 0.05), smoothstep(0.46, 0.83, hue));
  return mix(mix(pearl, solar, smoothstep(6, 7, earned)), volt, smoothstep(7, 8, earned));
}

// Match the helmet clear coat to the inlays on both handlebars. The
// view through the visor and the outside cameras use the same widths.
export function trophyFinish(TSL, rank, cosine) {
  const { mix, vec3, abs, smoothstep } = TSL;
  const gold = smoothstep(1, 2, rank);
  const pearl = smoothstep(2, 3, rank);
  const face = smoothstep(.16, .92, abs(cosine));
  const foil = mix(vec3(.54, .105, .78), vec3(.018, .85, .71), face);
  const crown = mix(mix(vec3(.94, 1.12, 1.38), vec3(1.52, .71, .044), gold), foil, pearl);
  const tape = mix(mix(vec3(.018, .19, .46), vec3(.022, .027, .035), gold),
    vec3(.97, 1.08, .99), pearl);
  return { crown, tape };
}

export function trophyBands(TSL, rank, local) {
  const { abs, smoothstep } = TSL;
  const x = abs(local.x).add(local.y.mul(.58));
  const stripe = (centre, width, level) =>
    smoothstep(width, width + .0015, abs(x.sub(centre))).oneMinus().mul(smoothstep(level - 1, level, rank));
  return stripe(.076, .011, 1).add(stripe(.099, .006, 2)).add(stripe(.115, .004, 3));
}
