// A spoke, leaf or seam can cover just one corner of a pixel. Interpolate
// colour and surface data at a covered point. At the pixel centre the
// hardware could extrapolate far past a thin triangle, even below black.
// Keep screen-space derivatives of the original world plane independent.
export function covered(TSL, value) {
  return TSL.varying(value).setInterpolation('perspective', 'centroid');
}

// The resolved frame has one channel beside HDR colour. During a ride
// store reciprocal range there, keeping zero for the goggles and grips
// and one for distant scenery and other riders. The long lens needs its
// own circle of confusion only while the bike is stopped.
export function trailRange(TSL, distance, focus) {
  const { smoothstep, mix, max } = TSL;
  const inverse = max(1.25, distance).reciprocal().mul(1.05);
  return mix(inverse.oneMinus(), smoothstep(0, 25, distance), focus);
}
