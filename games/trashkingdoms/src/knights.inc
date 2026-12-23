// The roll of honour doubles as the field guide to the six combat traits.
typedef struct {
  const char *title, *relic, *quip, *trait;
} Knight;
static const Knight knights[] = {
    {"King of the Cul-de-sac", "Excalifork", "I pulled it from a frozen lasagna.",
     "Double damage below one third enemy health."},
    {"Royal Minister of Odours", "Eau de Dumpster", "It has notes of peach. And a whole trout.",
     "Poisons the entire enemy squad."},
    {"Baron of Buried Treasure", "The Acorn Express", "I buried the rest of the ammo somewhere.",
     "Picks off the weakest enemy first."},
    {"Surgeon General of the Gutter", "Sardine Surgery", "Hold still. This used to be in olive oil.",
     "Heals a wounded ally before attacking."},
    {"Knight of the Porcelain Throne", "The Royal Flush", "None shall pass. Give it a minute.",
     "Delays a foe caught winding up a strike."},
    {"Duke of the Dam", "The Gravy Train", "I built this dam one spoonful at a time.",
     "Shrugs off nine damage from direct hits."}};
static int book, page;
static const int roll[] = {GOOSE, MEDIC, KING, SKUNK, TANK, SCOUT};
static void relic(int k, float x, float y, float w, float angle) {
  cw_r2d_sprite(&(cw_sprite){.texture = relics,
                             .src = cw_rect_make(k % 3 * 512 + 2, k / 3 * 512 + 2, 508, 508),
                             .pos = {x, y},
                             .size = {w, w},
                             .pivot = {.5f, .5f},
                             .rotation = angle,
                             .color = CW_WHITE});
}
static void court(void) {
  int k = roll[page];
  const Knight *p = knights + k;
  cw_color accent = C(colors[k]);
  sprite(city, 960, 540, 1920, 1080, 0, C(0x655577ff));
  halo(487, 477, 1270, alpha(accent, .48f));
  sparks(56, 898);
  actor(k, 467, 466 + 6 * sinf(clock_s() * 2), 756, .017f * sinf(clock_s() * 1.7f), CW_WHITE, false);
  panel(1342, 454, 952, 774, GOLD);
  heading(names[k], 1342, 155, 83);
  label(serif, p->title, 1342, 244, 39, 1, GOLD);
  line(964, 296, 1720, 296, 2, alpha(GOLD, .6f));
  halo(1342, 444, 480, alpha(accent, .38f));
  relic(k, 1342, 445, 248, .06f * sinf(clock_s() * 2));
  heading(p->relic, 1342, 620, 48);
  txt(p->quip, 1342, 691, 35, CREAM);
  txt(p->trait, 1342, 770, 31, MINT);
  panel(960, 953, 1720, 152, GOLD);
  prompt("{left} {right}   Browse", 338, 932, 32);
  prompt("{back}   Return", 1560, 932, 32);
  for (int j = 0; j < 6; j++) {
    float x = 960 + 137 * (j - 2.5f);
    disc(x, 952, 62, j == page ? GOLD : DIM);
    disc(x, 952, 58, INK);
    actor(roll[j], x, 952, j == page ? 117 : 94, 0, CW_WHITE, false);
  }
}
static void signature(int k, float t, float a, float b, float x, float y) {
  float f = fminf(1, t * 1.85f), arc = k == SCOUT ? 124 : k == GOOSE ? 38 : 480;
  float px = a + (x - a) * f, py = b + (y - b) * f - arc * f * (1 - f);
  float angle = atan2f(y - b - arc * (1 - 2 * f), x - a) + .785f;
  float size = (k == GOOSE ? 217 : 146) * fminf(1, t * 8) * fminf(1, (1 - t) * 4);
  if (k == GOOSE) {
    // The cup lands first. Hold the seal, then kick the handle back.
    angle = .78f + atan2f(y - b, x - a) + .13f * sinf(32 * t) * (f == 1);
    px -= size * .38f;
    if (t > .78f)
      px -= 480 * (t - .78f);
  } else if (k == SKUNK || k == TANK)
    angle = t * 9;
  else if (k == MEDIC) {
    angle = .18f * sinf(10 * t);
    py -= 48;
  }
  if (k == SKUNK || k == MEDIC) {
    for (int j = 0; j < 6; j++) {
      float q = fmodf(t + j * .173f, 1), u = px + 67 * cosf(7 * q + j), v = py - 114 * q;
      if (k == SKUNK) {
        disc(u, v, 12 * (1 - q), C(colors[k]));
        disc(u - 2, v - 2, 5 * (1 - q), CREAM);
      } else {
        rect(u, v, 24 * (1 - q), 8 * (1 - q), 2, MINT);
        rect(u, v, 8 * (1 - q), 24 * (1 - q), 2, MINT);
      }
    }
  }
  if (size > 1) {
    halo(px, py, size * 1.6f, alpha(C(colors[k]), .48f));
    relic(k, px, py, size, angle);
  }
}

// Each pair takes turns appraising the spoils in prize order.
static const char *banter[TEAMS][6] = {
    {"Finally. A fork for my salad fork.", "Seal the lid. Trust me.",
     "By royal decree, the crust is the best bit.", "I can smell tomorrow.",
     "The crown pinches less than that.", "Shake well. Hand to enemy."},
    {"Four prongs and no suction. Curious.", "I buried that in March!",
     "A bread offering. Your village is spared.", "I just counted every leaf.",
     "A fine seat for a rival goose.", "Wait! I have a tooth that opens those."},
    {"I can build a fence out of those.", "Sterile enough for a Tuesday.", "That'll plug the leak.",
     "Who's been using my measuring cup?", "Finally, a comb for my tail.",
     "Two sips every four hours. No shaking."}};
