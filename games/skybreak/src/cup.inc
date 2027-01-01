// Each sector starts from a clean run on the main line. Keep the splits
// fixed across saves, including the slow starts and the long uphill on
// Crownline. A rival never speeds up in response to the player.
static const unsigned short clean[ROUTES][61] = {
    {0,    194,  326,  448,  570,  684,  799,  920,  1038, 1157, 1279, 1395, 1509,
     1628, 1745, 1862, 1983, 2102, 2218, 2338, 2455, 2568, 2687, 2806, 2923},
    {0,    191,  319,  439,  556,  668,  785,  904,  1019, 1138, 1255, 1368, 1486, 1599,
     1711, 1832, 1951, 2066, 2184, 2297, 2410, 2529, 2642, 2757, 2879, 2995, 3111, 3226,
     3338, 3455, 3575, 3688, 3806, 3925, 4038, 4153, 4267, 4379, 4500, 4621, 4735},
    {0,    187,  308,  425,  538,  649,  768,  880,  993,  1111, 1223, 1337, 1449, 1560, 1679, 1793,
     1905, 2025, 2136, 2249, 2361, 2473, 2590, 2705, 2817, 2937, 3050, 3161, 3275, 3387, 3502, 3618,
     3730, 3849, 3962, 4074, 4189, 4301, 4414, 4532, 4645, 4761, 4874, 4985, 5101, 5215, 5327, 5446,
     5560, 5673, 5786, 5898, 6013, 6128, 6239, 6359, 6475, 6587, 6700, 6812, 6925},
    {0,    197,  335,  455,  568,  687,  806,  924,  1040, 1155, 1274, 1394, 1511, 1624, 1738, 1856,
     1980, 2105, 2221, 2335, 2450, 2568, 2689, 2806, 2920, 3039, 3158, 3277, 3392, 3504, 3620},
    {0,    183,  307,  423,  537,  649,  765,  877,  997,  1114, 1232, 1344, 1460,
     1572, 1688, 1804, 1922, 2039, 2154, 2268, 2381, 2496, 2609, 2728, 2842, 2960,
     3072, 3186, 3298, 3412, 3524, 3640, 3753, 3867, 3980, 4091, 4205},
    {0,    188,  312,  424,  535,  651,  762,  874,  987,  1108, 1224, 1335, 1447, 1559, 1673, 1786, 1897,
     2009, 2127, 2238, 2350, 2461, 2580, 2696, 2808, 2919, 3033, 3145, 3257, 3368, 3479, 3599, 3717, 3828,
     3940, 4055, 4167, 4278, 4389, 4506, 4622, 4735, 4847, 4958, 5073, 5187, 5299, 5410, 5530},
    {0,    196,  339,  476,  618,  760,  902,  1041, 1180, 1322, 1466, 1609, 1750, 1873, 1996, 2126, 2250,
     2381, 2507, 2627, 2755, 2892, 3024, 3150, 3280, 3405, 3530, 3660, 3789, 3922, 4057, 4188, 4322},
};

// Red is strongest in the alpine rounds. Teal favours narrow ridges and
// yellow carries more speed through long, open turns.
static int seedPlace(int route, int rider) {
  static const unsigned char order[ROUTES][OPPONENTS] = {{0, 2, 1}, {2, 0, 1}, {1, 0, 2}, {2, 1, 0},
                                                         {0, 1, 2}, {1, 2, 0}, {0, 2, 1}};
  return order[route][rider];
}
int cupFinish(int route, int rider) {
  static const short podium[ROUTES][OPPONENTS] = {{2907, 3042, 3152}, {4699, 4860, 5116}, {6855, 7084, 7411},
                                                  {3574, 3720, 3864}, {4142, 4283, 4492}, {5443, 5654, 5900},
                                                  {4147, 4358, 4537}};
  return podium[route][seedPlace(route, rider)];
}
int cupPoints(int place) {
  static const int points[FIELD] = {10, 6, 3, 1};
  return points[place - 1];
}
int cupPlace(int route, int ticks) {
  int rank = 1;
  for (int i = 0; i < OPPONENTS; i++)
    rank += cupFinish(route, i) < ticks;
  return rank;
}

// Break a series tie first on wins, then on runner-up finishes. Equal
// records favour the player, as does a dead heat across the finish line.
static int countback(const Standings *table, int i) {
  return table->points[i] * 64 + table->wins[i] * 8 + table->seconds[i];
}
Standings standings(const unsigned times[ROUTES]) {
  Standings table = {0};
  for (int k = 0; k < ROUTES; k++) {
    if (!times[k])
      continue;
    ++table.rounds;
    int place = cupPlace(k, times[k]);
    for (int i = 0; i < FIELD; i++) {
      int rank = place;
      if (i) {
        rank = 1 + seedPlace(k, i - 1);
        rank += rank >= place;
      }
      table.points[i] += cupPoints(rank);
      table.wins[i] += rank == 1;
      table.seconds[i] += rank == 2;
    }
  }
  for (int i = 0; i < FIELD; i++) {
    int j = i;
    while (j && countback(&table, table.order[j - 1]) < countback(&table, i)) {
      table.order[j] = table.order[j - 1];
      --j;
    }
    table.order[j] = i;
  }
  return table;
}
static int cupSplit(int k, int rider, int gateNo) {
  if (!gateNo)
    return 0;
  int count = length(k) / 45;
  if (gateNo >= count)
    return cupFinish(k, rider);
  // The leader makes a sustained attack before the first bend,
  // while the other riders conserve more energy for the lower half.
  int rank = seedPlace(k, rider);
  float pace = (float[]){65, 62, 48, 60, 59, 36, 89}[k];
  float build = (gateNo - 1.f) / (count - 1);
  float change = (cupFinish(k, rider) - clean[k][count]) * build;
  float lead = 38 + (pace - 38) * ease(gateNo, 1, 5);
  float attack = lead * (1 - ease(build, .75f, 1));
  float surge =
      (12 * sinf(.61f * gateNo + 1.74f * k) + 7 * cosf(1.06f * gateNo + .52f * k)) * ease(gateNo, 1, 5);
  float group = (14 * rank + surge) * (1 - build) - attack * (1 - .3f * rank * ease(gateNo, 1, 7));
  group += rank * 5 * sinf(.52f * gateNo + k) * (1 - build) * ease(gateNo, 1, 8);
  return clean[k][gateNo] + (int)roundf(change + group);
}
static float grid(int rank) { return 10.9f - 3.65f * rank; }
static float racePosition(int k, int rider, int next, int tick) {
  int start = cupSplit(k, rider, next - 1), finish = cupSplit(k, rider, next);
  if (tick >= finish)
    return next * 45.f;
  float f = (tick - start) / (float)(finish - start);
  float from = next == 1 ? grid(seedPlace(k, rider)) : 45 * (next - 1);
  // Match the initial rollout from 8 m/s and carry speed into the lip.
  if (next == 1)
    f -= .41f * f * (1 - f);
  return from + (45 * next - from) * f;
}
static float racingLine(const Ride *r, int i) {
  const Competitor *b = &r->pack[i];
  int k = r->route;
  float t = b->s;
  int marker = (int)(t / 45 + .5f);

  float base = .39f * sinf(.163f * t + 2.4f * i) + .21f * cosf(.263f * t - .74f * i);
  if (t < 22) {
    float stagger = (float[]){.04f, -.93f, .75f}[seedPlace(k, i)];
    base = stagger + (base - stagger) * ease(t, 10, 22);
  }
  if (marker && marker * 45 < length(k)) {
    float steer = 1 - ease(fabsf(t - marker * 45), 1.9f, 17);
    base += steer * (.79f * gate(k, marker) - base);
  }
  if (k == CROWNLINE) {
    int fork = (int)(t / 45);
    if (!outsideGate(k, fork))
      ++fork;
    if (outsideGate(k, fork) && (fork / 3 + i) % 3 == 0) {
      float weight = 1 - ease(fabsf(t - 45 * fork), 22, 37);
      base += weight * (outsideLine(k, t) - base);
    }
  }
  return base;
}
static void chooseLane(Ride *r, int i) {
  Competitor *b = &r->pack[i];
  int k = r->route, up = bankSide(k);
  float t = b->s, dx = fabsf(t - r->s), base = racingLine(r, i);
  // Look ahead before cutting into a pinch. Directly clamping to the
  // width at this instant can move a rider a quarter metre in one tick.
  float rim = edge(k, t) - .06f, cliff = downhillEdge(k, t) - .06f;
  if (dx < 7 || k == CROWNLINE) {
    for (int j = 1; j <= 4; j++) {
      float ahead = t + .8f * j;
      rim = fminf(rim, edge(k, ahead) - .06f + .149f * j);
      cliff = fminf(cliff, downhillEdge(k, ahead) - .06f + .149f * j);
    }
  }
  if (dx >= 6)
    b->side = 0;
  else if (!b->side || dx > 3.25f) {
    float predicted = (r->x + .21f * r->slide) * up;
    if (!b->side || fabsf(predicted) > .54f)
      b->side = predicted > .07f ? -1 : 1;
    if (base * up < -1.65f && predicted > base * up + .5f)
      b->side = -1;
  }
  if (b->side) {
    float x = up * (r->x + .06f * r->slide);
    float target = b->side < 0 ? fminf(up * base, x - 1.14f) : fmaxf(up * base, x + 1.14f);
    base += (up * target - base) * (1 - ease(dx, 1.85f, 6));
  }
  // Lock the passing side until the bikes separate. Share an especially
  // narrow shelf by leaning the player in from the edge as the bars meet.
  float lane = up * base;
  if (r->tick) {
    float last = b->x * up;
    lane = last + fminf(.112f, fmaxf(-.112f, lane - last));
  }
  lane = fminf(rim, fmaxf(-cliff, lane));
  if (dx < 2.2f && b->side && r->x * up >= -downhillEdge(k, r->s)) {
    float room = .8f * (1 - ease(dx, 1.21f, 2.2f));
    float missing = room - b->side * (lane - r->x * up);
    if (missing > 0) {
      float move = fminf(.09f, missing);
      r->x -= up * b->side * move;
      if (r->slide * up * b->side > 0)
        r->slide *= .53f;
    }
  }
  b->x = up * lane;
}
// Each rider has favourite jumps. Use the space at the lip for the
// whole trick. The same choice survives rewinding through the apex.
int cupMove(const Ride *r, int id) {
  const Competitor *b = &r->pack[id];
  if (!r->cup || !b->space || fabsf(rivalAir(r->route, b->s)) >= 1)
    return AIR;
  int gate = (int)(b->s / 45 + .5f);
  if (!id) {
    if (gate == 1 || gate == 17 || gate == 31)
      return FLIP;
    if (r->route == CROWNLINE)
      return gate == 7 || gate == 22 ? SPIN : WHIP;
    if (r->route == CLOUDSPIRE)
      return WHIP;
    return gate % 3 == 0 ? WHIP : SPIN;
  }
  if (id == 1)
    return gate == 7 || gate == 27 ? FLIP : gate % 5 == 2 ? SPIN : WHIP;
  return gate == 12 || gate == 24 ? FLIP : gate % 4 == 0 ? SPIN : WHIP;
}
void startCup(Ride *r) {
  r->cup = 1;
  r->place = FIELD;
  for (int i = 0; i < OPPONENTS; i++) {
    r->pack[i] = (Competitor){.next = 1, .s = grid(seedPlace(r->route, i)), .crank = i * 2.04f};
    chooseLane(r, i);
  }
  r->rival = r->pack[0].s;
}
static void advancePack(Ride *r, float before) {
  int k = r->route;
  r->place = 1;
  r->pass = 0;
  for (int i = 0; i < OPPONENTS; i++) {
    Competitor *b = &r->pack[i];
    float old = b->s;
    // Ride out after the finish so the line is clear for the others.
    int elapsed = r->tick - cupFinish(k, i);
    if (elapsed >= 0)
      b->s = length(k) + fminf(32 - 5 * seedPlace(k, i), elapsed * .34f);
    else {
      if (r->tick >= cupSplit(k, i, b->next))
        ++b->next;
      b->s = racePosition(k, i, b->next, r->tick);
    }
    chooseLane(r, i);
    // Choose before takeoff and carry the rotation all the way through
    // landing, even when the player passes under the rider in mid-air.
    // Station spacing changes with grade. Check horizontal metres.
    if (fabsf(rivalAir(k, old)) >= 1)
      b->space = fabsf(courseRun(k, b->s) - courseRun(k, r->s)) > 6.1f;
    b->crank += fminf(.173f, .48f * (b->s - old)) * ease(fabsf(rivalAir(k, b->s)), 1, 1.5f);
    if (b->s > r->s)
      ++r->place;
    if ((old > before) != (b->s > r->s)) {
      r->pass = (i + 1) * (b->s > r->s ? -1 : 1);
      if (r->pass > 0 && r->draft > .12f && b->pocket) {
        ++r->passes;
        r->passNotice = 56;
        b->pocket = 0;
      }
    }
    if (b->pocket)
      --b->pocket;
  }
  r->rival = r->pack[0].s;
  r->rivalCrank = r->pack[0].crank;
}
