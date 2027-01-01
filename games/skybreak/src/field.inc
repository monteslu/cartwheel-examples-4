// Interpolate independent ground samples so clumps have ragged edges
// without forming parallel bands along the hillside.
static float tuftValue(int x, int y) {
  unsigned k = (unsigned)x * 0x781e2537u + (unsigned)y * 0x9e3779b9u;
  k = (k ^ (k >> 16)) * 0x7feb352du;
  k = (k ^ (k >> 15)) * 0x846ca68bu;
  return (k >> 8) * (1.f / 8388608.f) - 1;
}
static float tuftField(float x, float y) {
  int a = floorf(x), b = floorf(y);
  float u = turnProgress(x - a), v = turnProgress(y - b);
  float lo = (1 - u) * tuftValue(a, b) + u * tuftValue(a + 1, b);
  float hi = (1 - u) * tuftValue(a, b + 1) + u * tuftValue(a + 1, b + 1);
  return lo + v * (hi - lo);
}
