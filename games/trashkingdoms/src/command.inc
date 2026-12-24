// Local cell centres project through the same camera as marching armies.
static Point tile(int c) {
  Point p = view((Point){g.center.x + 69 * (c % 7 - 3), g.center.y + 60 * (c / 7 - 1)});
  if (terrain(&g, c) == RIDGE)
    p.y -= 22;
  return p;
}
static Point feet(int i) {
  Unit u = g.u[i];
  Point a = tile(u.from), b = tile(u.cell);
  float f = u.walk / 12.f;
  return (Point){b.x + (a.x - b.x) * f,
                 b.y + (a.y - b.y) * f + 69 - (g.chapter == LUNA ? 44 : 15) * sinf(f * 3.14159f)};
}
static float sizeOf(int i) { return (i == 3 && g.stage == 4 ? 71 : 54) * z; }
static float fx(int i) { return feet(i).x; }
static float fy(int i) { return feet(i).y - sizeOf(i) * .42f; }
static const char *land[] = {"Open ground", "Deep water", "High ground   +8 damage   +1 range",
                             "Ambush   +24 first hit", "Bridge   /   Single file"};
static void tiles(void) {
  for (int c = 0; c < CELLS; c++) {
    Point p = tile(c);
    int type = terrain(&g, c);
    if (type == WATER)
      continue;
    cw_color tone = type == RIDGE ? GOLD : type == COVER ? MINT : CREAM;
    if (type == RIDGE) {
      for (int j = 2; j >= 0; j--) {
        float y = p.y + 67 + j * 9;
        rect(p.x, y, 206 + j * 10, 29, 14, C(0x462a1dee));
        rect(p.x, y - 3, 200 + j * 10, 20, 10, j ? C(0x94612bff) : GOLD);
      }
    }
    if (g.tactics) {
      int i = occupant(&g, c);
      if (i >= 0)
        tone = i < 3 ? MINT : ROSE;
      if (c == g.aim)
        tone = GOLD;
      rect(p.x, p.y, 68 * z, 59 * z, 24, alpha(tone, c == g.aim ? .94f : .48f));
      rect(p.x, p.y, 68 * z - 9, 59 * z - 9, 21, alpha(INK, .6f));
      if (i < 0 && type != DECK && type != OPEN)
        txt(type == RIDGE ? "High ground" : "Ambush", p.x, p.y, 29, tone);
    } else if (type == RIDGE || type == COVER) {
      rect(p.x, p.y + 83, 148, 35, 17, alpha(INK, .94f));
      txt(type == RIDGE ? "High ground" : "Ambush", p.x, p.y + 83, 23, tone);
    }
  }
  if (g.treat >= 0 && occupant(&g, g.treat) < 0) {
    Point p = tile(g.treat);
    float y = p.y + 5 * sinf(.08f * g.tick);
    halo(p.x, y, 183, alpha(GOLD, .72f));
    disc(p.x, y, 59, GOLD);
    disc(p.x, y, 54, INK);
    item(g.chapter == FONDUE ? FEAST : g.chapter == FREEZE ? ARMOR : CHARGE, p.x, y, 93);
    rect(p.x, p.y + 73, 153, 37, 15, INK);
    txt(g.chapter == FONDUE   ? "Heal all"
        : g.chapter == FREEZE ? "Guard"
                              : "Full rush",
        p.x, p.y + 73, 25, GOLD);
  }
  if (!g.tactics)
    return;
  for (int i = 0; i < 3; i++)
    if (g.u[i].hp) {
      Unit u = g.u[i];
      int target = u.mark >= 0 ? g.u[u.mark].cell : u.goal;
      cw_color color = u.mark >= 0 ? ROSE : MINT;
      int c = u.cell;
      for (int n = 0; n < CELLS && c != target; n++) {
        int next = u.mark >= 0 ? target : routeCell(&g, c, target);
        if (next < 0)
          break;
        Point a = tile(c), b = tile(next);
        line(a.x, a.y + 55, b.x, b.y + 55, 11, INK);
        line(a.x, a.y + 55, b.x, b.y + 55, 5, color);
        diamond(b.x, b.y + 55, 22, color);
        c = next;
      }
    }
}
static void commands(void) {
  int i = g.chosen, j = occupant(&g, g.aim);
  Unit u = g.u[i];
  Point a = tile(u.cell), b = tile(g.aim);
  char s[160];
  rect(a.x, a.y + 78, 195, 42, 19, INK);
  txt(names[u.kind], a.x, a.y + 78, 28, MINT);
  for (int k = 0; k < 4; k++) {
    float x = b.x + (k % 2 ? 1 : -1) * 30 * z, y = b.y + (k / 2 ? 1 : -1) * 25 * z;
    diamond(x, y, 34, INK);
    diamond(x, y, 23, GOLD);
  }
  panel(960, 84, 1170, 133, GOLD);
  snprintf(s, sizeof s, "%s    /    %s    /    Range %d", names[u.kind], knights[u.kind].relic, reach(&g, i));
  heading(s, 960, 60, 39);
  if (j >= 3)
    snprintf(s, sizeof s, "%s    %d / %d HP    /    %s", speakerName(g.u[j].kind), g.u[j].hp, g.u[j].max,
             gap(u.cell, g.aim) > reach(&g, i) ? "Advance to attack"
             : flanked(&g, i, j)               ? "Flank +14"
             : u.hidden                        ? "Ambush +24"
                                               : "In range");
  else
    snprintf(s, sizeof s, "%s    /    %s",
             g.aim == g.treat
                 ? (const char *[]){"Dip crust   +32 health for all", "Ice plate   1.5 seconds of guard",
                                    "Space fizz   Full royal rush"}[g.chapter - FONDUE]
                 : land[terrain(&g, g.aim)],
             j >= 0                             ? names[g.u[j].kind]
             : routeCell(&g, u.cell, g.aim) < 0 ? "Blocked"
                                                : "Move here");
  txt(s, 960, 116, 30, MINT);
  panel(960, 975, 1670, 149, GOLD);
  prompt(j >= 3 ? "{left} {up} {down} {right}  Aim       {order}  Focus attack       {back}  Next fighter    "
                  "   {plan}  Resume"
                : "{left} {up} {down} {right}  Aim       {order}  Move or select       {back}  Next fighter  "
                  "     {plan}  Resume",
         960, 930, 32);
  if (g.relief >= 0 && !g.joining) {
    snprintf(s, sizeof s, "{special}   Call %s for 2 supplies     /     %d in stock",
             names[g.crew[g.relief][0]], g.stock);
    prompt(s, 960, 990, 29);
  } else {
    const char *abilities[] = {"Steals a supply on the first hit.", "Dives at the weakest foe.",
                               "Double speed up close.", "Shoves foes. Extra damage if blocked.",
                               "Poisons the entire enemy squad."};
    txt(g.joining      ? "Reinforcements en route"
        : u.kind < RAT ? knights[u.kind].trait
                       : abilities[u.kind - RAT],
        960, 1006, 29, CREAM);
  }
}
