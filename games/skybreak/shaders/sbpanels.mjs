// Inverse of scripts/skybreak-panels.mjs. Use an explicit LOD where
// azimuth wraps or jumps between rows, including in wet reflections.
export function skyPanel({ vec2, fract, floor }, uv) {
  const x = fract(uv.x).mul(8192).toVar();
  const panel = floor(x.div(2752)).toVar();
  return vec2(x.sub(panel.mul(2752)).add(64), uv.y.mul(1280).add(32).add(panel.mul(1344)))
    .div(vec2(2880, 4032));
}
