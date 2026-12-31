// Fines collect in muted, damp channels. The path of each channel is
// continuous across streaming boundaries, in course metres.
static void weatherTread(int id) {
  memset(damp, 0, sizeof damp);
  for (int j = 0; j < CONTACT; ++j) {
    float s = id * METRES + (j + .5f) * METRES / CONTACT;
    float left = margin(s, -1), right = margin(s, 1);
    float wet = turnProgress(.44f + .83f * tuftField(s * .36f, 13.4f + route));
    float line = .11f * sinf(s * .79f) + .065f * tuftField(s * 1.2f, 4.4f);
    float branch = line + .22f * tuftField(s * .51f, 1.1f) - .12f;
    for (int i = (int)((.5f - left / 7) * CONTACT); i < (.5f + right / 7) * CONTACT; ++i) {
      float x = 7 * ((i + .5f) / CONTACT - .5f);
      float grain = tuftField(x * 38, s * 28);
      float bed = tuftField(x * 7, s * 3.7f);
      float groove = (x - line + .025f * bed + .009f * grain) * 17;
      float rut = (x - branch + .015f * grain) * 24;
      float edge = fabsf(x) / (x < 0 ? left : right);
      float strength = (.16f + .32f * wet) / (1 + groove * groove) + .21f * wet / (1 + rut * rut);
      if (route != CATHEDRAL && !(j & 1) && i >= 96 && i < 288) {
        // Saturated fines collect in shallow, broken ribbons. Gravel
        // pokes through and breaks the reflection at the scale of a lug.
        float pool = turnProgress(1.6f * wet + .74f * bed + .31f * grain - .71f);
        float film = pool * turnProgress(3.7f * strength + .48f * bed + .22f * grain - .12f);
        uint8_t *pixel = damp[j / 2][i - 96];
        pixel[0] = pixel[1] = pixel[2] = 255;
        pixel[3] = (uint8_t)(217 * film);
      }
      strength += .12f * edge + .14f * bed + .13f * grain;
      contactMap[j][i][3] = (uint8_t)(255 * fminf(.72f, fmaxf(0, strength)));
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
  if (route >= CATHEDRAL)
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
