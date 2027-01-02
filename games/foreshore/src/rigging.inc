// Draft the sail across its chord and ease the twist toward the head.
// The panel seams and a coloured reinforcement change with the boat.
static P sheetPoint(P tack, P clew, P head, P wind, float fullness, float rise, float span) {
  float u = 1 - rise;
  P edge = add(mul(tack, 1 - span), mul(clew, span));
  P point = add(mul(head, rise), mul(edge, u));
  float camber = (.98f - span) * span * 3.91f;
  return add(point, mul(wind, fullness * u * (camber + span * rise * .726f)));
}
static void sheet(P tack, P clew, P head, P wind, float draft, unsigned colour, unsigned band, int stripe) {
  coating = CLOTH;
  P row[7], next[7];
  for (int j = 0; j <= 6; j++)
    row[j] = sheetPoint(tack, clew, head, wind, draft, 0, j / 6.f);
  for (int k = 0; k < 10; k++) {
    Tint tint = t3_color_hex(k == stripe || k == stripe + 1 ? band : colour);
    for (int j = 0; j <= 6; j++)
      next[j] = sheetPoint(tack, clew, head, wind, draft, (k + 1) / 10.f, j / 6.f);
    for (int j = 0; j < 6; j++) {
      Tint tone = lit(tint, .916f + .138f * rnd());
      if (k == 9)
        tri(row[j], row[j + 1], head, tone);
      else
        panel(row[j], row[j + 1], next[j + 1], next[j], tone);
      if (k == 0 || k == stripe || k == 7)
        rod(row[j], row[j + 1], .026f, .026f, 0x7e6444, 4);
    }
    memcpy(row, next, sizeof row);
  }
}
// A broad reaching sail bellies out between two corners of the deck.
// The centre seam leads the luff and the leech. Radial panels converge
// at the masthead instead of tapering into a flat triangular flag.
static void spinnaker(P p, P u, P beam, P y, P head) {
  P previous[19], section[19];
  static const unsigned cloth[] = {0x203f5b, 0x3e8396, 0xd5e1df, 0xfff0ca, 0xd0d9d8, 0x276a81, 0x19314c};
  coating = CLOTH;
  for (int i = 0; i <= 16; i++) {
    float h = i / 16.f;
    float arc = sinf(3.141593f * h);
    for (int k = 0; k <= 18; k++) {
      float x = k / 9.f - 1;
      float fullness = 1 - x * x;
      float side = (.34f * (1 - h) + .195f * arc) * x;
      float along = .407f * (1 - h) + .461f * arc + .137f * fullness * (1 - h);
      float up = (.24f + .069f * fullness - .036f * x) * (1 - h);
      P cut = add(add(mul(beam, side + .117f * arc), mul(u, along)), mul(y, up));
      section[k] = add(add(mul(p, 1 - h), mul(head, h)), cut);
      if (!i || !k)
        continue;
      int strip = (k + 1) * 7 / 20;
      Tint dye = lit(t3_color_hex(cloth[strip]), .88f + .092f * x + .084f * arc);
      if (i == 16)
        tri(previous[k - 1], previous[k], head, dye);
      else
        panel(previous[k - 1], previous[k], section[k], section[k - 1], dye);
    }
    if (!i)
      for (int d = -1; d <= 1; d += 2)
        rod(section[d < 0 ? 0 : 18], add(add(p, mul(y, .101f)), mul(beam, d * .121f)),
            .017f, .013f, 0xa8976b, 4);
    memcpy(previous, section, sizeof section);
  }
}
static void boat(P p, float length, float angle, int sail, unsigned paint) {
  P travel = PT(sinf(angle), 0, -cosf(angle)), beam = PT(cosf(angle), 0, sinf(angle));
  P u = mul(travel, length), v = mul(beam, length), y = PT(0, length, 0);
  // Each station gives the sheer, beam and freeboard along the waterline.
  static const float mould[][3] = {{-.46f, .109f, .086f}, {-.407f, .142f, .091f}, {-.22f, .158f, .093f},
                                   {.03f, .161f, .094f},  {.18f, .147f, .096f},   {.326f, .119f, .103f},
                                   {.415f, .086f, .111f}, {.511f, .029f, .125f},  {.54f, .001f, .133f}};
  P hull[2][9][4];
  for (int k = 0; k < 9; k++) {
    P base = add(p, mul(u, mould[k][0]));
    for (int hand = 0; hand < 2; hand++) {
      P flank = mul(v, (hand * 2 - 1) * mould[k][1]);
      P *ring = hull[hand][k];
      ring[0] = add(base, mul(flank, .571f));
      ring[1] = add(add(base, mul(flank, .865f)), mul(y, .024f));
      ring[2] = add(add(base, mul(flank, .926f)), mul(y, .036f));
      ring[3] = add(add(base, flank), mul(y, mould[k][2]));
      if (k) {
        P *last = hull[hand][k - 1];
        unsigned colour[] = {0x1c2731, 0xf7e4ba, paint};
        coating = IRON;
        for (int m = 0; m < 3; m++)
          panel(last[m], ring[m], ring[m + 1], last[m + 1], t3_color_hex(colour[m]));
        rod(last[3], ring[3], .058f, .058f, 0xfef1dd, 5);
      }
    }
    if (k) {
      coating = TIMBER;
      panel(hull[0][k - 1][3], hull[1][k - 1][3], hull[1][k][3], hull[0][k][3], t3_color_hex(0x956644));
    }
  }
  coating = IRON;
  for (int j = 0; j < 3; j++)
    panel(hull[0][0][j], hull[1][0][j], hull[1][0][j + 1], hull[0][0][j + 1],
          t3_color_hex(j == 2 ? paint : 0x211e25));
  P cabin = add(p, mul(y, .086f)), roof = add(cabin, mul(y, sail < 0 ? .159f : .083f));
  P a = add(cabin, mul(u, -.249f)), b = add(cabin, mul(u, .188f));
  P c = add(roof, mul(u, -.201f)), d = add(roof, mul(u, .117f));
  P w = mul(v, .127f), trim = mul(v, .079f);
  unsigned cream = 0xe9e3da;
  panel(add(c, trim), add(c, mul(trim, -1)), add(d, mul(trim, -1)), add(d, trim), t3_color_hex(cream));
  for (int k = -1; k <= 1; k += 2) {
    P front = k > 0 ? b : a, top = k > 0 ? d : c;
    panel(add(front, w), add(front, mul(w, -1)), add(top, mul(trim, -1)), add(top, trim),
          t3_color_hex(cream));
    P left = add(a, mul(w, k)), right = add(b, mul(w, k));
    P half = add(add(cabin, mul(y, sail < 0 ? .073f : .041f)), mul(v, .102f * k));
    P low = add(half, mul(u, -.216f)), high = add(half, mul(u, .153f));
    panel(left, right, high, low, t3_color_hex(cream));
    panel(low, high, add(d, mul(trim, k)), add(c, mul(trim, k)), t3_color_hex(0x1f2530));
    if (sail >= 0)
      rod(add(p, mul(y, .813f)), add(add(p, mul(y, .095f)), mul(v, .161f * k)), .017f, .014f, 0x6a5956, 4);
  }
  if (sail < 0) {
    // Short wheelhouse, exhaust, radar pole and an amber riding light
    // distinguish the working boats from the sailing dinghies.
    P mast = add(roof, mul(u, -.157f)), peak = add(mast, mul(y, .219f));
    rod(mast, peak, .069f, .047f, 0x182434, 7);
    rod(add(peak, mul(v, -.096f)), add(peak, mul(v, .096f)), .061f, .062f, 0x93a5a7, 6);
    P exhaust = add(add(cabin, mul(u, -.273f)), mul(v, .088f));
    rod(exhaust, add(exhaust, mul(y, .234f)), .128f, .099f, 0x281e23, 7);
    coating = WINDOW_LIGHT;
    rod(peak, add(peak, PT(0, .19f, 0)), .092f, .101f, 0xffbd74, 6);
    return;
  }
  P bow = add(add(p, mul(u, .533f)), mul(y, .118f));
  float mastHeight = sail == 4 ? .953f : sail == 5 ? 1.283f : sail == 6 ? 1.636f : 1.097f + .32f * rnd();
  P h = add(p, mul(y, mastHeight));
  P boom = add(p, mul(y, .214f));
  P tack = add(boom, mul(u, sail == 4 ? -.286f : -.422f));
  rod(cabin, h, .069f, .04f, 0xe1d9c7, 7);
  rod(boom, tack, .058f, .047f, 0x544035, 5);
  rod(bow, h, .021f, .014f, 0x6e5951, 4);
  rod(h, add(add(p, mul(u, -.421f)), mul(y, .094f)), .024f, .013f, 0x493c3b, 4);
  if (sail == 4) {
    // A low tanbark ketch, with a separate mizzen aft of the cabin.
    P aft = add(p, mul(u, -.338f));
    P foot = add(aft, mul(y, .173f)), peak = add(aft, mul(y, .74f));
    P end = add(foot, mul(u, -.265f));
    rod(add(aft, mul(y, .09f)), peak, .051f, .033f, 0x5b3920, 7);
    rod(foot, end, .048f, .033f, 0x643d21, 5);
    sheet(foot, end, peak, beam, length * .043f, 0x923317, 0x5e2818, 0);
    sheet(boom, tack, h, beam, length * .063f, 0xb25223, 0xc8642a, 7);
    sheet(add(boom, mul(u, .058f)), bow, add(h, mul(y, -.141f)), beam, length * .056f,
          0xf2deac, 0xead29a, 2);
  } else if (sail == 5) {
    sheet(boom, tack, h, beam, length * .058f, 0xe2dfd8, 0x0f3648, 8);
    spinnaker(p, u, v, y, h);
  } else if (sail == 6) {
    // A high-aspect mainsail with a squared head and carbon battens.
    P top = add(h, mul(u, -.153f));
    sheet(boom, tack, top, beam, length * .047f, 0x3e4955, 0xe6ba47, 1);
    sheet(boom, h, top, beam, length * .009f, 0x384258, 0x384258, 8);
    rod(top, h, .043f, .029f, 0x1d2637, 5);
    rod(tack, top, .026f, .021f, 0xc4cdcd, 4);
  } else if (sail) {
    P cinch = add(h, mul(y, -.071f));
    unsigned accent = (unsigned[]){0x2f6581, 0xce4e1c, 0x902619, 0x2a4158}[sail % 4];
    unsigned flax = sail == 3 ? 0xeab67a : 0xffedd0;
    sheet(boom, tack, cinch, beam, length * .072f, flax, accent, (int)(rnd() * 5) + 1);
    sheet(add(boom, mul(u, .047f)), add(bow, mul(y, .018f)), add(cinch, mul(y, -.094f)), beam, length * .094f,
          sail == 1 ? 0xe37b3b : 0xffe4b3, 0xede3c9, 3 + (int)(rnd() * 3));
  } else {
    rod(boom, tack, .185f, .132f, rnd() > .51f ? 0x26416a : 0xb97a5a, 7);
    coating = WINDOW_LIGHT;
    rod(h, add(h, PT(0, .117f, 0)), .056f, .071f, 0xffbd49, 5);
  }
}
