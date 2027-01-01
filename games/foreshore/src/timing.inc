// Each pair of timing wands sits on a heavy rubber foot. Only the
// upper sleeve gives way if a shoulder or knee brushes it in passing.
typedef struct {
  t3_object *foot, *sleeve;
} Wand;
static Wand pairs[GATES][2];
static void digit(int value, float x) {
  static const int code[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
  for (int j = 0; j < 7; j++) {
    if (!(code[value] & (1 << j)))
      continue;
    int u[] = {0, 1, 1, 0, -1, -1, 0}, v[] = {2, 1, -1, -2, -1, 1, 0};
    float w = u[j] ? .009f : .038f, h = u[j] ? .034f : .009f;
    float a = x + u[j] * .034f, b = 1.106f + v[j] * .035f;
    panel(PT(a - w, b - h, .065f), PT(a + w, b - h, .065f), PT(a + w, b + h, .065f), PT(a - w, b + h, .065f),
          t3_color_hex(0xfff8d9));
  }
}
static void timingWand(int m, int side) {
  const Gate *g = &gates[m];
  Wand *p = &pairs[m][side];
  int hand = side ? 1 : -1;
  float x = g->x + hand * (g->clearance + .204f);
  unsigned red = 0xff3e04, tape = 0xfffae6, dark = 0x242431;
  parent = p->foot = mount((t3_object *)world, 0, 0, 0);
  place(parent, g->station, x, 0);
  material(PLAIN);
  rod(PT(0, -.004f, 0), PT(0, .024f, 0), .157f, .157f, 0x191820, 8);
  rod(PT(0, .024f, 0), PT(0, .036f, 0), .157f, .141f, 0x39323c, 8);
  for (int j = 0; j < 4; j++) {
    float a = j * 1.5708f;
    float u = .134f * cosf(a), v = .134f * sinf(a);
    rod(PT(u, .034f, v), PT(u, .0395f, v), .008f, .007f, 0xada5a0, 6);
  }
  rod(PT(0, .036f, 0), PT(0, .064f, 0), .129f, .092f, red, 16);
  rod(PT(0, .064f, 0), PT(0, .085f, 0), .093f, .071f, 0x3a3543, 12);
  flush();

  parent = p->sleeve = mount(p->foot, 0, .085f, 0);
  float band[] = {0, .134f, .281f, .402f, .522f, .677f, .801f, .889f, .938f};
  for (int k = 0; k < 8; k++) {
    unsigned ink = k == 0 ? dark : k == 2 || k == 4 || k == 6 ? tape : red;
    rod(PT(0, band[k], 0), PT(0, band[k + 1], 0), .052f - .019f * band[k], .052f - .019f * band[k + 1], ink,
        14);
  }
  for (int j = 0; j < 5; j++) {
    float y = .016f + j * .023f;
    rod(PT(0, y, 0), PT(0, y + .009f, 0), .058f, .056f, 0x4a4444, 14);
  }
  block(0, .864f, 0, .061f, .062f, .058f, 0x1a1421);
  block(-hand * .062f, .864f, 0, .008f, .023f, .025f, 0xaffeff);
  block(0, .864f, .059f, .044f, .03f, .003f, 0x636163);
  block(0, .864f, .064f, .039f, .024f, .003f, 0x102135);
  for (int j = -1; j <= 1; j++)
    rod(PT(j * .022f, .864f, .067f), PT(j * .022f, .864f, .071f), .009f, .009f, 0x91fffb, 10);
  // Race numbers face the rider on the outer post. Its partner carries
  // an arrow pointing into the aperture.
  if ((hand > 0) == (g->x > 0)) {
    block(0, 1.085f, 0, .142f, .153f, .049f, red);
    block(0, 1.105f, .053f, .127f, .113f, .009f, dark);
    for (int i = -1; i <= 1; i += 2)
      for (int j = -1; j <= 1; j += 2) {
        float u = i * .111f, v = 1.106f + j * .099f;
        rod(PT(u, v, .062f), PT(u, v, .066f), .0065f, .0054f, 0xf4e5c3, 10);
      }
    digit((m + 1) / 10, -.055f);
    digit((m + 1) % 10, .055f);
  } else {
    block(0, 1.049f, 0, .117f, .129f, .049f, red);
    for (int k = -1; k <= 1; k += 2) {
      P tip = PT(-hand * .083f, 1.049f, .05f), rear = PT(hand * .013f, 1.049f, .05f);
      P end = PT(hand * .061f, k * .088f, 0);
      panel(tip, rear, add(rear, end), add(tip, end), t3_color_hex(tape));
    }
  }
  flush();
}
static void timing(const Race *r) {
  for (int m = 0; m < GATES; m++) {
    const Gate *g = &gates[m];
    float gap = g->station - r->s;
    bool active = r->mode == SLALOM && gap > -12 && gap < 155;
    for (int k = 0; k < 2; k++) {
      Wand *p = &pairs[m][k];
      if (!p->foot) {
        if (!active)
          continue;
        timingWand(m, k);
      }
      p->foot->visible = p->sleeve->visible = active;
      if (!active)
        continue;
      float x = m < r->trial.gate ? r->trial.line[m] : r->x;
      float offset = g->x + (k ? 1 : -1) * (g->clearance + .204f) - x;
      float t = fmaxf(0, -gap / r->speed);
      float brush = ease((.49f - fabsf(offset)) / .218f) * ease((.88f - gap) / .654f);
      float spring = t < .051f ? 1 : expf(-11 * (t - .051f)) * cosf(27 * (t - .051f));
      t3_object_set_rotation(p->sleeve, -1.53f * brush * spring, 0, -offset * .5f * brush * spring);
    }
  }
}
