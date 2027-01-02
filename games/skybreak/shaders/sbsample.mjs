// A spoke, leaf or seam can cover just one corner of a pixel. Interpolate
// colour and surface data at a covered point. At the pixel centre the
// hardware could extrapolate far past a thin triangle, even below black.
// Keep screen-space derivatives of the original world plane independent.
export function covered(TSL, value) {
  return TSL.varying(value).setInterpolation('perspective', 'centroid');
}
