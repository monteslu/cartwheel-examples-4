// Two portable timing heads face across the road. Their lenses sit just
// above deck height. A small board above the head shows how many go on.
// Keep the bright face and the lens in the same frame as the steelwork.
typedef struct {
  t3_object *mast;
  t3_attribute *diodes;
  int last;
} TimingHead;
static TimingHead lasers[CUTS - 1][2];

static void buildHead(int cut, int bank, TimingHead *head) {
  float hand = bank ? 1 : -1;
  const unsigned dark = 0x171b24, edge = 0x706968, chalk = 0xffdec4;
  parent = head->mast = mount((t3_object *)world, 0, 0, 0);
  place(parent, beams[cut], hand * 4.136f, -hand * .104f);
  material(MARINE);
  coating = IRON;
  rubberShoe();
  float reach = bank ? 1.63f : 1.98f;
  float shift = -hand * .106f;
  P base = PT(0, .103f, 0), top = PT(0, reach, 0);
  rod(PT(0, .032f, 0), base, .092f, .047f, dark, 14);
  rod(base, top, .039f, .029f, 0xbabbbd, 14);
  for (int i = 0; i < 2; i++) {
    float h = .47f + .42f * i;
    rod(PT(0, h, 0), PT(0, h + .073f, 0), .042f, .042f, dark, 10);
    block(0, h + .035f, .03f, .038f, .019f, .016f, edge);
  }
  // Split collars, the coax lead to the battery pack, and a short
  // shade over the receiving eye keep this legible over the rail.
  block(0, .172f, -.062f, .083f, .119f, .064f, dark);
  block(0, .141f, .019f, .085f, .041f, .053f, 0xcd3c12);
  for (int i = 0; i < 12; i++) {
    float t = i / 12.f;
    float a = t * 4.28f + bank * .53f;
    float b = a + 4.28f / 12;
    rod(PT(.047f * sinf(a), .198f + t * .81f, .051f * cosf(a)),
        PT(.047f * sinf(b), .198f + (t + 1 / 12.f) * .81f, .051f * cosf(b)), .004f, .004f, dark, 6);
  }
  rod(PT(0, .137f, .016f), PT(shift, .137f, .016f), .031f, .027f, 0x221923, 14);
  coating = PANE;
  rod(PT(shift, .137f, .016f), PT(shift - hand * .006f, .137f, .016f), .024f, .024f, 0x277bb4, 12);
  coating = IRON;
  float y = reach - .177f;
  block(0, y, 0, .186f, .293f, .048f, dark);
  block(0, y, .049f, .158f, .266f, .006f, 0x0a0c1c);
  block(0, y + .266f, .066f, .185f, .016f, .07f, dark);
  block(0, y - .32f, 0, .185f, .031f, .053f, 0xd34b13);
  for (int i = -1; i <= 1; i += 2) {
    for (int k = -1; k <= 1; k += 2) {
      float x = i * .161f, h = y + .24f * k;
      rod(PT(x, h, .053f), PT(x, h, .064f), .009f, .009f, edge, 8);
    }
    block(i * .171f, y, .05f, .008f, .117f, .002f, chalk);
  }
  if (!bank) {
    // The scorer's side carries the radio antenna and guy bracket.
    float x = -hand * .103f;
    rod(PT(x, reach, -.042f), PT(x + .017f, reach + .321f, -.031f), .008f, .004f, dark, 8);
    rod(PT(x, reach, -.042f), PT(x, reach + .06f, -.041f), .015f, .009f, edge, 8);
  }
  cast((t3_mesh *)flush());

  // A segmented numeral changes from warm to cool after the player
  // crosses. The underlying lens glow ramps up over twelve samples.
  static const int mask[CUTS - 1] = {0x66, 0x4f, 0x5b}; // 4, 3, 2
  coating = WINDOW_LIGHT;
  for (int part = 0; part < 7; part++) {
    if (!(mask[cut] & (1 << part)))
      continue;
    int u[] = {0, 1, 1, 0, -1, -1, 0}, v[] = {2, 1, -1, -2, -1, 1, 0};
    float x = .087f * u[part], h = y + .101f * v[part];
    block(x, h, .059f, u[part] ? .018f : .078f, u[part] ? .087f : .018f, .004f, 0xff6812);
  }
  block(0, y - .32f, .056f, .138f, .01f, .004f, 0xff7c28);
  t3_mesh *lights = (t3_mesh *)flush();
  head->diodes = t3_geometry_get_named_attribute(lights->geometry, "marine");
  head->diodes->usage = T3_DYNAMIC_DRAW;
  head->last = -1;
  coating = 0;
  material(PLAIN);
}
static void showCuts(const Race *r) {
  for (int i = 0; i < CUTS - 1; i++) {
    float d = beams[i] - r->s;
    bool show = r->mode == KNOCKOUT && d >= -225 && d < 346;
    for (int j = 0; j < 2; j++) {
      TimingHead *a = &lasers[i][j];
      if (show && !a->mast)
        buildHead(i, j, a);
      if (!a->mast)
        continue;
      a->mast->visible = show;
      if (!show)
        continue;
      int tick = r->ko.split[i] ? r->ticks - r->ko.split[i] + 1 : 0;
      if (tick > 12)
        tick = 12;
      if (tick == a->last)
        continue;
      a->last = tick;
      float t = ease(tick / 12.f);
      t3_vec4 *light = a->diodes->array;
      for (int k = 0; k < (int)a->diodes->count; k++)
        light[k] = (t3_vec4){1 - .96f * t, .173f + .625f * t, .012f + .852f * t, WINDOW_LIGHT};
      a->diodes->version++;
    }
  }
}
