static void doorMirror(const Car *car, int sign) {
  // Painted mirror pod, rubber surround, and the polished face.
  float z = car->nose + .313f;
  P sill = PT(sign * .804f, .919f + .017f * car->style, z);
  P pod = PT(sign * .977f, .998f + .017f * car->style, z - .05f);
  coating = TYRE;
  cushion(sill, PT(.046f, .039f, .076f), 0x11131a, 6, 12);
  rod(sill, add(pod, PT(0, -.031f, 0)), .022f, .018f, 0x201d24, 9);
  cushion(pod, PT(.119f, .068f, .049f), 0x141217, 8, 15);
  coating = METALLIC;
  cushion(add(pod, PT(0, .011f, .029f)), PT(.112f, .058f, .052f), car->paint, 8, 17);
  coating = CHROME;
  cushion(add(pod, PT(0, .002f, -.038f)), PT(.103f, .053f, .017f), 0xb1b8cc, 8, 15);
  if (car->style == 2) {
    coating = LAMP;
    rod(add(pod, PT(.043f * sign, -.012f, .067f)), add(pod, PT(.103f * sign, -.014f, .044f)), .004f, .003f,
        0xb46827, 5);
  }
  coating = TYRE;
  for (int j = 0; j < (car->style == 1 ? 2 : 1); j++) {
    P grip = PT(.866f * sign, .732f, -.084f - j * .643f);
    cushion(grip, PT(.013f, .024f, .094f), 0x171219, 5, 11);
    coating = CHROME;
    rod(add(grip, PT(.013f * sign, .006f, -.076f)), add(grip, PT(.013f * sign, .006f, .082f)), .012f, .01f,
        0x8e8382, 6);
    coating = TYRE;
  }
}
static P plank(const Car *car, float p, float w, bool top) {
  float lift = p * p * (.032f + .098f * p * p);
  float width = .316f * sqrtf(fmaxf(0, 1 - p * p)) * (1 + .11f * p);
  return PT(width * w, car->height + .105f + lift - .026f * w * w + (top ? .052f : 0),
            (.5f * (car->cabin + car->nose)) + 1.512f * p);
}
static void roofLoad(const Car *car, int i) {
  if (i == 1) {
    // A shaped longboard with an ash stringer and two tie-downs on
    // the estate. The board's nose curves up over the windscreen.
    coating = METALLIC;
    static const float seam[] = {-1, -.903f, -.863f, -.021f, .021f, .863f, .903f, 1};
    for (int k = -24; k < 24; k++) {
      float p = k / 24.f, q = (k + 1) / 24.f;
      for (int n = 0; n < 7; n++) {
        unsigned tone = n == 0 || n == 6   ? 0x087989
                        : n == 1 || n == 5 ? 0xee602b
                        : n == 3           ? 0x925a2a
                                           : 0xf4d399;
        float x = seam[n], y = seam[n + 1];
        panel(plank(car, p, x, true), plank(car, p, y, true), plank(car, q, y, true), plank(car, q, x, true),
              t3_color_hex(tone));
      }
      panel(plank(car, p, -1, false), plank(car, p, 1, false), plank(car, q, 1, false),
            plank(car, q, -1, false), t3_color_hex(0xc07e3b));
      for (int side = -1; side < 2; side += 2)
        panel(plank(car, p, side, true), plank(car, p, side, false), plank(car, q, side, false),
              plank(car, q, side, true), t3_color_hex(0x0d6874));
    }
    coating = TYRE;
    for (int k = 0; k < 2; k++) {
      float z = car->cabin + .3f + k * (car->nose - car->cabin - .6f);
      float p = (z - .5f * (car->cabin + car->nose)) / 1.512f;
      P crown = add(plank(car, p, 0, true), PT(0, .009f, 0));
      block(0, car->height + .08f, z, .288f, .033f, .042f, 0x24262b);
      for (int side = -1; side <= 1; side += 2) {
        P rim = add(plank(car, p, side, true), PT(0, .009f, 0));
        P tie = PT(side * .391f, car->height + .04f, z);
        P along = PT(0, 0, .038f);
        panel(crown, rim, add(rim, along), add(crown, along), t3_color_hex(0x211c25));
        panel(rim, tie, add(tie, along), add(rim, along), t3_color_hex(0x221d24));
        block(tie.x, tie.y + .028f, tie.z, .023f, .037f, .032f, 0xd0b28b);
      }
    }
  } else if (i == 4) {
    // A separate clamshell cargo box sits ahead of the tailgate.
    P hold = PT(0, car->height + .19f, -.455f);
    coating = TYRE;
    cushion(hold, PT(.482f, .142f, 1.173f), 0x23212a, 8, 18);
    coating = METALLIC;
    cushion(add(hold, PT(0, .068f, -.044f)), PT(.475f, .163f, 1.139f), 0x525260, 8, 18);
    coating = CHROME;
    for (int sign = -1; sign <= 1; sign += 2)
      block(sign * .463f, hold.y + .038f, hold.z, .019f, .036f, .085f, 0x8c877d);
  } else if (i == 2 || i == 5) {
    coating = TYRE;
    float s = car->cabin - .126f;
    rod(PT(-.681f, car->height + .028f, s), PT(.681f, car->height + .028f, s), .026f, .026f, 0x15191f, 6);
    for (int sign = -1; sign <= 1; sign += 2)
      rod(PT(sign * .533f, car->height - .023f, car->cabin), PT(sign * .532f, car->height + .036f, s), .028f,
          .035f, 0x18161e, 6);
  }
}
