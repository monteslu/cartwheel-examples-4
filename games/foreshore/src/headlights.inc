// Moulded nose, air intakes and recessed optical units. Light from the
// lamps also falls on the moving crown of the road in fsseal.
static P bumperPoint(float x, float y, float z) {
  float absx = fabsf(x);
  float corner = fmaxf(0, absx - .482f);
  return PT(x, y, 2.108f + z - .046f * x * x - 1.47f * corner * corner);
}
static void grille(const Car *car, float lift) {
  coating = TYRE;
  block(0, .604f + lift, 2.105f, .381f, .115f, .019f, 0x0b0c10);
  for (int i = -8; i <= 8; i++)
    block(i * .038f, .602f + lift, 2.127f, .003f, .097f, .002f, 0x232228);
  coating = CHROME;
  int blades = car->style == 1 ? 4 : car->style == 2 ? 2 : 7;
  for (int i = 0; i < blades; i++) {
    float y = .523f + lift + .158f * i / (blades - 1);
    float x = .328f + .032f * i / (blades - 1);
    rod(PT(-x, y, 2.135f), PT(x, y, 2.135f), .0047f, .0047f, 0x716963, 5);
  }
  for (int i = -1; i <= 1; i += 2) {
    P a = PT(.356f * i, .695f + lift, 2.139f);
    P b = PT(.321f * i, .507f + lift, 2.139f);
    rod(PT(0, a.y, a.z), a, .009f, .009f, 0xb2a189, 6);
    rod(PT(0, b.y, b.z), b, .007f, .007f, 0x847362, 6);
    rod(a, b, .008f, .007f, 0x635852, 6);
    if (car->style == 1) {
      rod(PT(.015f * i, .514f + lift, 2.142f), PT(.015f * i, .691f + lift, 2.142f), .008f, .008f, 0xaba096,
          6);
      continue;
    }
    if (car->style == 2) {
      rod(PT(.026f * i, .606f + lift, 2.149f), PT(.227f * i, .606f + lift, 2.149f), .01f, .007f, 0xc6b99e, 6);
      continue;
    }
    // The small gull crest on the grille.
    rod(PT(0, .583f + lift, 2.147f), PT(.043f * i, .632f + lift, 2.147f), .012f, .009f, 0xffe0bb, 6);
    rod(PT(.043f * i, .632f + lift, 2.147f), PT(.069f * i, .628f + lift, 2.147f), .009f, .002f, 0xf2d3ab, 6);
  }
}
static void projector(P pos, float size, unsigned glow) {
  P forward = PT(0, 0, 1);
  coating = TYRE;
  rod(pos, add(pos, mul(forward, .009f)), size * 1.16f, size * 1.18f, 0x141317, 22);
  coating = CHROME;
  rod(add(pos, mul(forward, .009f)), add(pos, mul(forward, .024f)), size * 1.166f, size, 0xcfc3b1, 24);
  rod(add(pos, mul(forward, .024f)), add(pos, mul(forward, .029f)), size * .967f, size * .881f, 0x544b3c, 24);
  coating = LAMP;
  rod(add(pos, mul(forward, .029f)), add(pos, mul(forward, .034f)), size * .871f, size * .705f, 0x996940, 22);
  rod(add(pos, mul(forward, .034f)), add(pos, mul(forward, .047f)), size * .708f, size * .449f, glow, 22);
  rod(add(pos, mul(forward, .048f)), add(pos, mul(forward, .051f)), size * .497f, size * .386f, 0xffe9b8, 22);
}
static P optical(int sign, float x, float y, float depth) {
  return PT(x * sign, y, 2.137f + depth - .171f * fmaxf(0, x - .42f));
}
static void lamps(const Car *car, int sign, float lift, bool glass) {
  float y = .601f + lift;
  bool dual = car->style == 0;
  if (glass) {
    coating = GLASS;
    for (int k = 0; k < 12; k++) {
      float x = .381f + k * .029f, edge = x + .029f;
      float d = .068f + .008f * sinf(k * .261799f), e = .068f + .008f * sinf((k + 1) * .261799f);
      panel(optical(sign, x, y - .081f, d - .008f), optical(sign, x, y + .082f, d),
            optical(sign, edge, y + .082f, e), optical(sign, edge, y - .081f, e - .008f),
            t3_color_hex(0x92a8bf));
    }
    return;
  }
  coating = TYRE;
  P centre = optical(sign, .559f, y, -.011f);
  cushion(centre, PT(.231f, .115f, .022f), 0x0c0c10, 8, 16);
  for (int j = -1; j <= 1; j += 2) {
    float y0 = y + .086f * j;
    P a = optical(sign, .358f, y0, .002f), b = optical(sign, .72f, y0, .007f);
    rod(a, b, .015f, .016f, 0x131115, 7);
    coating = CHROME;
    rod(add(a, PT(0, 0, .011f)), add(b, PT(0, 0, .011f)), .005f, .005f, 0xafa08e, 5);
    coating = TYRE;
  }
  if (car->style == 1) {
    coating = CHROME;
    block(sign * .535f, y, 2.142f, .139f, .068f, .019f, 0xb5b4ab);
    coating = LAMP;
    for (int slat = 0; slat < 9; slat++)
      block((.413f + .03f * slat) * sign, y, 2.164f, .012f, .048f, .004f,
            slat < 3   ? 0xb87742
            : slat < 5 ? 0xd6a05e
                       : 0xffdfac);
    coating = TYRE;
    block(.54f * sign, y, 2.171f, .008f, .065f, .006f, 0x201c1d);
  } else if (dual) {
    projector(optical(sign, .455f, y - .002f, .012f), .057f, 0xe89d51);
    projector(optical(sign, .612f, y, .011f), .069f, 0xffe7b7);
  } else {
    projector(optical(sign, .468f, y, .012f), .064f, 0xffdfa4);
    coating = LAMP;
    for (int k = 0; k < 4; k++)
      block(.611f * sign, y - .044f + k * .027f, 2.131f, .069f, .005f, .005f, k > 2 ? 0xf6d57e : 0xca8554);
  }
  coating = LAMP;
  P a = optical(sign, .383f, y + .078f, .028f), b = optical(sign, .723f, y + .076f, .029f);
  rod(a, b, .005f, .007f, 0xa57d58, 6);
  rod(b, optical(sign, .731f, y - .047f, .027f), .007f, .009f, 0xfe6b16, 7);
  // An amber side repeater visible as the car flashes past.
  for (int k = 0; k < 3; k++) {
    float x = sign * (.733f + k * .011f);
    rod(PT(x, y - .032f, 2.083f - k * .009f), PT(x, y + .05f, 2.087f - k * .009f), .007f, .007f,
        k == 1 ? 0xec7010 : 0x894114, 6);
  }
}
static void bumper(const Car *car, int side) {
  const float profile[][2] = {{.161f, .086f}, {.17f, .121f},  {.185f, .117f}, {.198f, .073f}, {.22f, .067f},
                              {.263f, .052f}, {.327f, .044f}, {.362f, .062f}, {.395f, .096f}, {.447f, .091f},
                              {.473f, .083f}, {.497f, .049f}, {.51f, .036f}};
  for (int k = 0; k < 24; k++) {
    float x = side * .036f * k, y = side * .036f * (k + 1);
    for (unsigned j = 1; j < sizeof profile / sizeof *profile; j++) {
      const float *a = profile[j - 1], *b = profile[j];
      bool belt = j < 4 || j == 10;
      bool vent = j >= 5 && j <= 7 && (k < 12 || (k > 14 && k < 20));
      coating = vent || belt ? TYRE : METALLIC;
      unsigned paint = vent ? 0x0e1016 : belt ? 0x17151c : car->paint;
      panel(bumperPoint(x, a[0], a[1]), bumperPoint(x, b[0], b[1]), bumperPoint(y, b[0], b[1]),
            bumperPoint(y, a[0], a[1]), t3_color_hex(paint));
    }
  }
  for (int i = 0; i < 3; i++) {
    float y = .251f + .04f * i;
    coating = TYRE;
    rod(bumperPoint(0, y, .067f), bumperPoint(.425f * side, y, .068f), .008f, .007f, 0x383135, 6);
    rod(bumperPoint(.539f * side, y, .086f), bumperPoint(.705f * side, y, .099f), .008f, .009f, 0x2d2221, 6);
  }
  coating = CHROME;
  rod(bumperPoint(0, .449f, .094f), bumperPoint(.574f * side, .449f, .093f), .006f, .006f, 0x8d8983, 6);
  rod(bumperPoint(.574f * side, .449f, .093f), bumperPoint(.825f * side, .449f, .104f), .006f, .005f,
      0x8d8983, 6);
  if (car->style == 1 || car->style == 3)
    projector(bumperPoint(.617f * side, .295f, .102f), .036f, 0xb76e28);
  else {
    coating = LAMP;
    rod(bumperPoint(.552f * side, .332f, .063f), bumperPoint(.701f * side, .332f, .07f), .004f, .004f,
        0xd36526, 6);
  }
}
static void plate(int index, int facing) {
  const float z = facing > 0 ? 2.235f : -2.159f, y = facing > 0 ? .412f : .516f;
  coating = TYRE;
  block(0, y, z - facing * .013f, .227f, .064f, .011f, 0x141115);
  coating = LINING;
  block(0, y, z, .218f, .059f, .003f, 0xf4e2b6);
  block(-facing * .19f, y, z + facing * .004f, .027f, .059f, .002f, 0x255278);
  block(-facing * .19f, y + .007f, z + facing * .008f, .014f, .016f, .001f, 0xfdd584);
  // Four digits and a county stripe on each plate.
  const int fleetNo[] = {7734, 8651, 3620, 2984, 7093, 8532, 9146};
  const unsigned char digits[] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
  const float stroke[][4] = {
      {0, .034f, .019f, .005f},  {.019f, .017f, .005f, .017f},   {.019f, -.017f, .005f, .017f},
      {0, -.034f, .019f, .005f}, {-.019f, -.017f, .005f, .017f}, {-.019f, .017f, .005f, .017f},
      {0, 0, .019f, .005f}};
  coating = TYRE;
  int number = fleetNo[index];
  for (int i = 0; i < 4; i++, number /= 10) {
    float x = .146f - i * .071f - (i > 1 ? .026f : 0);
    for (int j = 0; j < 7; j++)
      if (digits[number % 10] & (1 << j)) {
        const float *g = stroke[j];
        block(facing * (x + g[0]), y + g[1], z + facing * .004f, g[2], g[3], .002f, 0x262432);
      }
  }
  block(facing * .026f, y, z + facing * .004f, .011f, .005f, .002f, 0x824331);
  for (int side = -1; side <= 1; side += 2)
    rod(PT(side * .177f, y + .042f, z), PT(side * .177f, y + .042f, z + facing * .009f), .005f, .005f,
        0x282326, 6);
}
#include "tailgate.inc"
static void fascia(const Car *car, int index) {
  float lift = .019f * car->style;
  grille(car, lift);
  for (int side = -1; side <= 1; side += 2) {
    bumper(car, side);
    lamps(car, side, lift, false);
    rearPanel(car, side);
    tailLens(car, side, false);
    rearLight(car, side);
  }
  plate(index, 1);
  plate(index, -1);
}
