// Keep the road clear. The active line and the board the player must
// beat share the gap display in the top right corner.
static const char *cutName[CUTS] = {"Headland", "Narrows", "Quay", "Finish"};
static const char *racerName[PACK_RIVALS + 1] = {"Blue", "Gold", "Violet", "Mint", "You"};
static const unsigned silks[PACK_RIVALS + 1] = {0x5cedffff, 0xffda31ff, 0xe990ffff, 0x5cff97ff, 0xff704aff};
static void gapText(char *out, size_t cap, float metres) {
  if (metres < .005f)
    snprintf(out, cap, "< 1 cm");
  else if (metres < .995f)
    snprintf(out, cap, "%d cm", (int)(100 * metres + .5f));
  else
    snprintf(out, cap, "%.1f m", metres);
}
static void nextCut(const Race *r) {
  const Knockout *k = &r->ko;
  int next = k->safe;
  if (next >= CUTS)
    return;
  char line[72], gap[36];
  int metres = (int)ceilf(beams[next] - r->s);
  snprintf(line, sizeof line, next == CUTS - 1 ? "FINISH   %d m" : "CUT   %d m", metres);
  label(heavy, line, 1707, 67, 43, 1, CREAM);
  if (k->cut && r->ticks - k->decision[k->cut - 1] < 104) {
    int id = k->out[k->cut - 1];
    snprintf(line, sizeof line, "%s out", racerName[id]);
    label(heavy, line, 1707, 124, 32, .5f, C(silks[id]));
    int best = upperMark(KO_CLOCK + k->cut - 1);
    if (best) {
      float seconds = (k->split[k->cut - 1] - best) / 60.f;
      snprintf(line, sizeof line, "Best split   %+.2f s", seconds);
      label(heavy, line, 1707, 168, 26, .2f, seconds <= 0 ? AQUA : CREAM);
    }
  } else if (next && r->ticks - k->split[next - 1] < 84) {
    snprintf(line, sizeof line, "Safe in %s", placeName[k->place[next - 1]]);
    label(heavy, line, 1707, 124, 31, .3f, AQUA);
  } else {
    // The last rival, not the leader, defines the elimination line.
    int last = -1;
    for (int i = 0; i < PACK_RIVALS; i++)
      if (!(k->retired & (1 << i)) && (last < 0 || r->pack.member[i].s < r->pack.member[last].s))
        last = i;
    if (last < 0)
      return;
    float margin = r->s - r->pack.member[last].s;
    gapText(gap, sizeof gap, fabsf(margin));
    snprintf(line, sizeof line, "%s %s   %s", margin < 0 ? "Pass" : "Hold off", racerName[last], gap);
    label(heavy, line, 1707, 124, 30, .2f, margin < 0 ? C(0xff9e7eff) : AQUA);
  }
}
// A board alongside your heel can be outside the camera, especially
// in Visor. Show its actual lane and distance for the last few metres
// on either side. Stop displaying it as it leaves the pack.
static void boardsNearby(void) {
  if (!inPack(&g) || g.lookBack)
    return;
  float visible = 0;
  const PackRider *a = g.pack.member;
  for (int i = 0; i < PACK_RIVALS; i++)
    visible = fmaxf(visible, ease((9 - fabsf(a[i].s - g.s)) * .37f));
  if (visible < .004f)
    return;
  // Distance along the road runs upward. Leave the player's board
  // in its real lane so a gap on the inside reads at a glance.
  int alpha = (int)(visible * 154);
  float x = 1721, y = 793;
  for (int i = -1; i <= 1; i += 2) {
    cw_vec2 strip[] = {V(x + i * 90 - 1, y - 89), V(x + i * 90 + 1, y - 89), V(x + i * 90 + 1, y + 89),
                       V(x + i * 90 - 1, y + 89)};
    cw_r2d_polygon(strip, 4, C(0xf5ede400 | alpha));
  }
  for (int j = 0; j <= PACK_RIVALS; j++) {
    bool local = j == LOCAL_RIDER;
    float ds = local ? 0 : a[j].s - g.s;
    float amount = local ? visible : ease((9 - fabsf(ds)) * .37f);
    if (!amount)
      continue;
    float lane = local ? g.x : a[j].x;
    float vx = local ? g.vx : a[j].pose.vx;
    float roll = fmaxf(-4, fminf(4, vx));
    float u = x + lane * 22.5f, v = y - ds * 9.27f;
    unsigned ink = local ? 0xfff8ecff : silks[j];
    cw_vec2 p[] = {V(u + roll, v - 12), V(u + 8, v + 8), V(u - roll, v + 5), V(u - 8, v + 8)};
    cw_r2d_polygon(p, 4, C((ink & 0xffffff00u) | (unsigned)(amount * 246)));
  }
}
static void cutReport(void) {
  const Knockout *k = &g.ko;
  int n = k->cut;
  char line[112], gap[36];
  bool won = g.phase == WON;
  bool photo = won && k->margin[CUTS - 1] < 1;
  fade(0, 0, 1291, 1080, C(0x070e1af8), C(0x070e1a00), false);
  ribbon(87, 117, 292);
  textLeft(heavy, "KNOCKOUT", 87, 174, 32, 4, AQUA);
  textLeft(heavy, photo ? "PHOTO FINISH" : won ? "LAST BOARD" : "KNOCKED OUT", 81, 261, 89, -2, CW_WHITE);
  gapText(gap, sizeof gap, fabsf(k->margin[n - 1]));
  if (won)
    snprintf(line, sizeof line, "%.2f s     /     %s ahead of %s", g.ticks / 60.f, gap,
             racerName[k->out[n - 1]]);
  else
    snprintf(line, sizeof line, "%s of 5     /     %s short at %s", placeName[k->place[n - 1]], gap,
             cutName[n - 1]);
  textLeft(heavy, line, 91, 353, 36, .1f, CREAM);
  for (int i = 0; i < n; i++) {
    int y = 435 + 61 * i;
    int out = k->out[i];
    if (focusCut == i)
      slash(78, y - 26, 793, 54, INK);
    slash(89, y - 20, 7, 40, i == focusCut ? ORANGE : C(0x98909e99));
    textLeft(heavy, cutName[i], 119, y, 31, .4f, CREAM);
    textLeft(heavy, placeName[k->place[i]], 348, y, 31, 0, CW_WHITE);
    snprintf(line, sizeof line, "%.2f s",
             k->decision[i] == 0 ? 0 : (k->split[i] ? k->split[i] : k->decision[i]) / 60.f);
    textLeft(sans, line, 471, y, 31, 0, CREAM);
    if (out == LOCAL_RIDER)
      snprintf(line, sizeof line, "Eliminated");
    else
      snprintf(line, sizeof line, "%s out", racerName[out]);
    textLeft(heavy, line, 641, y, 30, .1f, C(silks[out]));
  }
  if (upperMark(KO_WINS)) {
    snprintf(line, sizeof line, "Best  %.2f s      /      Wins  %d      /      Under 1 m  %d",
             bestTime(KNOCKOUT) / 60.f, upperMark(KO_WINS), upperMark(KO_PHOTOS));
    textLeft(heavy, line, 91, 708, 31, .1f, AQUA);
  }
  action(n == 1 ? "{drill}   Practise the pass"
                : "{left} {right}   Pick line       {drill}   Practise the pass",
         91, 782, 35);
  action("{tuck}   Retry       {slide}   Replay       {back}   Title", 91, 862, 35);
}
