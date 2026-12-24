static float distance(Point a, Point b) { return hypotf(a.x - b.x, a.y - b.y); }
static const char *callsign[] = {"Crown Guard", "Swiftwings", "Ironbacks"};
static float camX, camY, z;
static Point view(Point p) { return (Point){p.x * z + camX, p.y * z + camY}; }
// Stage the last face-off on the path in front of the gate during the zoom.
// The actual siege and reinforcements still use the armies' world positions.
static float audience(void) {
  if (g.mode != CONTACT || g.defender != ARMIES)
    return 0;
  float t = fminf(1, (120 - g.countdown) / 32.f);
  return t * t * (3 - 2 * t);
}
static Point approach(Point p, float x, float y) {
  float t = audience();
  return (Point){p.x + (x - p.x) * t, p.y + (y - p.y) * t};
}
static void camera(void) {
  if (g.mode != MAP && g.mode != CONTACT && g.mode != FIGHT)
    return;
  float zoom = g.zoom * .01f;
  Point center = g.cursor;
  if (g.mode == CONTACT) {
    Point a = g.army[g.attacker].pos, b = g.defender == ARMIES ? sites[MILL] : g.army[g.defender].pos;
    center = (Point){(a.x + b.x) * .5f, (a.y + b.y) * .5f};
    center = approach(center, 1470, 520);
    zoom = 3.25f;
    float blend = fmaxf(0, 1 - g.countdown / 28.f);
    center.x += (g.center.x - center.x) * blend;
    center.y += (g.center.y - center.y) * blend;
    zoom += .2f * blend;
  }
  if (g.mode == FIGHT) {
    center = g.center;
    zoom = 3.45f;
  }
  if (z == 0)
    z = zoom;
  z += .18f * (zoom - z);
  if (fabsf(z - zoom) < .003f)
    z = zoom;
  float x = 960 - center.x * z, y = 540 - center.y * z;
  camX = fminf(0, fmaxf(1920 * (1 - z), camX + .22f * (x - camX)));
  camY = fminf(0, fmaxf(1080 * (1 - z), camY + .22f * (y - camY)));
}
static void trail(Point from, Point to, cw_color c) {
  Point a = view(from), nodes[3];
  int n = path(from, to, nodes);
  for (int i = 0; i < n; i++) {
    Point b = view(nodes[i]);
    float d = distance(a, b);
    if (d > 1) {
      line(a.x, a.y, b.x, b.y, 8, alpha(INK, .8f));
      line(a.x, a.y, b.x, b.y, 4, c);
      for (float f = (g.clock % 30); f < d; f += 30)
        diamond(a.x + (b.x - a.x) * f / d, a.y + (b.y - a.y) * f / d, 8, CREAM);
    }
    a = b;
  }
  diamond(a.x, a.y, 29, INK);
  diamond(a.x, a.y, 21, c);
}
static void exhibit(int bit, float x, float y) {
  disc(x, y, 36, GOLD);
  disc(x, y, 32, INK);
  if (g.chapter >= FONDUE) {
    if (g.chapter == FONDUE) {
      disc(x, y, 24, ROSE);
      disc(x, y, 18, INK);
      for (int i = 0; i < 3; i++) {
        float a = i * 2.094f + g.clock * .025f;
        line(x, y, x + 20 * cosf(a), y + 20 * sinf(a), 6, GOLD);
      }
      disc(x, y, 7, GOLD);
    } else if (g.chapter == FREEZE) {
      rect(x, y - 5, 13, 35, 6, CREAM);
      disc(x, y + 12, 12, CREAM);
      rect(x, y, 7, 28, 3, ROSE);
      disc(x, y + 12, 8, ROSE);
    } else {
      diamond(x, y, 21, GOLD);
      for (int j = -1; j <= 1; j += 2)
        for (int i = 0; i < 3; i++) {
          float dx = 14 + 4 * i;
          line(x + j * dx, y - 7 - i * 3, x + j * (dx + 3), y, 3, MINT);
          line(x + j * dx, y + 7 + i * 3, x + j * (dx + 3), y, 3, MINT);
        }
    }
  } else if (g.chapter == LAUNDRY) {
    float flip = bit == 1 ? 1 : -1;
    rect(x + 4 * flip, y - 3, 19, 37, 6, CREAM);
    rect(x - 3 * flip, y + 12, 33, 16, 8, CREAM);
    rect(x + 4 * flip, y - 17, 24, 8, 3, ROSE);
    rect(x + 4 * flip, y - 5, 19, 6, 2, ROSE);
    disc(x - 13 * flip, y + 12, 8, ROSE);
  } else if (bit == 2)
    relic(DOG, x, y, 58, .14f * sinf(clock_s() * 4));
  else {
    rect(x, y + 6, 44, 23, 10, C(0xb65428ff));
    rect(x, y, 50, 16, 8, GOLD);
    for (int j = -1; j <= 1; j++)
      line(x + j * 11 - 2, y - 4, x + j * 11 + 2, y + 3, 4, C(0xb65428ff));
    for (int j = 0; j < 2; j++)
      disc(x + 6 - j * 13, y - 14 - 4 * pulse(j), 3, CREAM);
  }
}
static void marker(int i) {
  Point p = view(sites[i]);
  float x = p.x, y = p.y;
  int own = i < POSTS ? g.owner[i] : i == KEEP ? 1 : -1;
  cw_color c = own == 1 ? MINT : own == -1 ? ROSE : CREAM;
  float h = y - 130 - 72 * (z - 1);
  if (h < 128 && y > 0)
    h = y + 80;
  float labelX = x;
  if (i < POSTS && z < 1.65f) {
    labelX = x + (i < 2 ? -143 : 143);
    h = y + (i % 2 ? -105 : 69);
  }
  line(x, y, labelX, h, 5, INK);
  line(x, y, labelX, h, 2, c);
  disc(x, y, 14, INK);
  diamond(x, y, 13, c);
  x = labelX;
  if (clue(&g, i)) {
    halo(x, h, 260, alpha(GOLD, .36f + .24f * pulse(i)));
    c = GOLD;
    exhibit(clue(&g, i), x + (i < 2 ? 139 : -139), h - 5 * pulse(i));
  }
  panel(x, h, 193, 47, c);
  txt(postName[g.chapter][i], x, h, 26, c);
  if (i < POSTS && g.capture[i]) {
    rect(x, h + 33, 158, 12, 6, INK);
    float w = 1.25f * fabsf((float)g.capture[i]);
    rect(x - 75 + w / 2, h + 33, w, 7, 3, g.capture[i] > 0 ? MINT : ROSE);
  }
}
static void march(int i) {
  Army a = g.army[i];
  bool ally = i < TEAMS, picked = g.selected == i;
  Point p = view(i == g.attacker ? approach(a.pos, 1380, 552) : a.pos);
  float x = p.x, y = p.y + 31, scale = powf(z, .87f);
  if (x < -400 || x > 2320 || y < -400 || y > 1480)
    return;
  cw_color c = picked ? GOLD : ally ? MINT : ROSE;
  // Separate formations at a shared rally point without changing their simulation positions.
  for (int j = 0; j < ARMIES; j++)
    if (j != i && a.active && g.army[j].active && ((j < TEAMS) == ally)) {
      float gap = distance(a.pos, g.army[j].pos);
      if (gap < 86)
        y += (i < j ? -1 : 1) * scale * (86 - gap) * .54f;
    }
  if (g.mode == CONTACT && g.defender != ARMIES && (i == g.attacker || i == g.defender)) {
    Point other = g.army[i == g.attacker ? g.defender : g.attacker].pos;
    float away = (a.pos.x - other.x) / fmaxf(1, distance(a.pos, other));
    x += away * 36 * scale;
  }
  float dir = ally ? 1 : -1;
  if (a.moving && fabsf(a.goal.x - a.pos.x) > 10)
    dir = a.goal.x > a.pos.x ? 1 : -1;
  if (picked)
    halo(x, y - 23 * scale, 218 * scale, alpha(GOLD, .48f));
  for (int j = ally && g.crew[i][2] >= 0 ? 2 : 1; j >= 0; j--) {
    int k = ally ? g.crew[i][j] : opponent(raider(i), j, g.night);
    float step = a.travel * .115f + 3 * j + i * 1.71f;
    float w = (j ? 68 : 81) * scale,
          px = x + dir *
                       (j == 2 ? -7
                        : j    ? -35
                               : 24) *
                       scale,
          py = y - (j == 2 ? 51
                    : j    ? 13
                           : 0) *
                       scale;
    float hop = (a.moving ? fabsf(sinf(step * (g.chapter == LUNA ? .48f : 1))) * (g.chapter == LUNA ? 18 : 9)
                          : 1.6f * pulse(i + j)) *
                scale;
    sprite(glow, px, py, w * 1.56f, w * .53f, 0, C(0x091125f9));

    if (a.moving && g.chapter != LUNA)
      for (int t = 0; t < 3; t++) {
        float age = fmodf(a.travel * .018f + t * .3333f, 1);
        disc(px - dir * (21 + age * 43) * scale, py - age * age * 22 * scale, scale * (2 + age * 5),
             alpha(CREAM, .68f * (1 - age)));
      }
    mirrored = (dir < 0) == (k < RAT);
    actor(k, px, py - w * .425f - hop, w, a.moving ? .09f * sinf(step) : 0, CW_WHITE, false);
    mirrored = false;
  }
  float width = 88 + scale * 23;
  rect(x, y + 17, width + 6, 14, 7, INK);
  rect(x + width * (a.strength * .005f - .5f), y + 17, width * a.strength * .01f, 8, 4, c);
  if (ally && g.cargo[i]) {
    float cx = x + 54 * scale, cy = y - 76 * scale;
    if (g.cargo[i] & 1)
      exhibit(1, cx, cy);
    if (g.cargo[i] & 2)
      exhibit(2, cx + (g.cargo[i] == 3 ? 73 : 0), cy);
  }
  if (picked) {
    float py = y - 94 * scale;
    diamond(x, py, 24, INK);
    diamond(x, py, 17, GOLD);
    if (a.boost)
      txt("Rush", x, py - 31, 26, CREAM);
  }
}
static void radar(void) {
  float x = 1655, y = 126;
  panel(x + 112, y + 63, 240, 142, GOLD);
  for (int i = 0; i < POSTS; i++)
    diamond(x + sites[i].x * .1167f, y + sites[i].y * .1167f, 9,
            g.owner[i] == 1 ? MINT
            : g.owner[i]    ? ROSE
                            : CREAM);
  for (int i = 0; i < ARMIES; i++)
    if (g.army[i].active)
      disc(x + g.army[i].pos.x * .1167f, y + g.army[i].pos.y * .1167f, i == g.selected ? 7 : 5,
           i == g.selected ? GOLD
           : i < TEAMS     ? MINT
                           : ROSE);
  float a = x - camX / z * .1167f, b = y - camY / z * .1167f, w = 224 / z, h = 126 / z;
  line(a, b, a + w, b, 2, CREAM);
  line(a, b, a, b + h, 2, CREAM);
  line(a + w, b, a + w, b + h, 2, CREAM);
  line(a, b + h, a + w, b + h, 2, CREAM);
}
static float boardPitch(void) { return .86f - .064f * (z - 1); }
static void spinCycle(void) {
  // Project soap in the washer door onto the same plane as its brass rim.
  float tilt = sqrtf(1 - boardPitch() * boardPitch());
  Point drum = view((Point){sites[MILL].x + 31, sites[MILL].y + 62 - 264 * (.117f + .5f * tilt)});
  if (drum.x > 1920 + 80 * z || drum.y < -80 * z || drum.y > 1080 + 80 * z)
    return;
  for (int j = 0; j < 30; j++) {
    float angle = j * 2.4f - clock_s() * (1.5f + .22f * sinf(j));
    float orbit = z * (17 + 12 * sinf(j * 4.5f + clock_s()));
    float px = drum.x + orbit * cosf(angle), py = drum.y + tilt * orbit * sinf(angle);
    float rad = z * (1.1f + 2.35f * pulse(j));
    disc(px, py, rad, alpha(C(0xbaffffff), .63f));
    disc(px, py, rad * .74f, C(0x168bbaaf));
    disc(px - rad * .26f, py - rad * .33f, rad * .29f, CW_WHITE);
  }
}
static void lamplight(void) {
  // Lanterns share the bridge posts' position and project with camera pitch.
  float tilt = sqrtf(1 - boardPitch() * boardPitch());
  for (int j = 0; j < 3; j++) {
    float y = ((float[]){176, 515, 824})[j];
    for (int i = 0; i < 4; i++) {
      Point p = view((Point){i & 1 ? 1064 : 816, y + (i & 2 ? 44 : -44) - tilt * 35});
      if (p.x < -160 || p.x > 2080 || p.y < -160 || p.y > 1240)
        continue;
      float t = pulse(j * 7 + i * 2.34f);
      halo(p.x, p.y, (54 + 8 * t) * z, alpha(C(0xff8725ff), .57f + .15f * t));
      disc(p.x, p.y, 3.4f * z, CREAM);
    }
  }
}
static void battlefield(void) {
  lamplight();
  for (int i = 0; i < 47; i++) {
    float phase = i * 2.39f + .023f * g.clock;
    Point p = view((Point){944 + 40 * sinf(i * 4.7f), fmodf(167.f * i + .33f * g.clock, 1080)});
    if (fabsf(p.y - (camY + 176 * z)) > 40 * z && fabsf(p.y - (camY + 515 * z)) > 40 * z &&
        fabsf(p.y - (camY + 824 * z)) > 40 * z)
      diamond(p.x, p.y, z * (2 + 1.5f * cosf(phase)), alpha(CREAM, .55f + .4f * sinf(phase)));
  }
  if (g.chapter == LAUNDRY) {
    spinCycle();
    // Small soap bubbles rise from the stream, then drift sideways and pop.
    for (int j = 0; j < 24; j++) {
      float age = fmodf(j * .61803f + g.clock * (.003f + .0012f * sinf(j * 7.1f)), 1);
      Point p =
          view((Point){944 + 52 * sinf(j * 11.8f + age * 3), 55 + 977 * fmodf(j * .413f, 1) - age * 50});
      float rad = z * (3 + 6 * pulse(j)) * sinf(age * 3.14159f);
      if (rad < 1)
        continue;
      disc(p.x, p.y, rad, alpha(MINT, .44f));
      disc(p.x + rad * .1f, p.y + rad * .1f, rad * .8f, alpha(C(0x275488ff), .34f));
      disc(p.x - rad * .35f, p.y - rad * .27f, rad * .25f, CREAM);
    }
  }
  if (g.chapter == FREEZE || g.chapter == LUNA) {
    for (int i = 0; i < 90; i++) {
      float t = g.clock * (.25f + .18f * sinf(i * 7.3f));
      Point p = view((Point){
          fmodf(1920 + 1291.27f * i + 32 * cosf(i * 14.1f + t * .017f), 1920),
          fmodf(713.6f * i + 57 * cosf(i * 4.2f) + 1080 + (g.chapter == FREEZE ? t : -t * .22f) + 108000,
                1080)});
      float sz = z * (1.7f + .83f * sinf(i * 7.47f));
      if (g.chapter == FREEZE)
        disc(p.x, p.y, sz, alpha(CW_WHITE, .84f));
      else
        diamond(p.x, p.y, sz * 2, alpha(MINT, .22f + .68f * pulse(i)));
    }
  }
  if (g.mode == FIGHT) {
    rect(960, 540, 1920, 1080, 0, alpha(INK, g.tactics ? .37f : .19f));
    return;
  }
  Army a = g.army[g.selected];
  for (int i = 0; i < TEAMS; i++)
    if (g.mode == MAP && g.army[i].active && distance(g.army[i].pos, g.army[i].goal) > 5)
      trail(g.army[i].pos, g.army[i].goal, i == g.selected ? GOLD : MINT);
  Point target = destination(g.cursor);
  if (g.mode == MAP && !g.follow)
    trail(a.pos, target, CREAM);
  for (int i = 0; i < 6; i++)
    marker(i);
  // The chapter boss guards the gate before it opens.
  Point gate = view(approach((Point){sites[MILL].x + 107, sites[MILL].y + 38}, 1550, 573));
  float bossSize = 120 * powf(z, .88f);
  sprite(glow, gate.x, gate.y, bossSize * 1.5f, bossSize * .55f, 0, C(0x140a26ee));
  actor(opponent(8, 0, g.night), gate.x, gate.y - bossSize * .43f, bossSize, .02f * sinf(g.clock * .048f),
        CW_WHITE, false);
  for (int i = ARMIES - 1; i >= 0; i--)
    if (g.army[i].active && i != g.selected)
      march(i);
  march(g.selected);
  if (g.mode == MAP && !g.follow) {
    Point p = view(target);
    for (int i = 0; i < 4; i++) {
      float t = i * 1.5708f, x = p.x + cosf(t) * 33, y = p.y + sinf(t) * 33;
      diamond(x, y, 20, INK);
      diamond(x, y, 13, GOLD);
    }
  }
  char s[160];
  if (g.editing) {
    panel(960, 540, 1440, 980, GOLD);
    heading("Muster the crew", 960, 125, 54);
    txt(g.swap < 0 ? "Choose a fighter to trade places" : "Choose a partner or return to the same slot", 960,
        193, 32, MINT);
    for (int j = 0; j < 9; j++) {
      int i = j / 3, k = g.crew[i][j % 3];
      float x = 740 + 342 * (j % 3), y = 350 + i * 216;
      if (!(j % 3))
        txt(g.army[i].active ? callsign[i] : "Fallen", 430, y, 31, g.army[i].active ? CREAM : ROSE);
      panel(x, y, 320, 202, j == g.slot ? GOLD : j == g.swap ? MINT : C(0x56516aff));
      if (j == g.slot)
        halo(x, y, 268, alpha(GOLD, .4f));
      if (k >= 0)
        actor(k, x, y - 20, 144, 0, CW_WHITE, false);
      txt(k >= 0 ? names[k] : "Recruit slot", x, y + 73, 27, j == g.swap ? MINT : j == g.slot ? GOLD : DIM);
    }
    prompt("{left} {up} {down} {right}   Choose        {order}   Swap        {back}   Return", 960, 927, 31);
    return;
  }
  if (g.mode == CONTACT) {
    panel(960, 100, 960, 130, ROSE);
    snprintf(s, sizeof s, "%s    /    %s", callsign[g.attacker],
             g.defender == ARMIES ? speakerName(opponent(8, 0, g.night)) : "Raiders spotted");
    heading(s, 960, 78, 39);
    txt(g.support >= 0 ? "Allied reinforcements in range" : "Fighting without support", 960, 133, 28, MINT);
    // Keep the threat short enough to read during the two-second contact window.
    static const char *taunt[][2] = {{"Nobody move the cheese.", "This bridge has a cover charge."},
                                     {"Package for the weakest one!", "Special delivery. Duck."},
                                     {"You have nine lives too, right?", "I already called dibs."},
                                     {"Who threw that?", "Last chance to say good boy."},
                                     {"Everybody breathe in.", "I brought the family size."},
                                     {"Your castle owes me back taxes.", "Permit to honk, please."}};
    int foe = g.u[3].kind;
    snprintf(s, sizeof s, "%s    \"%s\"", names[foe], taunt[foe - RAT][(g.night + g.clashes) % 2]);
    if (g.chapter >= FONDUE) {
      static const char *remarks[][5] = {
          {"A river of cheese. I have peaked.", "No diving. It's very stringy.", "I only came for the cream.",
           "Fetch me a breadstick.", "My ladle outranks you."},
          {"I was told there would be fondue.", "My co-pilot is a frozen pea.",
           "My tongue is stuck to the runway.", "My nose is supposed to be cold.",
           "I'm here to defrost the pilot."},
          {"I brought my own grater.", "I flew here. Never again.", "I pushed a cup into orbit.",
           "One throw. Still waiting.", "Nobody can hear me crunch."}};
      snprintf(s, sizeof s, "%s    \"%s\"", speakerName(foe), remarks[g.chapter - FONDUE][foe - RAT]);
    } else if (g.chapter != CANAL) {
      static const char *warnings[2][5] = {
          {"That sock was like a brother to me.", "Air dry? Finally, a job for me.",
           "I folded those. With my claws.", "No fetch before the rinse.", "Cold wash. I bleed green."},
          {"I plead the cheese.", "I saw it all from the gutter.", "I demand a trial by nine lives.",
           "My chicken has a lawyer.", "Do I look like a stool pigeon?"}};
      if (foe != BOAR)
        snprintf(s, sizeof s, "%s    \"%s\"", names[foe], warnings[g.chapter - 1][foe - RAT]);
    }
    if (g.defender == ARMIES && (g.chapter == LAUNDRY || g.chapter == COURT))
      snprintf(s, sizeof s, "%s",
               g.chapter == LAUNDRY ? "Brutus    \"Nobody touches my delicates.\""
                                    : "Baron von Bin    \"I object to the chicken.\"");
    panel(960, 822, 1090, 70, ROSE);
    txt(s, 960, 822, 32, CREAM);
    panel(960, 961, 1430, 150, GOLD);
    bool pincer = g.support >= 0 && g.stock >= 2 && g.defender != ARMIES;
    prompt(pincer ? "{plan}  Tactics      {order}  Fight for loot      {special}  Pincer attack (2 supplies)"
                  : "{plan}  Set tactics        {order}  Start battle",
           960, 924, 32);
    rect(960, 998, 906, 14, 7, INK);
    rect(510 + 3.75f * g.countdown, 998, 7.5f * g.countdown, 10, 4, GOLD);
    return;
  }
  panel(262, 55, 480, 83, GOLD);
  snprintf(s, sizeof s, "%s    /    %d%%", callsign[g.selected], a.strength);
  heading(s, 262, 54, 32);
  panel(960, 55, 810, 83, g.plan ? GOLD : MINT);
  if (g.breach)
    snprintf(s, sizeof s, "Save your keep!    %d seconds", (419 - g.breach) / 60);
  else if (g.chapter >= FONDUE) {
    if (g.siege == 900)
      snprintf(s, sizeof s, "Send a squad to %s", postName[g.chapter][MILL]);
    else if (g.chapter == FONDUE)
      snprintf(s, sizeof s, "Hold Oven and Pump together    /    %.1f s", (120 - g.progress) / 60.f);
    else if (g.chapter == FREEZE)
      snprintf(s, sizeof s, "Staff Toaster or Thermos    /    Heat %d%%", g.progress / 8);
    else
      snprintf(s, sizeof s, "%s    /    Patrols beaten %d of 3",
               g.owner[0] == 1 ? "Dish online" : "Capture the Dish", g.clashes < 3 ? g.clashes : 3);
  } else if (g.chapter == LAUNDRY)
    snprintf(s, sizeof s, "%s",
             g.evidence == 3   ? "Take both socks to the Spin Cycle"
             : g.evidence == 1 ? "Find the other sock at Lost & Found"
             : g.evidence == 2 ? "Find the other sock at the Sock Shop"
                               : "Collect socks at Sock Shop and Lost & Found");
  else if (g.chapter == COURT) {
    int carried = g.cargo[0] | g.cargo[1] | g.cargo[2];
    snprintf(s, sizeof s, "%s",
             carried           ? "Escort marked squads to High Court"
             : g.evidence == 1 ? "Fetch Sir Squeaks at the Stand"
             : g.evidence == 2 ? "Fetch the baker at the Post Office"
                               : "Capture Post Office and Stand for witnesses");
  } else if (g.held >= 3 && g.siege < 900)
    snprintf(s, sizeof s, "Hold three to open the Foundry     /     %d seconds", (959 - g.siege) / 60);
  else if (g.held >= 3)
    snprintf(s, sizeof s, "Send a squad to the Foundry");
  else
    snprintf(s, sizeof s, "Hold three outposts     %d / 3     •     Defend your keep", g.held);
  txt(s, 960, 55, 32, g.breach ? ROSE : CREAM);
  if (g.chapter == FREEZE && g.progress > 0) {
    float width = 746 * g.progress / 800.f;
    rect(960 + (width - 746) / 2, 91, width, 8, 4, g.progress == 800 ? MINT : GOLD);
  }
  panel(1655, 55, 484, 83, MINT);
  snprintf(s, sizeof s, "%s    /    %d supplies    /    %.1fx", g.plan ? "Paused" : "Live", g.stock, z);
  txt(s, 1655, 55, 29, g.plan ? GOLD : MINT);
  if (z > 1.18f)
    radar();
  if (g.routed) {
    panel(960, 908, 546, 64, MINT);
    txt("Pincer attack! Raiders scattered.", 960, 908, 30, MINT);
  } else if (g.notice) {
    panel(960, 908, 690, 68, ROSE);
    snprintf(s, sizeof s, "%s fell. Regroup and resume.", callsign[g.notice - 1]);
    txt(s, 960, 908, 31, CREAM);
  } else if (g.newsTime && !g.plan && g.follow) {
    panel(960, 908, 1230, 72, GOLD);
    txt(bulletin[g.news], 960, 908, 31, CREAM);
  } else if (!g.follow || g.plan || z > 1.45f) {
    int site = nearby(target);
    const char *benefits[] = {"Extra health",
                              "Extra armor",
                              "Faster attacks",
                              "Extra damage",
                              "Recover here",
                              g.chapter >= FONDUE    ? (const char *[]){"Defeat Grub", "Defeat Fuse",
                                                                        "Defeat Whiskers"}[g.chapter - FONDUE]
                              : g.chapter == LAUNDRY ? "Challenge Brutus"
                                                     : "Defeat Baron von Bin"};
    if (site >= 0)
      snprintf(s, sizeof s, "%s    /    %s", postName[g.chapter][site], benefits[site]);
    else
      snprintf(s, sizeof s, "%s  +  %s     /     %s", names[g.crew[g.selected][0]],
               names[g.crew[g.selected][1]],
               !g.follow                     ? "Set destination"
               : a.moving                    ? "Marching"
               : distance(a.goal, a.pos) > 1 ? "Orders set"
                                             : "Standing by");
    panel(960, 919, 656, 62, GOLD);
    txt(s, 960, 919, 27, CREAM);
  }
  panel(960, 1014, 1810, 99, GOLD);
  prompt(g.plan ? "{left} {up} {down} {right}  Aim     {order}  Move     {back}  Next squad     {closer} "
                  "{wider}  Zoom     {plan}  Resume     {special}  Crew"
                : "{left} {up} {down} {right}  Aim     {order}  Move     {back}  Next squad     {closer} "
                  "{wider}  Zoom     {plan}  Plan     {special}  Rally (2)",
         960, 994, 29);
}
