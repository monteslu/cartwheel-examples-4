// Chips fracture along a bedding plane. The outline below ground
// is wider than the broken top. The angle, cut and amount above
// the soil vary independently for each stone.
static void shaleFace(P a, P b, P c, Tint mineral, float light, float foot, float shoulder) {
  P axis = cross(t3_vec3_sub(b, a), t3_vec3_sub(c, a));
  if (dot(axis, axis) < 1.e-15f)
    return;
  Tint color = daylight(mineral, unit(axis), light);
  vertex(a, lit(color, foot), 0, 0);
  vertex(b, lit(color, shoulder), 0, 0);
  vertex(c, color, 0, 0);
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
  P low[7], high[7];
  for (int i = 0; i < corners; i++) {
    float a = 6.283185f * (i + .52f * rnd()) / corners;
    float u = cosf(a), v = sinf(a);
    float h = top * (.92f + tilt * u + bank * v + .21f * (rnd() - .5f));
    P lateral = add(mul(axis, longSide * u), mul(minor, shortSide * v));
    float length = .86f + .25f * rnd();
    low[i] = add(foot.base, add(mul(foot.normal, -.144f * size), mul(lateral, length)));
    high[i] = add(add(foot.base, offset), add(mul(foot.normal, h), mul(lateral, taper * length)));
  }
  // A scuffed upper face picks up dust from the rut. Occlusion
  // belongs at the buried lip rather than at the centre of a cone.
  Tint cap = blendSun(mineral, (Tint){.178f, .132f, .094f}, .17f + .27f * pressed);
  for (int i = 0; i < corners; i++) {
    int j = (i + 1) % corners;
    Tint side = lit(mineral, .63f + .24f * rnd());
    shaleFace(low[i], low[j], high[i], side, light, .27f, .29f);
    shaleFace(low[j], high[j], high[i], side, light, .29f, .96f);
    if (i >= 1 && j)
      shaleFace(high[0], high[i], high[j], cap, light, .97f, .97f);
  }
  imprint(t, x, foot, fmaxf(shortSide * 1.65f, longSide * 1.14f), top, light);
}
static void brokenStone(Footing foot, float t, float x, float s, float r, float transmission, float shade) {
  float lane = wheelRut(s);
  float fork = outsideLine(route, s);
  float gap = fabsf(x - lane);
  if (fork < -.26f)
    gap = fminf(gap, fabsf(x - fork));
  float pressed = 1 - turnProgress((gap - .044f) * 6.42f);
  float chips = tuftField(s * .87f + .47f * x, 2.17f * x + s * .32f);
  if (rnd() < .69f * pressed || (chips < -.38f && rnd() < .54f))
    return;
  float quartz = tuftField(1.26f * s - .36f * x, 2.3f * x - s * .11f);
  float light = turnProgress(.398f + .28f * quartz + .79f * (rnd() - .5f));
  Tint tone = blendSun((Tint){.071f, .045f, .031f}, (Tint){.277f, .213f, .152f}, light);
  float dust = .17f + .16f * chips;
  Tint mica = blendSun(tone, (Tint){.155f, .158f, .151f}, dust);
  float size = (.007f + (.018f + .034f * r) * rnd() * rnd()) * (1 + .39f * chips) * (1 - .47f * pressed);
  shale(foot, t, x, size, transmission, lit(mica, shade), pressed);
}
