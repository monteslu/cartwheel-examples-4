// Chips fracture along a bedding plane. The outline below ground
// is wider than the broken top. The angle, cut and amount above
// the soil vary independently for each stone.
// Up to seven corners, two broken rings, and a fan of five triangles.
enum { SHALE_VERTS = 3 * (7 * 4 + 5) };
static void shaleFace(P a, P b, P c, Tint mineral, float light, float foot, float shoulder) {
  P axis = cross(t3_vec3_sub(b, a), t3_vec3_sub(c, a));
  if (dot(axis, axis) < 1.e-15f)
    return;
  Tint color = daylight(mineral, unit(axis), light);
  // Mineral bands continue through the cut. Adjacent facets meet
  // at the same vein and the lower contact edge stays in shade.
  float veinA = tuftField(92 * a.x - 58 * a.z, 85 * a.y + 32 * a.z);
  float veinB = tuftField(92 * b.x - 58 * b.z, 85 * b.y + 32 * b.z);
  float veinC = tuftField(92 * c.x - 58 * c.z, 85 * c.y + 32 * c.z);
  vertex(a, lit(color, foot * (1 + .272f * veinA)), 0, 0);
  vertex(b, lit(color, shoulder * (1 + .272f * veinB)), 0, 0);
  vertex(c, lit(color, 1 + .272f * veinC), 0, 0);
  bend[n - 3] = bend[n - 2] = bend[n - 1] = 3583.f / 2048;
}
static void shale(Footing foot, float t, float x, float size, float light, Tint mineral, float pressed) {
  float strike = 6.283185f * rnd();
  P axis = add(mul(foot.across, cosf(strike)), mul(foot.uphill, sinf(strike)));
  P minor = cross(foot.normal, axis);
  float tilt = .59f * (rnd() - .5f), bank = .43f * (rnd() - .5f);
  float depth = .18f + .56f * rnd() * rnd();
  float longSide = size * (.68f + .74f * rnd());
  float shortSide = size * (.31f + .53f * rnd());
  float top = size * depth * (1 - .61f * pressed);
  float taper = .34f + .54f * rnd();
  P offset = add(mul(axis, longSide * (rnd() - .5f) * .37f), mul(minor, shortSide * (rnd() - .5f) * .35f));
  int corners = 4 + (int)(4 * rnd());
  P low[7], high[7], seam[7];
  // Water scours the upper edges of loose plates. Keep a clean split
  // on buried slivers and on the very fine grit swept to the margins.
  float cut = turnProgress((size - .008f) * 111.f);
  bool weathered = cut > 0 && depth > .205f;
  float wear = (.17f + .32f * shortSide / size) * cut;
  float vein = .57f * tilt + .22f * bank;
  float glaze[7];
  for (int i = 0; i < corners; i++) {
    float a = 6.283185f * (i + .52f * rnd()) / corners;
    float u = cosf(a), v = sinf(a);
    float h = top * (.92f + tilt * u + bank * v + .21f * (rnd() - .5f));
    P lateral = add(mul(axis, longSide * u), mul(minor, shortSide * v));
    float length = .86f + .25f * rnd();
    low[i] = add(foot.base, add(mul(foot.normal, -.144f * size), mul(lateral, length)));
    float nick = fminf(1, fabsf(u * bank - v * tilt + 2.29f * (length - .98f)));
    float lip = wear * (.21f + .79f * nick);
    P face = add(foot.base, offset);
    high[i] = add(face, add(mul(foot.normal, h), mul(lateral, taper * length * (1 - lip * .63f))));
    if (weathered) {
      float rim = taper + (1 - taper) * (.345f + .37f * nick);
      seam[i] = add(add(foot.base, mul(offset, .79f)),
                    add(mul(foot.normal, h * (.74f - .29f * nick)), mul(lateral, rim * length)));
      // Bleached calcite is exposed on just the freshly split edges.
      glaze[i] = turnProgress(3.89f * (.18f - fabsf(.52f * u + vein * v - .21f)));
    }
  }
  // A scuffed upper face picks up dust from the rut. Occlusion
  // belongs at the buried lip rather than at the centre of a cone.
  Tint cap = blendSun(mineral, (Tint){.178f, .132f, .094f}, .17f + .27f * pressed);
  for (int i = 0; i < corners; i++) {
    int j = (i + 1) % corners;
    Tint side = lit(mineral, .75f + .24f * rnd());
    P p = weathered ? seam[i] : high[i], q = weathered ? seam[j] : high[j];
    shaleFace(low[i], low[j], p, side, light, .31f, .38f);
    shaleFace(low[j], q, p, side, light, .38f, .96f);
    if (weathered) {
      Tint chip = blendSun(lit(cap, 1.18f), (Tint){.295f, .272f, .239f}, glaze[i]);
      shaleFace(p, q, high[i], chip, light, .86f, .93f);
      shaleFace(q, high[j], high[i], chip, light, .94f, 1.09f);
    }
    if (i >= 1 && j)
      shaleFace(high[0], high[i], high[j], cap, light, 1.02f, .92f);
  }
  imprint(t, x, foot, fmaxf(shortSide * 1.48f, longSide * 1.07f), top, light);
}
static void brokenStone(Footing foot, float t, float x, float s, float r, float transmission, float shade) {
  float gap;
  if (openSlope && ridgeMeadow(s) > 0) {
    MeadowTrail path = meadowTrail(s);
    gap = fabsf(x - (secondLine(path, x) ? path.cut : path.line));
  } else {
    float fork = wornLine(s);
    gap = fabsf(x - wheelRut(s));
    if (fork < -.26f)
      gap = fminf(gap, fabsf(x - fork));
  }
  float pressed = 1 - turnProgress((gap - .044f) * 6.42f);
  float chips = tuftField(s * .87f + .47f * x, 2.17f * x + s * .32f);
  if (rnd() < .69f * pressed || (chips < -.38f && rnd() < .54f))
    return;
  float quartz = tuftField(1.26f * s - .36f * x, 2.3f * x - s * .11f);
  float light = turnProgress(.398f + .28f * quartz + .79f * (rnd() - .5f));
  Tint tone = blendSun((Tint){.097f, .069f, .047f}, (Tint){.39f, .317f, .251f}, light);
  float dust = .17f + .16f * chips;
  Tint mica = blendSun(tone, (Tint){.155f, .158f, .151f}, dust);
  float size = (.007f + (.018f + .034f * r) * rnd() * rnd()) * (1 + .39f * chips) * (1 - .47f * pressed);
  shale(foot, t, x, size, transmission, lit(mica, shade), pressed);
}
