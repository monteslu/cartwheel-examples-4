// Fines collect in muted, damp channels. The path of each channel is
// continuous across streaming boundaries, in course metres.
static void weatherTread(int id, int first, int past) {
  if (!first)
    memset(damp, 0, sizeof damp);
  // Cache centimetre-scale height once per texel. Differences across
  // adjacent samples light the sides of the channels and loose grit.
  static float relief[CONTACT][CONTACT];
  static int lo[CONTACT], hi[CONTACT];
  for (int j = first; j < past; ++j) {
    float s = id * METRES + (j + .5f) * METRES / CONTACT;
    float left = margin(s, -1), right = margin(s, 1);
    // Expose soil along the riders' winding line, including its
    // changing width. A centreline stamp reads as an extra rut.
    float centre = openSlope ? meadowLine(s) : 0;
    float cut = openSlope ? meadowWear(s) : 1;
    if (openSlope) {
      left = .09f + .29f * cut + .064f * left;
      right = .082f + .31f * cut + .067f * right;
    }
    float wet = turnProgress(.44f + .83f * tuftField(s * .36f, 13.4f + route));
    float line = (openSlope ? .21f : 1) * wheelRut(s) + .017f * tuftField(s * 1.2f, 4.4f);
    float branch = line + .22f * tuftField(s * .51f, 1.1f) - .12f;
    lo[j] = (int)fmaxf(1, (.5f + contactX(centre - left) / 7) * CONTACT);
    hi[j] = (int)fminf(CONTACT - 1, ceilf((.5f + contactX(centre + right) / 7) * CONTACT));
    for (int i = lo[j]; i < hi[j]; ++i) {
      float x = (openSlope ? 17.5f : 7) * ((i + .5f) / CONTACT - .5f) - centre;
      float grain = tuftField(x * 38, s * 28);
      float bed = tuftField(x * 7, s * 3.7f);
      float groove = (x - line + .025f * bed + .009f * grain) * 17;
      float rut = (x - branch + .015f * grain) * 24;
      float edge = fabsf(x) / (x < 0 ? left : right);
      float strength = (.16f + .32f * wet) / (1 + groove * groove) + .21f * wet / (1 + rut * rut);
      strength *= cut;
      relief[j][i] = .0048f * grain + .013f * bed - .042f * strength;
      if (route != CATHEDRAL && !(j & 1) && i >= 96 && i < 288) {
        // Saturated fines collect in shallow, broken ribbons. Gravel
        // pokes through and breaks the reflection at the scale of a lug.
        float gaps = tuftField(x * 11.7f + 1.8f, s * 5.4f);
        float pool = turnProgress(1.24f * wet - .39f * bed + .48f * grain + .72f * gaps - .52f);
        float channel = turnProgress(3.68f * strength - .17f * bed - .1f * grain - .24f);
        float breakUp = turnProgress(.63f + .86f * gaps + .91f * grain - .57f * bed);
        float water = pool * channel * (.27f + .73f * breakUp);
        uint8_t *pixel = damp[j / 2][i - 96];
        pixel[0] = pixel[1] = 128;
        pixel[2] = (uint8_t)(255 * turnProgress(.68f + .46f * gaps - .21f * bed));
        pixel[3] = (uint8_t)(255 * water);
      }
      strength += .067f + .16f * edge + .09f * bed + .074f * grain;
      if (openSlope)
        strength *= (.12f + .78f * cut) * (1 - turnProgress((edge - .48f) * 2));
      contactMap[j][i][3] = (uint8_t)(255 * fminf(.72f, fmaxf(0, strength)));
    }
  }
  if (past < CONTACT)
    return;
  for (int j = 1; j < CONTACT - 1; ++j) {
    float s = id * METRES + (j + .5f) * METRES / CONTACT;
    float heading = bearing(s), slope = incline(s);
    float side = dot(day.direction, lateral(heading, 1));
    P down = add(along(heading, cosf(slope)), PT(0, -sinf(slope), 0));
    float forward = dot(day.direction, down);
    float stride = fmaxf(1, wheelDistance(s + .5f) - wheelDistance(s - .5f));
    float light = .28f + .72f * cloudCover(bed[j * STRIP_ROWS / CONTACT][contactCentre()].p);
    int begin = lo[j] + 1, end = hi[j] - 1;
    if (lo[j - 1] > begin)
      begin = lo[j - 1];
    if (lo[j + 1] > begin)
      begin = lo[j + 1];
    if (hi[j - 1] < end)
      end = hi[j - 1];
    if (hi[j + 1] < end)
      end = hi[j + 1];
    for (int i = begin; i < end; ++i) {
      float dx = (relief[j][i + 1] - relief[j][i - 1]) * (CONTACT / (openSlope ? 35.f : 14.f));
      float ds = (relief[j + 1][i] - relief[j - 1][i]) * (CONTACT / (2.f * METRES * stride));
      // Reuse the measured slopes of the channel floor. At its
      // fringes the thin film clings to the underlying pebbles.
      if (route != CATHEDRAL && !(j & 1) && i >= 96 && i < 288) {
        uint8_t *pixel = damp[j / 2][i - 96];
        pixel[0] = (uint8_t)fminf(255, fmaxf(0, 128 + 196 * dx));
        pixel[1] = (uint8_t)fminf(255, fmaxf(0, 128 + 196 * ds));
      }
      float shade = light * (.94f * (side * dx + forward * ds) + .32f * (dx * dx + ds * ds));
      uint8_t *alpha = &contactMap[j][i][3];
      *alpha = (uint8_t)fminf(211, fmaxf(0, *alpha + 255 * shade));
    }
  }
}
// Follow the actual triangulated surface with tapered, half-buried roots.
// Short branches share their parent's centreline at the fork.
static void rootSegment(int id, float t, float x, float dx, float ds, float radius, bool fork) {
  enum { SPANS = 22, RIBS = 8 };
  P last[RIBS + 1];
  Tint bark[RIBS + 1];
  float at[SPANS + 1], cover[SPANS + 1];
  int split = 5 + (int)(rnd() * 10);
  float phase = 20 * rnd(), grain = 20 * rnd();
  float extent = fminf(.052f, .142f * fabsf(dx));
  // An exposed root tends to emerge in pieces. Let the cambium
  // disappear beneath the soil in shallow hollows along its length.
  for (int j = 0; j <= SPANS; ++j) {
    float u = (float)j / SPANS;
    float drift = tuftField(4.39f * u, phase) + .25f * tuftField(11.1f * u, grain);
    at[j] = t + ds * u + extent * drift * turnProgress(u * 7);
    cover[j] = .6f + 1.08f * tuftField(6.12f * u + phase, grain) + .19f * tuftField(18 * u, grain);
  }
  float rib[RIBS + 1];
  for (int k = 0; k <= RIBS; ++k)
    rib[k] = .72f + .42f * rnd();
  for (int j = 0; j <= SPANS; ++j) {
    float u = (float)j / SPANS;
    float side = x + dx * u;
    float s = id * METRES + at[j];
    if (at[j] < 0 || at[j] > METRES || washout(s) || fabsf(side) >= edge(route, s))
      return;
    Footing foot = footing(at[j], side);
    int lo = j ? j - 1 : j, hi = j < SPANS ? j + 1 : j;
    float along = SPANS * foot.stride * (at[hi] - at[lo]) / (hi - lo);
    P crosswise = unit(add(mul(foot.uphill, dx), mul(foot.across, along)));
    float r = radius * (1 - .74f * u) * (1 + .137f * tuftField(8.7f * u, phase));
    float start = fork ? turnProgress(u * 6) : 1;
    float show = turnProgress((1 - u) * 6) * start * fminf(1.04f, cover[j]);
    P p = add(foot.base, mul(foot.normal, r * (show - 1)));
    float sun = cloudCover(p);
    if (show > 0)
      imprint(at[j], side, foot, 1.42f * r, r * show, sun);
    P ring[RIBS + 1];
    Tint next[RIBS + 1];
    float splitBulge = fork ? fmaxf(0, 1 - .51f * fabsf((float)(j - split))) : 0;
    for (int k = 0; k <= RIBS; ++k) {
      float angle = 3.14159f * k / RIBS;
      P normal = add(mul(crosswise, cosf(angle)), mul(foot.normal, sinf(angle)));
      float fibre = tuftField(.89f * k + u, 4.3f * u + grain);
      ring[k] = add(p, mul(normal, r * (.97f + .124f * fibre + .24f * splitBulge)));
      float exposure = turnProgress(show + .19f * fibre);
      Tint oak = t3_color_hex(fibre > .38f && exposure > .6f ? 0x927359 : 0x604734);
      float tone = (.53f + .5f * exposure) * rib[k] * (.86f + .21f * fibre + .24f * rnd());
      next[k] = daylight(lit(oak, tone), normal, sun);
      if (!j || !k || n > MAXV - 6)
        continue;
      vertex(last[k - 1], bark[k - 1], 0, 0);
      vertex(last[k], bark[k], 0, 0);
      vertex(ring[k], next[k], 0, 0);
      vertex(ring[k], next[k], 0, 0);
      vertex(ring[k - 1], next[k - 1], 0, 0);
      vertex(last[k - 1], bark[k - 1], 0, 0);
    }
    memcpy(last, ring, sizeof ring);
    memcpy(bark, next, sizeof next);
    if (fork && j == split && show > .47f)
      rootSegment(id, at[j], side, dx * (.22f + .3f * rnd()), ds * .31f + .38f * (ds > 0 ? -1 : 1), r * .61f,
                  false);
  }
}
static void roots(int id) {
  if (bareRock())
    return;
  seed = 0xbb2313u ^ (unsigned)id * 0x798de839u ^ (unsigned)route * 0xbad371u;
  if (rnd() > .41f)
    return;
  int count = rnd() < .26f ? 2 : 1;
  float at = .72f + 1.43f * rnd();
  for (int j = 0; j < count; ++j) {
    float t = at + (j ? .59f : -.17f) * rnd();
    int side = rnd() < .82f ? mountainSide() : -mountainSide();
    float x = side * margin(id * METRES + t, side);
    rootSegment(id, t, 1.23f * x, -x * (.63f + 1.46f * rnd()), .92f * (rnd() - .5f),
                (.013f + .023f * rnd()) * (j ? .46f : 1), true);
  }
}
