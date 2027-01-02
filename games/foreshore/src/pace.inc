// The recorded board follows the original raw time. A penalty moves
// the split comparison, but never freezes or teleports the rider.
static float blend(float a, float b, float t) { return a + t * (b - a); }
static LineKey poseKey(const Race *a, const Race *b, float u) {
  float slide = blend(a->plant, b->plant, u);
  return (LineKey){
      .quarterTick = (uint16_t)roundf(4 * blend(a->ticks, b->ticks, u)),
      .rolling = (uint16_t)roundf(clamp(32 * blend(a->rolling, b->rolling, u), 0, 65535)),
      .x = (int8_t)roundf(31 * clamp(blend(a->x, b->x, u), -4.04f, 4.04f)),
      .lean = (int8_t)roundf(127 * clamp(blend(a->lean, b->lean, u), -1, 1)),
      .slide = (int8_t)roundf(127 * clamp(slide, -1, 1)),
      .tuck = (uint8_t)roundf(255 * clamp(blend(a->tuck, b->tuck, u), 0, 1)),
  };
}

void startLine(RunLine *line, const Race *start) {
  line->count = 1;
  line->ticks = line->missMask = 0;
  line->key[0] = poseKey(start, start, 0);
}
void recordLine(RunLine *line, const Race *before, const Race *after) {
  if (after->mode != SLALOM || before->phase != RIDING || after->s <= before->s)
    return;
  if (after->trial.missed > before->trial.missed && before->trial.gate < GATES)
    line->missMask |= 1u << before->trial.gate;
  while (line->count <= LINE_STEPS) {
    float at = (float)(line->count * FINISH) / LINE_STEPS;
    if (at > after->s)
      break;
    float u = clamp((at - before->s) / (after->s - before->s), 0, 1);
    line->key[line->count++] = poseKey(before, after, u);
  }
  if (after->phase == WON)
    line->ticks = after->ticks;
}

// A 1.6 m line segment lasts at least two simulation ticks. The
// shoulder posture fits in a nibble alongside each existing key,
// leaving all earlier record positions unchanged on upgrade.
void recordPosture(Posture *p, const RunLine *line, const Race *before, const Race *after) {
  if (line->count < 2 || line->count > LINE_STEPS + 1)
    return;
  int i = line->count - 1;
  float at = (float)(i * FINISH) / LINE_STEPS;
  if (at <= before->s || at > after->s)
    return;
  float t = (at - before->s) / (after->s - before->s);
  int brake = (int)roundf(3 * blend(before->airBrake, after->airBrake, t));
  int glance = (int)roundf(3 * blend(before->glance, after->glance, t));
  int shift = (i & 1) * 4;
  int mask = 15 << shift;
  p->samples[i / 2] = (p->samples[i / 2] & ~mask) | ((brake | (glance << 2)) << shift);
}
static int stanceAt(const Posture *p, int i) { return (p->samples[i / 2] >> ((i & 1) * 4)) & 15; }
void followPosture(const Posture *p, Ghost *rider) {
  float at = clamp(rider->s * (LINE_STEPS / (float)FINISH), 0, LINE_STEPS);
  int i = (int)at;
  if (i == LINE_STEPS)
    i--;
  int a = stanceAt(p, i), b = stanceAt(p, i + 1);
  rider->airBrake = blend(a & 3, b & 3, at - i) / 3;
  rider->glance = blend(a >> 2, b >> 2, at - i) / 3;
}
static int timeAdded(const RunLine *line, int count) {
  int ticks = 0;
  for (int i = 0; i < count; i++)
    if (line->missMask & (1u << i))
      ticks += MISSED_TICKS;
  return ticks;
}
bool validLine(const RunLine *line, int best) {
  if (best <= 0 || line->count != LINE_STEPS + 1 || line->key[0].quarterTick != 0)
    return false;
  if (line->ticks + timeAdded(line, GATES) != best)
    return false;
  int finish = 4 * line->ticks - line->key[LINE_STEPS].quarterTick;
  if (finish < 0 || finish > 4)
    return false;
  for (int i = 1; i <= LINE_STEPS; i++) {
    int elapsed = line->key[i].quarterTick - line->key[i - 1].quarterTick;
    if (elapsed < 10 || elapsed > 56 || line->key[i].rolling < line->key[i - 1].rolling)
      return false;
  }
  return true;
}

int lineDelta(const RunLine *line, const Race *run) {
  if (run->phase == WON)
    return run->trial.clock - line->ticks - timeAdded(line, GATES);
  float f = clamp(run->s * (LINE_STEPS / (float)FINISH), 0, LINE_STEPS);
  int i = f >= LINE_STEPS ? LINE_STEPS - 1 : (int)f;
  float q = blend(line->key[i].quarterTick, line->key[i + 1].quarterTick, f - i);
  return run->trial.clock - (int)roundf(q * .25f) - timeAdded(line, run->trial.gate);
}
Ghost followLine(const RunLine *line, int tick) {
  int low = 0, high = LINE_STEPS;
  while (high - low > 1) {
    int mid = (high + low) / 2;
    if (line->key[mid].quarterTick <= tick * 4)
      low = mid;
    else
      high = mid;
  }
  const LineKey *a = &line->key[low], *b = &line->key[high];
  float t = clamp((tick * 4 - a->quarterTick) / (float)(b->quarterTick - a->quarterTick), 0, 1);
  return (Ghost){.s = (low + t) * (FINISH / (float)LINE_STEPS),
                 .x = blend(a->x, b->x, t) / 31,
                 .lean = blend(a->lean, b->lean, t) / 127,
                 .slide = blend(a->slide, b->slide, t) / 127,
                 .tuck = blend(a->tuck, b->tuck, t) / 255,
                 .rolling = blend(a->rolling, b->rolling, t) / 32};
}
