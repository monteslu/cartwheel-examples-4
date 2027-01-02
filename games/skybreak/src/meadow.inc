// Lower Crownline opens into alpine meadow twice, with exposed rock
// pinching the grass at the saddle. The contact patch and the mesh
// use these same boundaries. Only this event opens up the hillside.
float ridgeMeadow(float s) {
  if (s < 260)
    return ease(s, -23, -8) * (1 - ease(s, 204, 239));
  return ease(s, 862, 890) * (1 - ease(s, 1184, 1216));
}
float ridgeLimit(float s, int side) {
  if (s < 260) {
    if (side < 0)
      return 6.35f + 1.64f * spurTurn(s, 29, 16) - 2.23f * spurTurn(s, 68, 22) -
             1.76f * spurTurn(s, 157, 27) + .37f * cosf(.216f * s) + .25f * sinf(.357f * s);
    return 6.5f + 1.05f * sinf(.144f * s - .49f) - 1.44f * spurTurn(s, 133, 11) +
           .65f * sinf(.343f * s + .13f);
  }
  if (side < 0)
    return 6.11f + 1.64f * spurTurn(s, 977, 58) - 2.19f * spurTurn(s, 1044, 19) +
           1.37f * spurTurn(s, 1108, 49) - 1.79f * spurTurn(s, 1143, 16) +
           .43f * sinf(.214f * s) + .27f * cosf(.389f * s);
  return 6.63f + .81f * sinf(.074f * s + .57f) - 1.44f * spurTurn(s, 1019, 13) -
         .87f * spurTurn(s, 1116, 32) + .62f * cosf(.173f * s);
}
float ridgeRise(float s, float x) {
  // A gently cambered traverse rolls into a steeper bank. The high
  // line can store speed as height and dive back into the next turn.
  float apron = fmaxf(0, x - 1.62f);
  float shelf = fmaxf(0, -x - 2.31f);
  float camber = .067f - .052f * sinf(.111f * s + .6f * sinf(.042f * s));
  float earth = .075f + .027f * cosf(.156f * s);
  float rill = (.049f * sinf(.263f * s - 1.07f * x) + .093f * cosf(.17f * s + .65f * x));
  return x * camber + apron * apron * earth - shelf * shelf * .058f + rill * ease(fabsf(x), .5f, 4);
}
// Take the inside of each arc. Look through the corner to avoid
// making a second turn in response to fine variations of the trail.
float ridgeApex(float s) {
  float bend = courseHeading(CROWNLINE, s + 11) - courseHeading(CROWNLINE, s - 10);
  return 3.83f * tanhf(2.17f * bend);
}

// Follow the same cross-section as the hillside. The two meadow races
// lie entirely on the broad shoulders. Enduro transitions onto the
// singletrack between them, including the missing lips at each notch.
float raceRim(float s, int side) {
  float mix = ridgeMeadow(s);
  if (mix >= 1)
    return ridgeLimit(s, side);
  float single = side < 0 ? trailEdge(CROWNLINE, s) : edge(CROWNLINE, s);
  return single + mix * (ridgeLimit(s, side) - single);
}
float raceRise(float s, float x) {
  float mix = ridgeMeadow(s);
  if (mix >= 1)
    return ridgeRise(s, x);
  float d = fmaxf(0, -x - .8f);
  float bank = .24f * sinf(2 * (courseHeading(CROWNLINE, s + 4) - courseHeading(CROWNLINE, s - 4)));
  float fall = d * d / (1 + .041f * d * d) * (.087f + .023f * sinf(.33f * s + x)) + .031f * d;
  float single = bankRise(s, x) - bank * x - fall;
  return single + mix * (ridgeRise(s, x) - single);
}
