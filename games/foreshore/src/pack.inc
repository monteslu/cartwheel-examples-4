// A rolling half-distance pursuit. The road is closed. These riders
// can use both lanes and the only opening is the one they leave you.
typedef struct {
  float start, x, speed, drag, bias, cut, read, limit;
} Approach;
static const Approach approach[PACK_RIVALS] = {
    // station, grid, pace, resistance, preferred side, apex, look-ahead, lateral load
    {11.72f, -.41f, 24.55f, .00245f, -.31f, 1.89f, .53f, 10.44f},
    {9.36f, 1.87f, 24.1f, .00222f, .91f, 1.39f, .74f, 8.86f},
    {6.05f, -1.95f, 24.7f, .00246f, -1.1f, 1.30f, .47f, 9.86f},
    {3.18f, .37f, 23.5f, .00255f, .26f, 1.85f, .77f, 8.98f}};
static void launchPack(Race *r) {
  bool knockout = r->mode == KNOCKOUT;
  r->s = r->rolling = knockout ? 0 : PACK_START;
  r->x = .43f;
  r->tuck = 1;
  r->speed = r->peak = knockout ? 21.8f : 24.82f;
  r->pack.rank = PACK_RIVALS + 1;
  r->pack.lead = 0;
  for (int i = 0; i < PACK_RIVALS; i++) {
    const Approach *a = &approach[i];
    PackRider *m = r->pack.member + i;
    m->s = m->pose.rolling = r->s + a->start;
    m->x = m->pose.line = m->pose.wake = m->target = a->x;
    m->pose.hand = 1;
    m->pose.tuck = 1;
    m->speed = a->speed - (knockout ? 3.1f : 0);
  }
  PackRider *m = r->pack.member;
  r->rival = m->s;
  r->rivalX = m->x;
  r->rivalSpeed = m->speed;
  r->blue = m->pose;
}
static float wakeBehind(const PackRider *m, float s, float x) {
  float gap = m->s - s;
  float d = fabsf(m->pose.wake - x);
  float width = .65f + .046f * gap;
  return easeIn((gap - 1.27f) / .72f) * easeIn((15 - gap) / 6) * easeIn((width + .23f - d) / .55f) *
         easeIn((width + 1.18f - fabsf(m->x - x)) / .81f);
}
static void packDraft(Race *r, bool tuck, bool slide) {
  float tug = 0;
  if (tuck && !slide)
    for (int i = 0; i < PACK_RIVALS; i++)
      if (!(r->ko.retired & (1 << i)))
        tug = fmaxf(tug, wakeBehind(r->pack.member + i, r->s, r->x));
  r->tow += (tug - r->tow) * (tug > r->tow ? .064f : .093f);
  if (tug > .47f) {
    if (++r->drafting == 39 && !r->credited) {
      earn(r, TOW, 100);
      r->credited = true;
    }
  } else if (r->tow < .1f)
    r->drafting = 0;
}
// Select an opening before committing. Each rider sees the same
// previous state. Look both ahead and to the flank the deck is about
// to cross. Keep carrying momentum if the line will be clear on arrival.
static float opening(const PackRider *a, int i, float line) {
  const PackRider *self = a + i;
  float best = 1e6f, target = line;
  for (int n = -7; n <= 7; n++) {
    float x = n * .439f;
    float cost = 1.32f * (x - line) * (x - line) + .56f * (x - self->target) * (x - self->target) +
                 .35f * (x - self->x) * (x - self->x);
    for (int j = 0; j <= PACK_RIVALS; j++) {
      if (i == j)
        continue;
      const PackRider *m = a + j;
      float gap = m->s - self->s;
      if (gap > 15 || gap < -6)
        continue;
      float closing = self->speed - m->speed;
      float until = clamp((gap - 1.22f) / fmaxf(.62f, closing), .29f, .91f);
      float soon = gap - until * closing;
      float danger = easeIn((4.9f - soon) / 3.15f) * easeIn((soon + 3.69f) / 2.76f);
      float predict = m->x + clamp(m->pose.vx * .43f, -.721f, .721f);
      float dx = x - predict;
      // A wheel already alongside owns its side until cleared.
      float side = self->x > m->x ? 1.f : -1.f;
      if (fabsf(gap) < 2.58f && fabsf(self->x - m->x) > .68f)
        cost += easeIn((1.39f - side * dx) / .99f) * 18.4f;
      cost += danger * easeIn((1.95f - fabsf(dx)) / 1.18f) * 11.5f;
      float chase = easeIn((gap - 3.1f) / 2.33f) * easeIn((13 - gap) / 5);
      cost -= .78f * chase * easeIn((1.19f - fabsf(x - m->pose.wake)) / .863f);
    }
    if (cost < best) {
      target = x;
      best = cost;
    }
  }
  return target;
}
// A glance and a balancing elbow lead the actual change of line.
// Oncoming traffic is absent in this closed-road event.
static void planMember(const PackRider *a, int i, PackRider *b, const Knockout *ko) {
  const Approach *p = approach + i;
  float speed = a[i].speed;
  float corner = curve(b->s + speed * p->read);
  float line = p->bias + p->cut * tanhf(corner * 72);
  // Gold and violet favour the outside of the approaching bend.
  // Teal crosses to grab the long wake on the first straight.
  float next = curve(b->s + speed * 1.46f);
  if (i == 1)
    line -= 1.33f * tanhf(74 * next);
  if (i == 2)
    line -= .94f * tanhf(64 * next);
  if (i == 3)
    line -= 1.48f * easeIn((b->s - 598) / 53) * easeIn((779 - b->s) / 71);
  if (ko) {
    // Each pair of bends favours a different side on the longer
    // road. The lead board takes a wide approach to the first left.
    float outside = easeIn((515 - b->s) / 103);
    float entry = easeIn((b->s - 71) / 87) * easeIn((254 - b->s) / 43);
    line += outside * ((i == 1 ? -.71f : i == 3 ? .56f : .12f) + (i == 0 ? -1.1f : 0) * tanhf(82 * next));
    line += entry * (i == 2 ? 1.48f : i == 3 ? -1.82f : .27f);
    if (ko->turnOff[i]) {
      b->easeOff = fminf(1, b->easeOff + .021f);
      line = blend(line, ko->turnOff[i] * 3.23f, easeIn(b->easeOff));
    }
  }
  float planned = opening(a, i, line);
  b->target += clamp((planned - b->target) * .12f, -.123f, .123f);
  b->pose.line += (b->target - b->pose.line) * .148f;
  float desired = clamp((b->pose.line - b->x) * 3.88f, -3.52f, 3.52f);
  b->pose.vx += clamp((desired - b->pose.vx) * .19f, -.254f, .254f);
  b->x = clamp(b->x + b->pose.vx / 60, -3.43f, 3.43f);
  b->pose.wake += clamp((b->x - b->pose.wake) * .083f, -.072f, .072f);
  float tow = 0, glance = 0, focus = 0, closed = 0;
  for (int j = 0; j <= PACK_RIVALS; j++)
    if (i != j) {
      const PackRider *m = a + j;
      float gap = m->s - b->s;
      if (!ko || !(ko->retired & (1 << j)))
        tow = fmaxf(tow, wakeBehind(m, b->s, b->x));
      float dx = m->x - b->x;
      float side =
          easeIn((gap + 4.68f) / 3.31f) * easeIn((2.9f - gap) / 2.68f) * easeIn((3.85f - fabsf(dx)) / 1.87f);
      if (side > focus) {
        focus = side;
        glance = side * copysignf(1, dx);
      }
      float closing = speed - m->speed;
      if (gap > 1.32f && gap < 11 && closing > 0) {
        closed = fmaxf(closed, clamp(closing - .38f, 0, 6) * easeIn((3.89f + .29f * closing - gap) / 2.11f) *
                                   easeIn((1.34f - fabsf(dx)) / .75f));
      }
    }
  b->glance += .097f * (glance - b->glance);
  b->look +=
      (clamp(.602f * b->glance + .37f * tanhf(68 * corner) + .385f * (b->target - b->x), -.961f, .961f) -
       b->look) *
      .128f;
  b->tow += .064f * (tow - b->tow);
  float limit = sqrtf(p->limit / fmaxf(.00001f, fabsf(corner)));
  float brake = clamp((speed - limit) * 1.54f, 0, 6.13f);
  float gravity = 1.45f + 5 * (grade(b->s) - grade(b->s + 1));
  float drag = p->drag * speed * speed * (1 - .54f * b->tow);
  if (ko) {
    // Wind opens the leathers as an eliminated rider stands up.
    // All active riders accelerate from the grade alone.
    // Use the full tuck on the long home straight. The heavier
    // jackets only slow the field in the exposed first section.
    float downhill = easeIn((b->s - 840) / 89);
    float jacket = (i == 3 ? .00011f : .000035f) * easeIn((357 - b->s) / 189);
    drag += (jacket + .000025f - .000253f * downhill + .018f * easeIn(b->easeOff)) * speed * speed;
    brake *= (1 - b->easeOff);
  }
  b->pose.brake = brake;
  b->speed = clamp(b->speed + (gravity - drag - brake - closed) / 60, 7, 34);
  b->s += b->speed / 60;
}
static void checkPace(const PackRider *a, PackRider *b) {
  for (int i = 0; i <= PACK_RIVALS; i++) {
    float slow = 0;
    for (int j = 0; j <= PACK_RIVALS; j++) {
      if (i == j)
        continue;
      float gap = a[j].s - a[i].s;
      if (gap < .09f || gap > 12)
        continue;
      float closing = b[i].speed - b[j].speed;
      if (closing <= .013f)
        continue;
      float dx = fabsf(b[i].x - b[j].x);
      float future = fabsf(b[i].x - b[j].x + .17f * (a[i].pose.vx - a[j].pose.vx));
      float shield = easeIn((1.49f - fminf(dx, future)) / .78f);
      float braking = clamp(60 * (a[j].speed - b[j].speed), 0, 6.74f);
      float room = fmaxf(.012f, gap - 1.659f);
      float load = .58f * closing * closing / room;
      slow = fmaxf(slow, shield * easeIn((load - .55f) / 2.2f) *
                             fminf(closing * 60, fminf(8.51f, load * 1.14f) + braking));
    }
    b[i].speed = fmaxf(7, b[i].speed - slow / 60);
    b[i].s = a[i].s + b[i].speed / 60;
  }
}
// Boards are 1.02 m long. A trailing board will scrub its speed if
// boxed in. Once they are abreast, the pair keeps its lateral order
// until both sets of wheels are safely past. Solve all pairs together
// so two riders cannot push a third straight through a fourth.
static void passClearance(const PackRider *a, PackRider *b) {
  checkPace(a, b);
  const float space = 1.046f, tail = 1.395f;
  for (int pass = 0; pass < 11; pass++) {
    bool moved = false;
    for (int i = 0; i < PACK_RIVALS; i++)
      for (int j = i + 1; j <= PACK_RIVALS; j++) {
        float ds = fabsf(b[i].s - b[j].s), dx = fabsf(b[i].x - b[j].x);
        float wide = space - .434f * easeIn((ds - .33f) / 1.063f);
        if (ds >= tail - .00002f || dx >= wide - .00002f)
          continue;
        moved = true;
        if (fabsf(a[i].s - a[j].s) > tail - .0009f) {
          int front = a[i].s > a[j].s ? i : j, rear = i + j - front;
          float ds = b[front].s - tail - a[rear].s;
          b[rear].speed = fminf(b[rear].speed, fmaxf(7, ds * 60));
          b[rear].s = a[rear].s + b[rear].speed / 60;
          continue;
        }
        float side = a[i].x > a[j].x ? 1 : -1;
        float split = fmaxf(0, wide - side * (b[i].x - b[j].x));
        float ix = side * b[i].x, jx = -side * b[j].x;
        float roomI = fmaxf(0, 3.57f - ix), roomJ = fmaxf(0, (j == PACK_RIVALS ? 4.01f : 3.57f) - jx);
        float give = clamp(split * (j == PACK_RIVALS ? .682f : .5f), fmaxf(0, split - roomJ), roomI);
        b[i].x += side * give;
        b[j].x -= side * (split - give);
      }
    if (!moved)
      break;
  }
}
static void posture(const PackRider *a, PackRider *b, int i) {
  PackRider *m = b + i;
  Rival *p = &m->pose;
  p->vx = (m->x - a[i].x) * 60;
  float bend = curve(m->s + .238f * m->speed), load = bend * m->speed * m->speed;
  if (p->brake > .217f && p->slide < .044f)
    p->hand = copysignf(1, curve(m->s + m->speed * approach[i].read));
  float fold = 0, room = 1;
  for (int j = 0; j <= PACK_RIVALS; j++)
    if (j != i) {
      float gap = b[j].s - m->s, dx = b[j].x - m->x;
      float space = hypotf(gap, dx - .59f * p->hand);
      fold = fmaxf(fold, easeIn((2.82f - fabsf(gap)) / 1.75f) * easeIn((2.26f - fabsf(dx)) / 1.28f));
      room = fminf(room, easeIn((space - .96f) / .816f));
    }
  m->reach += .12f * (fold - m->reach);
  float carve = clamp(.084f * load + .122f * p->vx, -1, 1) * (1 - .45f * m->reach);
  float slide = easeIn((p->brake - .12f) / 1.54f) * room;
  float tuck = (.979f - .86f * easeIn((fabsf(load) - 2.6f) / 7.24f));
  p->lean += .118f * (carve - p->lean);
  p->slide += .136f * (slide - p->slide);
  p->tuck += .1f * (fmaxf(tuck, .95f * fold) * (1 - slide) * (1 - m->easeOff) - p->tuck);
  float pressure = .31f * p->tuck + .47f * p->slide + .17f * m->easeOff;
  float shift = road(m->s) - road(a[i].s);
  float travel = shift + m->x - a[i].x;
  float yaw = atanf(shift * 60 / m->speed) - atanf(travel * 60 / m->speed);
  p->yaw += .21f * (yaw - p->yaw);
  p->rolling += hypotf(m->speed / 60, travel) * (1 - .911f * p->slide);
  float angle = truckLine(p->yaw, p->lean, p->hand * p->slide).angle;
  boardLoad(&p->pump, &p->spring, pressure, a[i].s, a[i].x, m->s, m->x, angle);
}
static void racePack(Race *r, float from, float left) {
  PackRider a[PACK_RIVALS + 1], b[PACK_RIVALS + 1];
  for (int i = 0; i < PACK_RIVALS; i++)
    a[i] = b[i] = r->pack.member[i];
  a[PACK_RIVALS] = (PackRider){.s = from, .x = left, .speed = r->speed, .pose = {.vx = r->vx, .wake = left}};
  b[PACK_RIVALS] = (PackRider){.s = r->s, .x = r->x, .speed = r->speed};
  for (int i = 0; i < PACK_RIVALS; i++)
    planMember(a, i, b + i, r->mode == KNOCKOUT ? &r->ko : NULL);
  passClearance(a, b);
  r->s = b[PACK_RIVALS].s;
  r->speed = b[PACK_RIVALS].speed;
  if (r->x != b[PACK_RIVALS].x) {
    r->x = b[PACK_RIVALS].x;
    r->vx = (r->x - left) * 60;
  }
  r->pack.rank = 1;
  int leader = 0;
  while (leader + 1 < PACK_RIVALS && (r->ko.retired & (1 << leader)))
    leader++;
  for (int i = 0; i < PACK_RIVALS; i++) {
    posture(a, b, i);
    r->pack.member[i] = b[i];
    if (r->ko.retired & (1 << i))
      continue;
    if (b[i].s > b[leader].s)
      leader = i;
    if (b[i].s > r->s)
      r->pack.rank++;
    if ((r->s > b[i].s + .87f || (r->s >= FINISH && r->s > b[i].s)) && !(r->pack.mask & (1 << i))) {
      r->pack.mask |= 1 << i;
      r->pack.passes++;
      earn(r, OVERTAKE, 200);
    }
  }
  r->pack.lead = leader;
  r->rival = b[leader].s;
  r->rivalX = b[leader].x;
  r->rivalSpeed = b[leader].speed;
  r->blue = b[leader].pose;
  if (r->mode == KNOCKOUT && fabsf(r->x) <= 4.018f)
    cutField(r, a, b);
}
