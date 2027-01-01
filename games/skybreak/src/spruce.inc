// The trees in the saddle sit close enough to look under their
// branches on the pass. A bent stem carries uneven whorls of boughs.
// The gaps and the swept side of the crown follow the local wind.
static void mountainSpruce(P foot, float h, float spread, float angle, float bare, float lean, float light,
                           float age) {
  const float pi = 3.14159265f;
  const float exposure = tuftField(foot.x * .032f, foot.z * .064f + 1.54f);
  const float wind = .76f + .87f * exposure;
  const float gale = turnProgress(.54f + .54f * exposure + .43f * (rnd() - .5f));
  const float mature = turnProgress((.46f - age) * 3.4f);
  const float trunk = h * (.010f + .0052f * mature + .0051f * rnd());
  const float radius = spread * (1.07f + .37f * rnd() - .21f * gale);
  P drift = lateral(wind, .104f * gale * h);
  P bend = add(drift, lateral(angle, h * (.094f + .078f * mature) * lean));
  float beam = cloudCover(add(foot, PT(0, .73f * h, 0)));
  intercept(foot, radius, h);
  float warmth = turnProgress(.41f + .47f * mature + .46f * exposure + .42f * (rnd() - .54f));
  Tint bark = blendSun((Tint){.75f, .78f, .87f}, (Tint){1.22f, 1.03f, .83f}, warmth);
  Tint wax = blendSun((Tint){.63f, 1.01f, 1.19f}, (Tint){1.34f, 1.13f, .63f}, warmth);
  // Keep the grain joined at each ring. Scallop the buried root flare
  // more deeply than the narrow stem hidden by the upper branches.
  int sides = 7 + (int)(rnd() * 3);
  float ridges[11];
  for (int i = 0; i < sides; i++)
    ridges[i] = rnd() - .5f;
  ridges[sides] = ridges[0];
  float u = .019f + (rnd() < .7f ? 0 : .25f) + .043f * rnd();
  float open = .115f + .41f * bare + .114f * mature;
  for (int row = 0; row < 4; row++) {
    float t = row == 0 ? 0 : row == 1 ? .181f : row == 2 ? .39f : .66f;
    float z = row == 0 ? .181f : row == 1 ? .39f : row == 2 ? .66f : .996f;
    P a = stemAt(foot, bend, h, t), b = stemAt(foot, bend, h, z);
    float lastU = u, bottom = .989f - t * .226f, top = .989f - z * .226f;
    P l = a, r = b;
    Tint prev = bark;
    for (int i = 0; i <= sides; i++) {
      float f = (float)i / sides;
      P normal = lateral(angle + 2 * pi * f, 1);
      float grooved = 1 + .27f * ridges[i];
      float flare = row == 0 ? .96f + .74f * ridges[i] : 0;
      P m = add(a, mul(normal, trunk * (grooved * (1 - .949f * t) + flare)));
      P n = add(b, mul(normal, trunk * grooved * (1 - .949f * z)));
      Tint litSide = daylight(lit(bark, 1.28f + .41f * ridges[i]), normal, beam);
      Tint c = lit(litSide, (.92f - .58f * turnProgress((z - open) * 3)) * (.59f + .41f * light));
      float uv = u + f * .154f;
      if (i) {
        vertex(l, prev, lastU, bottom);
        vertex(m, c, uv, bottom);
        vertex(r, prev, lastU, top);
        vertex(m, c, uv, bottom);
        vertex(n, c, uv, top);
        vertex(r, prev, lastU, top);
      }
      l = m;
      r = n;
      prev = c;
      lastU = uv;
    }
  }
  int whorls = 10 + (int)(h * .49f + rnd() * 4.2f);
  float crown = .41f + rnd() * .56f;
  float skirt = .226f + rnd() * .355f;
  float snap = .19f + .53f * rnd();
  for (int j = 0; j < whorls; ++j) {
    float t = (j + .56f * rnd()) / whorls;
    float level = open + (.976f - open) * t;
    float shape = 1 - t * (crown + (1 - crown) * t);
    float length = radius * (shape + .074f) * (.75f + .51f * rnd());
    int arms = 4 + (int)(rnd() * (4.3f - t));
    angle += 1.54f + 1.64f * rnd();
    for (int i = 0; i < arms; ++i) {
      float a = angle + (i + .49f * rnd()) * (2 * pi / arms);
      float swept = cosf(a - wind);
      if (rnd() < .068f + .21f * mature * (1 - t) + .086f * gale * (1 - swept))
        continue;
      P limb = lateral(a, 1), side = along(a, 1);
      P start = stemAt(foot, bend, h, level + (rnd() - .5f) * .037f);
      float out = length * (.79f + .41f * rnd()) * (1 + gale * .29f * swept);
      float drop = out * (skirt * (1 - t) + .46f * (rnd() - .5f) - .61f * t);
      P end = add(add(start, mul(limb, out)), add(mul(side, (.33f * rnd() - .16f) * out), PT(0, -drop, 0)));
      P knee = add(mul(start, .36f), mul(end, .64f));
      knee.y -= (.038f + .219f * rnd()) * out;
      float sun = fmaxf(0, dot(limb, day.direction)) * beam;
      float shade = .38f + .46f * t + .29f * (1 - fabsf(snap - t));
      Tint base = lit(wax, shade * light * (.79f + .51f * rnd()));
      Tint dark = lit(base, .22f + .13f * beam);
      Tint bright = lit(base, .78f + .74f * beam + 1.04f * sun);
      float tex = rnd() < .52f ? .125f : .375f;
      // Short branches droop away from the main stem. A single flat
      // spray across a whole bough would leave a blade-like silhouette.
      // Seat every fork along the bent axis, then twist the last fans.
      float w = .011f * out + .00096f * h;
      P spine = PT(0, w, 0);
      P crossArm = mul(side, w);
      float barkU = u + rnd() * .142f;
      for (int face = 0; face < (t < .57f ? 2 : 1); face++) {
        P r = face ? crossArm : spine;
        P a0 = add(start, r), a1 = add(start, mul(r, -1));
        P b0 = add(knee, mul(r, .56f)), b1 = add(knee, mul(r, -.56f));
        Tint wood = lit(bark, .41f + .39f * t);
        vertex(a0, wood, barkU, .882f);
        vertex(a1, wood, barkU + .011f, .882f);
        vertex(b1, wood, barkU + .011f, .924f);
        vertex(a0, wood, barkU, .882f);
        vertex(b1, wood, barkU + .011f, .924f);
        vertex(b0, wood, barkU, .924f);
      }
      int forks = 5 + (int)(rnd() * 2.97f) + (t < .44f);
      float green = .14f + .064f * rnd();
      for (int k = 0; k < forks; k++) {
        float offset = .094f + .76f * (k + .62f * rnd()) / forks;
        P root = add(mul(start, 1 - offset), mul(end, offset));
        root.y -= sinf(pi * offset) * .104f * out;
        float span = out * (.47f + .247f * rnd()) * (1.21f - .57f * offset);
        float spread = (k & 1) ? 1 : -1;
        P arm = add(mul(side, spread * (.41f + .32f * rnd())), mul(limb, .24f + .34f * rnd()));
        arm.y = -.83f + .53f * t + .67f * rnd();
        P fork = add(root, mul(arm, span));
        float angle = (rnd() - .5f) * 1.74f;
        P axis = add(mul(side, cosf(angle)), PT(0, sinf(angle), 0));
        axis = mul(add(axis, mul(limb, -.57f * spread)), .47f * span + .0032f * h);
        P last = mul(add(axis, PT(0, .116f * span, 0)), .87f);
        float litTip = .63f + .61f * offset + .37f * rnd();
        sprayFace(root, fork, axis, last, rnd() < .51f ? tex : .5f - tex, lit(dark, 1.18f),
                  lit(bright, litTip));
      }
      P tip = add(end, PT(0, .086f * out, 0));
      P up = mul(add(PT(0, 1, 0), mul(side, rnd() - .5f)), green * out + .003f * h);
      sprayFace(knee, tip, up, mul(up, .73f), tex, lit(base, .71f), bright);
      P across = mul(add(side, PT(0, .79f * rnd() - .4f, 0)), green * out + .003f * h);
      sprayFace(knee, tip, across, mul(across, .57f), .5f - tex, lit(base, .41f), lit(bright, 1.11f));
    }
  }
}
