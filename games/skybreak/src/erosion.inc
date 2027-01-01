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
    float wet = turnProgress(.44f + .83f * tuftField(s * .36f, 13.4f + route));
    float line = .11f * sinf(s * .79f) + .065f * tuftField(s * 1.2f, 4.4f);
    float branch = line + .22f * tuftField(s * .51f, 1.1f) - .12f;
    lo[j] = (int)fmaxf(1, (.5f - left / 7) * CONTACT);
    hi[j] = (int)fminf(CONTACT - 1, ceilf((.5f + right / 7) * CONTACT));
    for (int i = lo[j]; i < hi[j]; ++i) {
      float x = 7 * ((i + .5f) / CONTACT - .5f);
      float grain = tuftField(x * 38, s * 28);
      float bed = tuftField(x * 7, s * 3.7f);
      float groove = (x - line + .025f * bed + .009f * grain) * 17;
      float rut = (x - branch + .015f * grain) * 24;
      float edge = fabsf(x) / (x < 0 ? left : right);
      float strength = (.16f + .32f * wet) / (1 + groove * groove) + .21f * wet / (1 + rut * rut);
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
      float dx = (relief[j][i + 1] - relief[j][i - 1]) * (CONTACT / 14.f);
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
  P last[7];
  float phase = rnd() * 6.28f;
  int split = 3 + (int)(rnd() * 4);
  for (int j = 0; j <= 13; ++j) {
    float u = j / 13.f;
    float at = t + ds * u + .041f * sinf(12 * u + phase) * sinf(3.14159f * u);
    float side = x + dx * u;
    float s = id * METRES + at;
    if (at < 0 || at > METRES || voidAt(route, s) || fabsf(side) >= edge(route, s))
      return;
    Footing foot = footing(at, side);
    float r = radius * (1 - .75f * u) * (.9f + .22f * rnd());
    float show = fminf(1, (1 - u) * 6) * fminf(1, (fork ? 0.f : 1.f) + 8 * u);
    P p = add(foot.base, mul(foot.normal, r * (show - .94f)));
    P crosswise = unit(add(mul(foot.uphill, dx), mul(foot.across, ds * foot.stride)));
    float sun = cloudCover(p);
    imprint(at, side, foot, 2 * r, r, sun);
    P ring[7];
    for (int k = 0; k < 7; ++k) {
      float angle = 3.14159f * k / 6;
      ring[k] = add(p, add(mul(crosswise, r * cosf(angle)), mul(foot.normal, r * sinf(angle))));
      if (!j || !k || n > MAXV - 6)
        continue;
      float mid = angle - .262f;
      P normal = add(mul(crosswise, cosf(mid)), mul(foot.normal, sinf(mid)));
      Tint oak = t3_color_hex(k == 3 || k == 4 ? 0xb08a60 : 0x66442b);
      panel(last[k - 1], last[k], ring[k], ring[k - 1], daylight(lit(oak, .78f + .34f * rnd()), normal, sun));
    }
    memcpy(last, ring, sizeof ring);
    if (fork && j == split)
      rootSegment(id, at, side, dx * .44f, ds * .31f + .38f * (ds > 0 ? -1 : 1), radius * .42f, false);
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
                (.023f + .037f * rnd()) * (j ? .46f : 1), true);
  }
}
