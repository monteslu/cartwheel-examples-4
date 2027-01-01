// All measurements start on the same river survey as the tower map.
// The decks meet the two abutments of the road on either side. The
// middle spans stand well clear of the marked navigation channel.
static P quayside(float u, float v) {
  return PT(TOWN_X + (u / 660.f - .5f) * TOWN_SPAN, TOWN_Y, TOWN_Z + (v / 660.f - .5f) * TOWN_SPAN);
}
static void beamBetween(P a, P b, float width, float thickness, Tint colour) {
  P run = t3_vec3_sub(b, a);
  P side = mul(unit(PT(-run.z, 0, run.x)), width);
  P below = PT(0, -thickness, 0);
  P p = add(a, side), q = add(b, side), r = t3_vec3_sub(b, side), s = t3_vec3_sub(a, side);
  townWall(p, q, r, s, colour, 1, -1);
  townWall(p, q, add(q, below), add(p, below), colour, 1, -1);
  townWall(s, r, add(r, below), add(s, below), colour, 1, -1);
}
static float deckLevel(int style, float t) {
  float foot = style == 2 ? .217f : .164f;
  return (style == 2 ? 29 : 21) * turnProgress(fminf(1 - t, t) / foot);
}
static void crossing(P start, P end, int style) {
  Tint deck = t3_color_hex(0x797575), wall = t3_color_hex(0xcbbe98);
  Tint steel = t3_color_hex(style == 2 ? 0x436979 : 0x95462c);
  P span = t3_vec3_sub(end, start);
  P side = unit(PT(-span.z, 0, span.x));
  P axis = unit(span);
  float height = style == 2 ? 29 : 21;
  float width = style == 2 ? 12 : style == 1 ? 8.7f : 6.9f;
  float foot = style == 2 ? .217f : .164f;
  for (int k = 0; k < 2; k++) {
    float t = k ? 1 - foot : foot;
    P low = add(start, mul(span, t));
    block(low, mul(side, width + 3), mul(axis, 5.1f), height - 1, wall, 21, 30);
    if (style != 2)
      continue;
    for (int e = -1; e <= 1; e += 2) {
      P post = add(low, mul(side, e * width));
      post.y += height - 1;
      block(post, mul(side, 2.43f), mul(axis, 3.5f), 59, steel, 9, 28);
      post.y += 59;
      block(post, mul(side, 2.61f), mul(axis, 3.7f), 4, wall, 12, 9);
    }
    low.y += height + 50;
    beamBetween(add(low, mul(side, -width)), add(low, mul(side, width)), 1.95f, 4, steel);
  }
  P front = start, ahead = front;
  for (int k = 1; k <= 32; k++) {
    float t = k / 32.f;
    P p = add(start, mul(span, t));
    p.y += deckLevel(style, t);
    beamBetween(front, p, width, 3.5f, deck);
    for (int e = -1; e <= 1; e += 2) {
      P shift = mul(side, e * (width - .5f));
      shift.y = 1.27f;
      beamBetween(add(front, shift), add(p, shift), .62f, 1.7f, wall);
    }
    if (style == 2) {
      P cable = p;
      float curl = (.5f - t) / (.5f - foot);
      cable.y = TOWN_Y + height + 6 + 52 * curl * curl;
      if (fabsf(curl) > 1)
        cable.y = TOWN_Y + (height + 58) * fminf(1 - t, t) / foot;
      for (int e = -1; e <= 1; e += 2) {
        P shift = mul(side, e * width);
        beamBetween(add(ahead, shift), add(cable, shift), .73f, 1.37f, steel);
        if (fabsf(curl) < 1 && (k & 1) == 0)
          block(add(p, shift), mul(axis, .51f), mul(side, .51f), cable.y - p.y, steel, 2, 92);
      }
      ahead = cable;
    }
    front = p;
  }
}
// Stone quays trace the individual bends of the river. Give the old
// port a stepped river wall, leafy promenades, a few passenger piers
// and laid-up workboats. Keep the fairway open for the moving ferries.
static P riverBank(float v, int side) { return quayside(riverX(v) + side * riverWidth(v), v); }
static void embankments(void) {
  seed = 0x423abccu;
  material(METRO);
  for (int side = -1; side <= 1; side += 2) {
    for (int v = -309; v < 639; v += 2) {
      P a = riverBank(v, side), b = riverBank(v + 2, side);
      P axis = unit(t3_vec3_sub(b, a)), inland = mul(PT(axis.z, 0, -axis.x), side);
      float h = 2.86f * turnProgress((v + 309) / 12.f) * turnProgress((639 - v) / 16.f);
      Tint marble = lit(t3_color_hex(0xbeb49b), .52f + .26f * rnd());
      a.y += h;
      b.y += h;
      P off = mul(inland, 1.96f);
      beamBetween(add(a, off), add(b, off), 2.13f, 3.44f, marble);
      P lip = add(mul(inland, .21f), PT(0, .42f, 0));
      beamBetween(add(a, lip), add(b, lip), .44f, .82f, lit(marble, 1.59f));
      // Break up the walks at ferry stops and bridge approaches.
      float grove = tuftField(v * .045f, 9.21f * side);
      if (grove > .07f && rnd() < .76f) {
        P trunk = add(a, add(mul(inland, 6.4f + 1.63f * rnd()), mul(axis, 4 + 4 * rnd())));
        if (inStreet(add(trunk, mul(inland, 12)), 1.3f) || inPlaza(trunk) || underCliff(trunk, 8))
          continue;
        float radius = 3.2f + 1.2f * grove + 2 * rnd();
        estateTree(trunk, radius, 3.14f * rnd(), lit(t3_color_hex(0x4a7027), .57f + .47f * rnd()),
                   1.95f * radius + 3 * rnd());
      }
    }
  }
  static const int berth[][3] = {{-1, -187, 57}, {-1, -171, 36}, {1, -119, 67}, {1, -66, 43},  {-1, -40, 82},
                                 {1, -25, 47},   {-1, 10, 61},   {1, 59, 37},   {-1, 76, 64},  {-1, 127, 31},
                                 {1, 134, 46},   {1, 142, 28},   {-1, 168, 73}, {-1, 179, 42}, {1, 210, 53},
                                 {1, 229, 67},   {-1, 248, 45},  {-1, 312, 37}, {1, 321, 89},  {-1, 371, 59},
                                 {1, 375, 43},   {1, 454, 63},   {1, 465, 54},  {-1, 483, 37}, {-1, 492, 30},
                                 {-1, 501, 72},  {1, 521, 34},   {1, 579, 47},  {-1, 614, 21}, {-1, 621, 50}};
  for (unsigned i = 0; i < sizeof berth / sizeof *berth; ++i) {
    int side = berth[i][0], v = berth[i][1];
    P a = riverBank(v, side), axis = unit(t3_vec3_sub(riverBank(v + 2, side), riverBank(v - 2, side)));
    P out = mul(PT(-axis.z, 0, axis.x), side);
    float length = berth[i][2] * .5f;
    P jetty = add(a, mul(out, 4.3f));
    block(jetty, mul(out, 6), mul(axis, length * .95f), 1.84f, t3_color_hex(0x947b60), 20, 16);
    P bow = add(jetty, mul(out, 12.8f));
    Tint paint = t3_color_hex(i % 5 == 0 ? 0xb65339 : i % 4 == 1 ? 0x506172 : 0x35616a);
    P deck = mul(out, length * .086f + 2.1f);
    block(bow, deck, mul(axis, length), 2.6f, paint, 14, 8);
    bow.y += 2.6f;
    P cabin = add(bow, mul(axis, -length * (.11f + .32f * rnd())));
    block(cabin, mul(deck, .88f), mul(axis, length * (.21f + .25f * rnd())), 2.88f, t3_color_hex(0xebe2d2),
          1.32f, 3);
    cabin.y += 2.88f;
    block(cabin, mul(deck, .55f), mul(axis, length * .12f), 1.76f, paint, 1.6f, 8);
  }
  flush();
}
static void crossings(void) {
  embankments();
  material(METRO);
  for (int i = 0; i < CROSSINGS; ++i) {
    const Avenue *a = &avenues[i];
    crossing(junction(a, a->deck), junction(a, a->deck + 1), a->style);
  }
  flush();
}
// Coordinates of the main channel at 20-unit intervals. Keep a separate
// lane for upstream traffic. Distances and wakes stay on the river plane
// even when the player changes cameras or winds a replay backwards.
static const float channel[] = {-37, -45, -56, -62, -55, -39, -11, 13,  25,  24,  15,  -11, -32,
                                -46, -45, -40, -32, -11, 7,   26,  43,  60,  79,  100, 120, 139,
                                155, 169, 179, 184, 182, 177, 169, 154, 128, 103, 83,  72,  68,
                                69,  74,  80,  95,  111, 124, 137, 155, 169, 177, 181, 183};
static float riverX(float v) {
  v += 340;
  int i = (int)floorf(v / 20);
  int last = (int)(sizeof channel / sizeof *channel) - 1;
  if (i < 1)
    return channel[1];
  if (i >= last - 1)
    return channel[last - 1];
  return laneCurve(channel[i - 1], channel[i], channel[i + 1], channel[i + 2], v / 20 - i);
}
typedef struct {
  float start, rate, length;
  unsigned colour;
} Voyage;
static const Voyage sailing[] = {{71, 1.29f, 54, 0x335969},  {169, -.88f, 78, 0x9a3828},
                                 {218, .78f, 87, 0x244658},  {306, -1.46f, 42, 0xe3502d},
                                 {382, 1.18f, 47, 0x365a7c}, {504, -.72f, 91, 0x916244},
                                 {556, .86f, 61, 0x3a6772}};
enum { VESSELS = sizeof sailing / sizeof sailing[0] };
static t3_object *boat[VESSELS];
static void deckFace(P a, P b, P c, P d, Tint colour) {
  vertex(a, colour, 0, -2);
  vertex(b, colour, 0, -2);
  vertex(c, colour, 0, -2);
  vertex(c, colour, 0, -2);
  vertex(d, colour, 0, -2);
  vertex(a, colour, 0, -2);
}
static void deckhouse(float w, float first, float last, float y, float h, Tint coat, Tint roof) {
  P cell[4] = {PT(-w, y, first), PT(w, y, first), PT(w, y, last), PT(-w, y, last)};
  P up = PT(0, h, 0);
  for (int i = 0; i < 4; i++) {
    P a = cell[i], b = cell[(i + 1) % 4];
    deckFace(a, b, add(b, up), add(a, up), coat);
  }
  deckFace(add(cell[0], up), add(cell[1], up), add(cell[2], up), add(cell[3], up), roof);
}
static void launchFerries(void) {
  material(METRO);
  const Tint ice = t3_color_hex(0xfffcdf), glass = t3_color_hex(0x183545);
  for (int i = 0; i < VESSELS; ++i) {
    float half = sailing[i].length * .5f;
    float w = 3.7f + .081f * half;
    Tint paint = t3_color_hex(sailing[i].colour);
    deckhouse(w, -.57f * half, half, 0, 4, paint, lit(ice, .67f));
    for (int e = -1; e <= 1; e += 2) {
      P a = PT(w * e, 4, -.57f * half), b = PT(1.08f * e, 4, -half);
      deckFace(a, b, PT(0, 4, -half), PT(0, 4, -.57f * half), ice);
      deckFace(a, b, PT(0, 0, -.87f * half), PT(a.x, 0, a.z), paint);
      // Foam tapers to a point along each arm of the wake.
      for (int j = 0; j < 23; j++) {
        float t = j / 23.f, v = (j + 1) / 23.f;
        float drift = 51 * sailing[i].rate;
        float x = w + t * 15;
        float z = t * fabsf(drift) + half * .65f;
        float width = 3.9f * (1 - t) + .99f * tuftValue(i + e, j);
        float l = v * fabsf(drift) + half * .65f;
        float light = .42f * (1 - t) * (1 + .52f * tuftValue(i, j));
        deckFace(PT(e * x, .11f, z), PT(e * (x + width), .11f, z), PT(e * (x + .65f + width * .81f), .11f, l),
                 PT(e * (x + .65f), .11f, l), (Tint){light + .042f, light + .103f, light + .132f});
      }
    }
    deckhouse(w * .87f, -.29f * half, .74f * half, 4, 3, glass, ice);
    deckhouse(w * .61f, -.19f * half, .13f * half, 7, 3, glass, paint);
    if (half > 28)
      deckhouse(w * .38f, .31f * half, .54f * half, 7, 4, paint, glass);
    boat[i] = flush();
  }
}
static void riverTraffic(void) {
  for (int i = 0; i < VESSELS; ++i) {
    float rate = sailing[i].rate;
    float v = sailing[i].start + rate * (g.tick / 60.f);
    bool seen = v > 25 && v < 631;
    boat[i]->visible = seen;
    if (!seen)
      continue;
    float dx = riverX(v + 2) - riverX(v - 2);
    float yaw = atan2f(copysignf(1, rate) * dx, -copysignf(4, rate));
    P p = add(quayside(riverX(v), v), lateral(yaw, 22));
    t3_object_set_position(boat[i], p.x, p.y, p.z);
    t3_object_set_rotation(boat[i], 0, -yaw, 0);
  }
}
