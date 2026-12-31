// The bench follows a contour on one mountain face. Keep the high side
// consistent through the bends. The valley stays open on the opposite side.
// Rolling shelves open up at the start and below the two first jumps.
// Their outer shoulders give way to rock before the uphill side does.
static float pasture(float s, int side) {
  if (route == VERTIGO) {
    float apron = fminf((s + 13) / 10, (side > 0 ? 84 - s : 58 - s) / 15);
    float bench = fminf((s - 72) / 16, (139 - s) / 23);
    float t = fminf(1, fmaxf(0, fmaxf(apron, bench)));
    return t * t * (3 - 2 * t);
  }
  if (route != CLOUDSPIRE)
    return 0;
  float t = fminf((s - 38) / 14, (side > 0 ? 121 - s : 91 - s) / 22);
  float summit = fminf((s + 18) / 15, (side > 0 ? 24 - s : 14 - s) / 14);
  float saddle = fminf((s - 171) / 24, (side > 0 ? 288 - s : 242 - s) / 21);
  t = fmaxf(0, fminf(1, fmaxf(t, fmaxf(summit, saddle))));
  return t * t * (3 - 2 * t);
}
// Broad lobes of sod spill across the exposed side and pinch out at rock ribs.
static float meadowCover(float s, int side) {
  if (route >= CATHEDRAL)
    return 0;
  float t = s + route * 39 + side * 5;
  float band = .48f + .37f * cosf(.091f * t + .74f * sinf(.16f * t)) + .2f * sinf(.25f * t);
  if (route == VERTIGO)
    band = fmaxf(band, pasture(s, side));
  if (route == CLOUDSPIRE) {
    float u = (s - 31) / 17;
    band = fmaxf(band, pasture(s, side));
    band += 1.2f * fmaxf(0, 1 - u * u);
  }
  return fminf(1, fmaxf(0, band));
}
static float shelf(float s, int side) {
  float t = s + route * 54;
  float rock = .49f + .32f * sinf(.115f * t) + .23f * cosf(.37f * t) + .12f * sinf(.69f * t);
  return fmaxf(0, fminf(1, side == mountainSide() ? .21f + .64f * rock : .07f + .36f * rock));
}
// Keep the material boundary on a shared contour down the exposed
// slope. Moving that contour continuously avoids one-row ledges when
// a bank narrows. Leave enough room for both outer rock triangles.
static float turfLimit(float s, int side) {
  float cover = fmaxf(.92f * shelf(s, side), 1.04f * meadowCover(s, side));
  return fminf(.97f, fmaxf(.17f, cover + .025f * sinf(1.73f * s + .68f * cosf(.71f * s))));
}
static int turfRows(float s, int side) {
  if (route == CLOUDSPIRE && side < 0)
    return turfLimit(s, side) > .96f ? 6 : 4;
  return (int)fmaxf(5.9f * shelf(s, side), 6.85f * meadowCover(s, side));
}

// Beyond the trail, take cross sections along a fixed world axis. A fan
// built perpendicular to the steering direction would fold over in bends.
static P outcrop(float s, int side, float distance) {
  P p = centerline(s);
  float z = -p.z + route * 181;
  float x = distance;
  float strata = .57f * sinf(.235f * z + .53f * x) + .28f * sinf(.72f * z - .88f * x) +
                 .15f * cosf(1.62f * z + .71f * x);
  float fold = .48f * sinf(.081f * z - .135f * x + .62f * strata) + .31f * cosf(.179f * z + .21f * x) +
               .21f * sinf(.58f * z - .35f * x);
  // The small fractures have a fixed amplitude, even on a wall
  // hundreds of metres wide. Only broad landforms shape the skyline.
  float spur = .55f * sinf(.013f * z + .022f * x) + .32f * cosf(.035f * z - .028f * x) +
               .13f * sinf(.075f * z + .065f * x);
  float rise = side == mountainSide() ? .85f : -1.67f;
  float broad = fminf(x, 38);
  float saddle = .5f + .5f * cosf(.049f * s + .65f * sinf(.13f * s) + .8f * route);
  float relief = rise * x + broad * (.48f * spur + (side == mountainSide() ? -.46f * saddle : 0));
  // On traverses the fall line runs diagonally through a world-space
  // section. Compensate for that drop so the uphill wall still rises
  // relative to the bike, including the steep pitches on Icefall.
  if (side == mountainSide()) {
    float drop = tanf(incline(s)) * sinf(bearing(s)) * side;
    relief += fmaxf(0, -drop) * fminf(13, x) + (route == CLOUDSPIRE ? 0 : .2f * broad);
  }
  float meadow = meadowCover(s, side);
  float apron = fminf(x, 20 + 6 * spur);
  relief += meadow * apron * (side == mountainSide() ? -.39f : 1.22f);
  if (route == CLOUDSPIRE && side > 0) {
    // Break the skyline into buttresses whose crests run diagonally
    // across the slope. The face steepens above the shelf and rounds
    // over to a lower saddle between the rock ribs.
    float ridge = fminf(1, fmaxf(0, (x - 15) / 65));
    float joint = .074f * z + .049f * x + .91f * sinf(.031f * z - .017f * x);
    float rib = .56f * cosf(joint) + .27f * sinf(2.47f * joint + spur) + .17f * fold;
    relief += ridge * (13 * rib + 8 * spur + 3 * strata);
    // A high spur shades the bowl but recedes behind the launch.
    float bowl = fmaxf(0, 1 - (s - 26) * (s - 26) / 195);
    relief += bowl * bowl * fminf(43, .56f * x) * (1 + .19f * spur);
  }
  float crest = 102 + 31 * sinf(z * .011f) + 12 * cosf(z * .027f);
  if (side == mountainSide())
    relief -= 1.82f * fmaxf(0, x - crest);
  // Below the exposed edge the rock plunges, with ridges of talus
  // breaking up the silhouette. Keep the valley open below the camera.
  float reach = x;
  if (side != mountainSide() && x > 12) {
    float depth = x - 12;
    float rib = .53f * sinf(.13f * z + .036f * x) + .32f * cosf(.27f * z - .028f * x) + .15f * fold;
    reach = 12 + depth * (.055f + (1 + .49f * rib) / (1 + .067f * depth));
    relief -= .72f * depth;
  }
  float field = pasture(s, side);
  if (field > 0) {
    float shoulder = side > 0 ? 37 + 6 * spur : 13 + 3 * fold;
    if (route == VERTIGO) {
      // A broad shoulder rolls over the top of the buttress. Give the
      // exposed side a single continuous break into the valley.
      float bowl = expf(-.0033f * (s - 29) * (s - 29));
      shoulder = side > 0 ? 24 + 9 * bowl + 4 * spur : 9 + 9 * bowl + 2 * spur;
    }
    float span = fminf(x, shoulder);
    // The world-X section runs partly along the trail. Remove the
    // corresponding grade so the turf follows the local fall line.
    float grade = tanf(incline(s)) * sinf(bearing(s)) * side;
    float angle = side > 0 ? .08f : -.24f;
    float roll = span * (angle + .14f * spur + .18f * fold) + .34f * strata;
    if (route == VERTIGO) {
      float rim = expf(-.007f * (s - 27) * (s - 27));
      float shoulderSlope = side > 0 ? .21f + .31f * rim : -.33f + .27f * rim;
      float saddle = expf(-.006f * (s - 47) * (s - 47));
      float swell = .22f * spur + .06f * fold + .14f * cosf(.14f * span + .07f * z);
      roll = span * (shoulderSlope + swell) + .19f * strata;
      if (side > 0)
        roll -= .39f * span * saddle;
      grade = .48f * tanhf(grade);
    }
    roll -= grade * 15 * tanhf(span / 15);
    float beyond = fmaxf(0, x - shoulder);
    float weight = field * fminf(1, fmaxf(0, 1 - beyond / (side > 0 ? 90 : 26)));
    if (route == VERTIGO) {
      weight *= weight * (3 - 2 * weight);
      beyond *= tanhf(beyond * .095f);
    }
    relief += weight * (roll + beyond * (side > 0 ? .73f : -2.3f) - relief);
    if (side < 0)
      reach += weight * (span + .21f * beyond - reach);
  }
  p.x += side * (reach + .68f * strata);
  p.y = elevation(route, s) + relief + (strata * .84f + fold * 2.65f) * (1 - .81f * meadow);
  return p;
}
// The near terrain, trees and streaming grass all use this same seam.
static P seam[2][MAX_STATIONS];
static void traceMountain(void) {
  for (int side = -1; side <= 1; side += 2)
    for (int i = 0; i < MAX_STATIONS; i++)
      seam[side > 0][i] = outcrop(i - LEAD_IN, side, 9);
}
static P flank(float s, int side, int row) {
  float rim = edge(route, s);
  P p = ground(s, side * rim);
  if (!row)
    return p;
  // The outside ring lies on the exact straight edges of the coarser mesh.
  int i = (int)floorf(s) + LEAD_IN;
  float f = s - floorf(s);
  P *line = seam[side > 0];
  P outer = add(mul(line[i], 1 - f), mul(line[i + 1], f));
  if (row == 6)
    return outer;
  float u = row / 6.f;
  if (route == CLOUDSPIRE && side < 0) {
    float limit = turfLimit(s, side);
    u = row <= 4 ? limit * (row * .25f) : .5f * (1 + limit);
  }
  float v = u * (.38f + .62f * u);
  float cut = fmaxf(shelf(s, side), meadowCover(s, side));
  float slope = side == mountainSide() ? 1 : -1;
  float grain =
      .41f * sinf(1.91f * s + side + 6 * u) + .26f * sinf(4.44f * s - 7 * u) + .12f * cosf(12.71f * s + u);
  P q = add(mul(p, 1 - v), mul(outer, v));
  q.y = p.y + (outer.y - p.y) * v * (1 - .85f * cut * (1 - u)) +
        4 * v * (1 - v) * ((1 - .62f * cut) * grain + .52f * slope * cosf(.41f * s + u));
  q.x += side * v * (1 - v) * grain;
  return q;
}
