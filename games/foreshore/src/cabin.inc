// Components in the cabin are built in car space, including the driver.
// +Z points out of the windscreen. The left seat is on our right when
// looking at the front of an oncoming car.
static void cushion(P centre, P radius, unsigned colour, int rings, int slices) {
  Tint paint = t3_color_hex(colour);
  for (int j = 0; j < rings; j++) {
    float a = -1.5707963f + 3.14159265f * j / rings;
    float b = a + 3.14159265f / rings;
    float y0 = radius.y * sinf(a), y1 = radius.y * sinf(b);
    float w0 = cosf(a), w1 = cosf(b);
    P one = PT(radius.x, 0, 0);
    for (int k = 1; k <= slices; k++) {
      float angle = 6.28318531f * k / slices;
      P two = PT(radius.x * cosf(angle), 0, radius.z * sinf(angle));
      P p = add(centre, PT(0, y0, 0)), q = add(centre, PT(0, y1, 0));
      P r = add(p, mul(one, w0)), s = add(p, mul(two, w0));
      P u = add(q, mul(two, w1)), v = add(q, mul(one, w1));
      if (j == 0)
        tri(p, u, v, paint);
      else if (j + 1 == rings)
        tri(r, s, q, paint);
      else
        panel(r, s, u, v, paint);
      one = two;
    }
  }
}
static void seat(float x, float base, float z, unsigned cover) {
  P p = PT(x, base - .261f, z);
  cushion(p, PT(.248f, .351f, .079f), cover, 8, 13);
  for (int i = -1; i <= 1; i += 2) {
    float side = x + i * .176f;
    cushion(PT(side, base - .221f, z + .059f), PT(.067f, .21f, .075f), 0x201c21, 6, 9);
    rod(PT(x + i * .061f, base + .031f, z), PT(x + i * .061f, base + .152f, z), .011f, .011f, 0x736d62, 6);
  }
  cushion(PT(x, base + .148f, z), PT(.156f, .121f, .076f), cover, 7, 13);
}
static void occupant(int index, float x, float y, float z, bool driver) {
  static const unsigned skins[] = {0xcb8761, 0x6b4034, 0xc38b69, 0xe2aa7c, 0x764129, 0xc68959, 0xe2b192};
  static const unsigned hair[] = {0x2a1819, 0x21171c, 0x654432, 0x231618, 0x171721, 0x9b7155, 0x8f8785};
  static const unsigned shirts[] = {0x385975, 0x8b3423, 0x343037, 0xe2d9bc, 0xb45625, 0x328187, 0x242230};
  unsigned skin = skins[index], coat = shirts[index], cap = hair[index];
  P head = PT(x, y + .108f, z + .007f);
  // Ears, chin, hair, glasses, bridge of nose and sunlit cheek.
  cushion(head, PT(.102f, .136f, .108f), skin, 10, 15);
  cushion(add(head, PT(0, -.048f, .035f)), PT(.079f, .087f, .088f), skin, 8, 13);
  cushion(add(head, PT(0, .072f, -.019f)), PT(.116f, .094f, .119f), cap, 8, 16);
  cushion(add(head, PT(0, .052f, .057f)), PT(.102f, .054f, .05f), cap, 7, 12);
  cushion(add(head, PT(0, -.033f, .111f)), PT(.017f, .032f, .024f), skin, 5, 8);
  for (int i = -1; i <= 1; i += 2) {
    cushion(add(head, PT(i * .098f, -.022f, -.011f)), PT(.024f, .04f, .024f), skin, 5, 7);
    P temple = add(head, PT(i * .084f, .007f, .083f));
    rod(add(head, PT(0, .007f, .124f)), temple, .008f, .007f, 0x1a1515, 5);
    rod(temple, add(head, PT(i * .103f, -.001f, -.021f)), .005f, .006f, 0x1b171c, 5);
    cushion(add(head, PT(i * .042f, .001f, .103f)), PT(.044f, .023f, .022f), 0x1d2429, 6, 9);
  }
  rod(add(head, PT(-.026f, -.078f, .113f)), add(head, PT(.026f, -.078f, .113f)), .004f, .004f, 0x482724, 5);
  rod(head, PT(x, y - .149f, z - .029f), .055f, .075f, skin, 10);
  P chest = PT(x, y - .234f, z - .037f);
  cushion(chest, PT(.213f, .235f, .131f), coat, 10, 15);
  for (int sign = -1; sign <= 1; sign += 2) {
    P shoulder = add(chest, PT(sign * .165f, .081f, .021f));
    P elbow = PT(x + .221f * sign, y - .278f, z + .144f);
    P hand = driver ? PT(x + .137f * sign, y - .08f, z + .341f) : PT(x + .132f * sign, y - .332f, z + .246f);
    cushion(shoulder, PT(.078f, .075f, .079f), coat, 6, 10);
    rod(shoulder, elbow, .079f, .053f, coat, 9);
    rod(elbow, hand, .05f, .038f, coat, 9);
    cushion(hand, PT(.041f, .052f, .043f), skin, 6, 11);
  }
  int side = x > 0 ? 1 : -1;
  P belt = PT(.026f, 0, 0), a = PT(x + side * .202f, y - .027f, z - .044f);
  P b = add(chest, PT(side * .024f, .059f, .134f)), c = add(chest, PT(-side * .163f, -.113f, .114f));
  panel(a, b, add(b, belt), add(a, belt), t3_color_hex(0x181923));
  panel(b, c, add(c, belt), add(b, belt), t3_color_hex(0x181923));
}
static void cabin(const Car *car, int index) {
  coating = LINING;
  float h = car->height - .327f, z = car->nose - .41f;
  unsigned seatColour = car->style == 1 ? 0x745336 : 0x36313a;
  for (int side = -1; side <= 1; side += 2) {
    seat(.309f * side, h, z - .225f, seatColour);
    if (side > 0 || index == 1 || index == 4)
      occupant((index + (side < 0 ? 3 : 0)) % CARS, .309f * side, h, z, side > 0);
    if (car->cabin < -1.1f)
      seat(.416f * side, h - .047f, car->cabin + .164f, seatColour);
    // Inner door lining and the shoulder belt anchor.
    block(.787f * side, .797f, -.167f, .042f, .111f, .981f, 0x241f25);
  }
  block(0, .777f, -.341f, .745f, .027f, 1.386f, 0x16151b);
  float dash = car->nose + .378f;
  block(0, .861f, dash, .747f, .056f, .308f, 0x272328);
  cushion(PT(.24f, .908f, dash - .248f), PT(.286f, .081f, .159f), 0x30282a, 7, 14);
  // Tilt the steering hoop away from the driver's knees.
  P centre = PT(.309f, h - .135f, z + .342f);
  P last = add(centre, PT(.149f, 0, 0));
  for (int i = 1; i <= 24; i++) {
    float a = i * .26179939f;
    P rim = add(centre, PT(.149f * cosf(a), .141f * sinf(a), .046f * sinf(a)));
    rod(last, rim, .014f, .014f, 0x15171b, 6);
    if (i % 8 == 0)
      rod(centre, rim, .032f, .019f, 0x2c272a, 6);
    last = rim;
  }
  rod(centre, PT(.309f, .81f, dash), .046f, .039f, 0x201a22, 8);
  // Rear-view mirror and a pair of stowed visors.
  P m = PT(.002f, car->height - .119f, car->nose + .088f);
  rod(add(m, PT(0, .108f, -.118f)), m, .011f, .014f, 0x14161b, 7);
  block(m.x, m.y, m.z, .127f, .036f, .024f, 0x18171f);
  for (int sign = -1; sign <= 1; sign += 2)
    block(.347f * sign, car->height - .054f, car->nose - .053f, .21f, .012f, .085f, 0x34292c);
}
