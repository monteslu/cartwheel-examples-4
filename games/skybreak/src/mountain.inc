// The bench follows a contour on one mountain face. Keep the high side
// consistent through the bends. The valley stays open on the opposite side.
// Rolling shelves open up at the start and below the two first jumps.
// Their outer shoulders give way to rock before the uphill side does.
static float pasture(float s, int side) {
  if (route == CROWNLINE)
    return crownSod(s, side, 9);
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
  if (route == CROWNLINE)
    return side < 0 ? .28f + .65f * pasture(s, side) : .69f + .31f * pasture(s, side);
  if (bareRock())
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
// Sample the centreline once per cross section. World coordinates keep
// the detail scale independent of the spacing of the route stations.
typedef struct {
  P centre;
  float height, grade, field, meadow;
} Section;
static P outcrop(Section local, float s, int side, float distance) {
  P p = local.centre;
  float z = -p.z + route * 181;
  float x = distance;
  // Fan the last four intervals into the ravine floor at the same
  // depth as the toe of the facing slope.
  if (route == CLOUDSPIRE && side < 0 && x > 256)
    x = 256 + .24f * (x - 256);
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
    float drop = local.grade;
    relief += fmaxf(0, -drop) * fminf(13, x) + (route == CLOUDSPIRE ? 0 : .2f * broad);
  }
  float meadow = local.meadow;
  float apron = fminf(x, 20 + 6 * spur);
  relief += meadow * apron * (side == mountainSide() ? -.39f : 1.22f);
  if (route == CLOUDSPIRE && side > 0) {
    // Break the skyline into buttresses whose crests run diagonally
    // across the slope. The face steepens above the shelf and rounds
    // over to a lower saddle between the rock ribs.
    float ridge = fminf(1, fmaxf(0, (x - 15) / 65));
    float joint = .074f * z + .049f * x + .91f * sinf(.031f * z - .017f * x);
    float rib = .56f * cosf(joint) + .27f * sinf(2.47f * joint + spur) + .17f * fold;
    relief += ridge * (11 * rib + 8 * spur + 1.45f * strata);
    // A high spur shades the bowl but recedes behind the launch.
    float bowl = fmaxf(0, 1 - (s - 26) * (s - 26) / 195);
    relief += bowl * bowl * fminf(43, .56f * x) * (1 + .19f * spur);
  }
  float crest = 102 + 31 * sinf(z * .011f) + 12 * cosf(z * .027f);
  if (side == mountainSide()) {
    // Broad watershed and wind-cut gullies. Round the transition to
    // the back slope so a single high sample cannot make a pyramid.
    float saddle = tuftField(.018f * z, .014f * x);
    float fault = .035f * z - .027f * x + .73f * saddle;
    float basin = tuftField(fault, .042f * x + saddle);
    float escarpment = 1 - fabsf(tuftField(fault * 1.38f + .32f * basin, .055f * x));
    float debris = tuftField(.19f * x + basin, .124f * z + escarpment);
    float rim = x - crest - 12 * saddle;
    float summit = .5f * (rim + hypotf(rim, 17));
    float ledge = turnProgress((x - 9) / 33);
    relief += ledge * (10 * basin + 5 * escarpment * escarpment + 1.65f * debris - 1.82f * summit);
  }
  // Below the exposed edge the rock plunges, with ridges of talus
  // breaking up the silhouette. Keep the valley open below the camera.
  float reach = x;
  if (side != mountainSide() && x > 12) {
    float depth = x - 12;
    float rib = .53f * sinf(.13f * z + .036f * x) + .32f * cosf(.27f * z - .028f * x) + .15f * fold;
    reach = 12 + depth * (.055f + (1 + .49f * rib) / (1 + .067f * depth));
    relief -= .72f * depth;
  }
  float field = local.field;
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
    float grade = local.grade;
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
  p.y = local.height + relief + (strata * .84f + fold * 2.65f) * (1 - .81f * meadow);
  return p;
}
// Give the visible skyline the same sampling density as the slopes.
static const float rangeSpan[] = {9,   10.3f, 12,  14,  16.5f, 18,  20,    22,  24,  26,  29,  31,  33,
                                  35,  37,    39,  41,  43,    45,  47.5f, 50,  53,  56,  59,  62,  65,
                                  68,  71,    74,  77,  80,    83,  86,    89,  92,  95,  98,  101, 104,
                                  107, 110,   113, 116, 119,   122, 125,   128, 131, 134, 137, 140, 144,
                                  148, 153,   159, 164, 172,   186, 204,   226, 256, 320, 410, 540, 720};
enum { RANGE_COLS = sizeof rangeSpan / sizeof rangeSpan[0] };
static P slopes[2][MAX_STATIONS][RANGE_COLS];
static P *section(int side, int s) { return slopes[side > 0][s + LEAD_IN]; }
// The inland wall turns sharply below the meadows. At the edge the
// stations can be metres apart on one axis and tens of metres on the
// other. Resolve the long buttresses in all three coordinates before
// casting shadows. Smoothing height alone leaves overlapping sawteeth.
static void erodeBluffs(int end) {
  for (int pass = 0; pass < 4; pass++) {
    P prev[RANGE_COLS];
    for (int s = -20; s < end; s++) {
      P *row = section(1, s);
      float lip = crownWidth(s, 1);
      P left = row[0];
      for (int j = 1; j < RANGE_COLS - 1; ++j) {
        P p = row[j];
        float depth = rangeSpan[j] - lip;
        if (s > -20 && depth > 1) {
          float weight = turnProgress((depth - 1) / 24);
          P across = add(left, row[j + 1]);
          P along = add(prev[j], section(1, s + 1)[j]);
          P average = add(mul(across, .16f), mul(along, .29f));
          row[j] = add(mul(p, 1 - .9f * weight), mul(average, weight));
        }
        left = prev[j] = p;
      }
    }
  }
}
// Remove isolated spires from under-sampled folds. Relax only the
// upper wall. Its first vertices are shared with the playable bank,
// while the opposite cliff must retain its sheer unbroken edge.
static void weatherRidge(int end) {
  int side = mountainSide();
  for (int s = -20; s <= end; ++s) {
    P *row = section(side, s);
    float heights[RANGE_COLS];
    for (int j = 0; j < RANGE_COLS; ++j)
      heights[j] = row[j].y;
    for (int j = 2; rangeSpan[j] < 172; ++j) {
      float smooth =
          (heights[j - 2] + 4 * heights[j - 1] + 6 * heights[j] + 4 * heights[j + 1] + heights[j + 2]) / 16;
      row[j].y += turnProgress((rangeSpan[j] - 10) / 21) * .91f * (smooth - heights[j]);
    }
  }
  for (int j = 2; rangeSpan[j] < 172; ++j) {
    float h = section(side, -20)[j].y;
    float weight = turnProgress((rangeSpan[j] - 10) / 15) * .28f;
    for (int s = -19; s < end; ++s) {
      P *p = section(side, s) + j;
      float above = h;
      h = p->y;
      p->y += weight * (above + section(side, s + 1)[j].y - 2 * h);
    }
  }
}
static void traceMountain(int end) {
  for (int s = -LEAD_IN; s < MAX_STATIONS - LEAD_IN; ++s) {
    P centre = centerline(s);
    float height = elevation(route, s), tilt = tanf(incline(s)) * sinf(bearing(s));
    for (int side = -1; side <= 1; side += 2) {
      Section local = {centre, height, side * tilt, pasture(s, side), meadowCover(s, side)};
      P *row = section(side, s);
      // The normal at the last corner uses the next station's
      // tangent, including the meadow cell outside the bank.
      int count = s >= -20 && s <= end ? RANGE_COLS : route == CROWNLINE && side > 0 && s == end + 1 ? 2 : 1;
      for (int j = 0; j < count; ++j)
        row[j] = route == CROWNLINE ? crownFace(centre, tanf(incline(s)), s, side, rangeSpan[j])
                                    : outcrop(local, s, side, rangeSpan[j]);
    }
  }
  weatherRidge(end);
  if (route == CROWNLINE) {
    erodeBluffs(end);
    for (int s = 98; s <= 107; s++) {
      P *row = section(-1, s);
      for (int j = 0; rangeSpan[j] < 38; ++j)
        row[j] = scourFord(s, row[j]);
    }
  }
}
static P flank(float s, int side, int row) {
  float rim = shoulder(s, side);
  P p = ground(s, side * rim);
  if (!row)
    return p;
  // The outside ring lies on the exact straight edges of the coarser mesh.
  int i = (int)floorf(s);
  float f = s - i;
  P outer = add(mul(section(side, i)[0], 1 - f), mul(section(side, i + 1)[0], f));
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
  if (route == CROWNLINE && side > 0) {
    // Fit a cubic around the playable edge. Its upper tangent
    // continues into the next cell on the open meadow.
    P third = add(mul(section(side, i)[1], 1 - f), mul(section(side, i + 1)[1], f));
    float rise = outer.y - p.y;
    float slope = (third.y - outer.y) * (9 - rim) / (rangeSpan[1] - 9);
    float end = rise + 3.1f * tanhf((slope - rise) / 3.1f);
    float roll = bankRise(s, rim) - bankRise(s, rim - .2f);
    if (openSlope)
      roll += ridgeMeadow(s) * (ridgeRise(s, rim) - ridgeRise(s, rim - .2f) - roll);
    float start = rise + 2.9f * tanhf((5 * roll * (9 - rim) - rise) / 2.9f);
    float mound = .39f * tuftField(.14f * s, .69f * u) + .23f * grain;
    float meadow = openSlope ? ridgeMeadow(s) : 0;
    mound *= 1 - .88f * meadow;
    // Soil slumps across the rise in short runs. Pin both edges
    // and take the slope to zero at the riding bank. Narrow verges
    // retain less relief so the toe never rolls back over the trail.
    float split = tuftField(.111f * s + .67f * u, 1.13f * u + .061f * s);
    float bed = tuftField(.052f * s - .42f * split, 2.27f * u + .15f * grain);
    float rib = turnProgress(.48f + 2.76f * bed);
    float scale = turnProgress((9 - rim) * .33f);
    mound += scale * (.38f + 1.17f * v) * ((rib - .51f) * .54f + .27f * split + .093f * grain);
    q.y = p.y + rise * turnProgress(v) + v * (1 - v) * ((1 - v) * start - v * end + 4 * mound);
  }
  if (route == CROWNLINE) {
    // Joint planes cross the slope obliquely and open into
    // irregular ledges as the exposed shelf falls away.
    float arch = 4 * v * (1 - v);
    float fissure = tuftField(.119f * s + .71f * side, 1.81f * u);
    float chip = tuftField(.64f * s + .29f * u + fissure, 4.27f * u + .051f * s);
    if (side < 0) {
      float until = turnProgress((p.y - outer.y - 2.8f) / 6);
      float depth = 1 - (.33f + .4f * until) * (1 - v);
      float hollow = ravineDepth(s);
      // A vertical face of pale limestone immediately below the tyre
      // line. The next ledge is several metres below the takeoff.
      float face = v * (1 + (.89f + .48f * (1 - v)) * (1 - v));
      float fall = v * depth + (face - v * depth) * hollow;
      q.y = p.y + (outer.y - p.y) * fall + arch * ((.18f + .46f * until) * chip + .57f * fissure);
      P toe = add(p, mul(t3_vec3_sub(outer, p), v * v));
      q.x += (toe.x - q.x) * hollow * .83f;
      q.z += (toe.z - q.z) * hollow * .83f;
    }
    if (openSlope && side > 0)
      arch *= 1 - .94f * ridgeMeadow(s);
    q = add(q, lateral(crownAxis(s), arch * (.088f * chip + .31f * fissure)));
  } else
    q.x += side * v * (1 - v) * grain;
  return scourFord(s, q);
}
