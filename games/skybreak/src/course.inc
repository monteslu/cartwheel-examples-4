// Stitch a narrow contrasting band into each wind-folded course pennant.
// The pole holds one edge fixed. The trailing hem has more sag and twist.
static P fabric(P pole, P up, P across, P wind, float u, float v, float phase) {
  float wave = sinf(9.1f * u + 2.7f * v + phase) + .35f * cosf(16 * u - 5 * v + phase * 1.7f);
  float curl = u * (.083f * wave + .075f * v);
  P p = add(pole, mul(up, -.61f * v - u * (.075f + .041f * wave)));
  p = add(p, mul(across, .4f * u * (1 - .18f * v)));
  return add(p, mul(wind, .13f * u + curl));
}
static void pennant(P pole, P up, float lip, int side, bool warning, bool bonus) {
  P across = lateral(bearing(lip), side);
  P wind = unit(cross(across, up));
  if (side > 0)
    wind = mul(wind, -1);
  float phase = .73f * lip + side * 1.5f + route * 2.33f;
  float beam = cloudCover(pole);
  const float hems[] = {0, .035f, .18f, .32f, .5f, .66f, .81f, .89f, .96f, 1};
  for (int i = 0; i < 10; i++) {
    float u = i * .1f;
    P a = fabric(pole, up, across, wind, u, 0, phase);
    P b = fabric(pole, up, across, wind, u + .1f, 0, phase);
    for (int j = 1; j < 10; j++) {
      P c = fabric(pole, up, across, wind, u, hems[j], phase);
      P d = fabric(pole, up, across, wind, u + .1f, hems[j], phase);
      P normal = unit(cross(t3_vec3_sub(b, a), t3_vec3_sub(c, a)));
      float glow = fabsf(dot(day.direction, normal));
      float sun = .52f + beam * (.16f + .63f * glow);
      float seam = (j == 1 || j == 9 || i == 0 || i == 9) ? .59f : 1;
      Tint dye = t3_color_hex(j == 8 ? 0xffe7b8 : bonus ? 0x21ffed : warning ? 0xff2634 : 0xff7912);
      panel(a, b, d, c, lit(dye, sun * seam));
      a = c;
      b = d;
    }
  }
  rod(add(pole, mul(up, -.05f)), add(pole, mul(up, .025f)), .033f, .031f, 0xc3c8bb, 8);
}
// Break each painted chevron into short strips on the ground. Use
// the local cloud cover and vary the wear across each strip.
static void chevron(float s, float centre, int side, bool last) {
  P normal = uphillNormal(s, incline(s));
  Tint paint = t3_color_hex(last ? 0xff3923 : 0xffdc64);
  P row[2][3];
  for (int j = 0; j <= 15; j++) {
    float x = .018f + .49f * j / 15;
    P *now = row[j % 2], *prev = row[(j + 1) % 2];
    for (int k = 0; k < 3; k++) {
      float d = s - .69f * x - .092f * k;
      now[k] = add(ground(d, centre + side * x), mul(normal, .043f));
    }
    if (!j)
      continue;
    for (int k = 0; k < 2; k++) {
      float scuff = sinf(112 * x + 5 * s + 3 * k + side) * cosf(85 * x - 4 * s + side);
      float beam = cloudCover(now[k]);
      float glow = .64f + .44f * beam * fmaxf(0, dot(normal, day.direction));
      panel(prev[k], now[k], now[k + 1], prev[k + 1], lit(paint, glow * (.91f + .24f * scuff)));
    }
  }
}

// Follow the actual takeoff and landing contours. A straight bar through
// the bank is hidden on the high side and floats above the wheel rut.
static void lipPaint(float s, float centre, int side, unsigned dye) {
  float span = fminf(1.05f, edge(route, s) - side * centre);
  P normal = uphillNormal(s, incline(s));
  for (int j = 0; j < 9; j++) {
    float a = centre + side * span * (j / 9.f);
    float b = centre + side * span * ((j + .83f) / 9);
    rod(add(ground(s, a), mul(normal, .019f)), add(ground(s, b), mul(normal, .019f)), .041f, .041f, dye, 4);
  }
}
