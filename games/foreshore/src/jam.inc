// Corners are measured along Gull Point. Put the board across the
// road at the orange cut, then release between the two blue stripes.
// Longer turns give more room to work the edge. The two late pairs
// leave little time to switch from heel to toe and back again.
const Corner corners[CORNERS] = {
    {61, 72, 82, -1},   {147, 159, 169, 1},  {223, 233, 242, -1}, {294, 308, 318, 1},  {386, 400, 411, -1},
    {594, 611, 622, 1}, {683, 696, 705, -1}, {755, 768, 777, 1},  {830, 847, 857, -1}, {1051, 1065, 1075, 1}};

int jamMedal(int score) {
  return score >= JAM_GOLD ? GOLD : score >= JAM_SILVER ? SILVER : score >= JAM_BRONZE ? BRONZE : NO_MEDAL;
}
// Only a finished, consistent podium run can change any record.
// Check the ten marks as well as the sum so an interrupted attempt
// cannot replace even a single corner best.
bool jamValid(const Race *r) {
  const Jam *j = &r->jam;
  if (r->phase != WON || r->mode != SLIDE_JAM || !isfinite(r->s) || r->s < FINISH ||
      j->completed != CORNERS || jamMedal(r->points) == NO_MEDAL || r->ticks <= 0 || r->ticks > REPLAY_LIMIT)
    return false;
  int marks = 0, landed = 0, perfect = 0, chain = 0, longest = 0;
  for (int i = 0; i < CORNERS; i++) {
    int score = j->split[i], verdict = j->result[i];
    if (j->approach[i] < 0 || j->approach[i] >= r->ticks || (i && j->approach[i] <= j->approach[i - 1]) ||
        score < 0 || score > 1000 || verdict <= UNJUDGED || verdict > NO_CARVE ||
        (score > 0) != (verdict == PERFECT || verdict == CLEAN))
      return false;
    if (score) {
      const Release *hit = &j->exit[i];
      if (!isfinite(hit->offset) || fabsf(hit->offset) > .5f * (corners[i].end - corners[i].blue) ||
          hit->speed <= 0 || hit->speed > 123 || (verdict == PERFECT && !hit->tucked))
        return false;
      landed++;
      perfect += verdict == PERFECT;
      if (++chain > longest)
        longest = chain;
      marks += score;
    } else
      chain = 0;
  }
  return r->points == marks && r->exits == landed && j->chain == chain && j->longest == longest &&
         j->landed == landed && j->perfect == perfect;
}
int jamPractice(const Jam *j) {
  int first = 0;
  for (int i = 1; i < j->completed; i++)
    if (j->split[i] < j->split[first])
      first = i;
  return first;
}
// Four pressure bits share the tape's existing control byte.
// A digital slide still means full pressure. Hold the air brake with
// it to make the same stand-up check as a half pull of the trigger.
uint8_t jamKeys(uint8_t keys, float trigger) {
  if (keys & HAND_SLIDE)
    return keys | ((keys & AIR_BRAKE) ? 8 << 4 : 0);
  int pressure = (int)lroundf(15 * clamp(trigger, 0, 1));
  return pressure < 3 ? keys : keys | HAND_SLIDE | (pressure << 4);
}
static void jamPressure(Race *r, uint8_t keys) {
  Jam *j = &r->jam;
  int step = keys >> 4;
  bool sliding = keys & HAND_SLIDE;
  float target = sliding ? (step ? step / 15.f : 1) : 0;
  if (sliding && !r->wasSliding) {
    r->side = fabsf(r->steer) > .237f ? (r->steer > 0 ? 1 : -1) : (curve(r->s + 6) > 0 ? 1 : -1);
    j->entry = r->s;
    j->speed = r->speed;
    j->warning = 0;
    j->cut = fmaxf(0, r->steer * r->side);
    j->metres = j->supported = j->grounded = j->charge = 0;
  }
  if (sliding)
    j->cut = fmaxf(j->cut, r->steer * r->side);
  j->pressure = target;
  if (sliding)
    j->style = target >= .8f;
  r->slide += (target - r->slide) * (target ? .196f : .154f);
  // The board starts to drift before either puck touches. A short
  // stand-up slide leaves both hands free and carries more speed.
  float palm = .401f * easeIn(target / .49f) + .599f * easeIn((target - .56f) / .357f);
  r->plant += clamp(.183f * (palm * r->side - r->plant), -.078f, .078f);
  r->wasSliding = sliding;
  if (sliding)
    r->drift++;
  else
    r->drift = 0;
}
static void judgeCorner(Race *r, int verdict, int score) {
  Jam *j = &r->jam;
  int i = j->completed++;
  j->result[i] = verdict;
  j->split[i] = score;
  j->last = score;
  r->event = score ? SLIDE_BANKED : SLIDE_MISSED;
  r->notice = 75;
  if (score) {
    r->points += score;
    j->landed++;
    if (++j->chain > j->longest)
      j->longest = j->chain;
    j->banked += j->metres;
    j->perfect += verdict == PERFECT;
    r->exits++;
  } else {
    j->chain = 0;
  }
}
static void rateSlide(Race *r, float from, bool released, bool tuck) {
  Jam *j = &r->jam;
  int i = j->completed;
  if (i == CORNERS)
    return;
  const Corner *c = &corners[i];
  // Save a section of the actual approach, even after a very slow
  // corner. This tick goes straight into the practice countdown.
  if (from < c->start)
    j->approach[i] = r->ticks > 118 ? r->ticks - 118 : 0;
  if (r->s < c->start)
    return;
  if (r->penalty > .586f)
    j->warning = LOST_EDGE;
  if (r->wasSliding) {
    float distance = fmaxf(0, fminf(c->end, r->s) - fmaxf(c->start, from));
    if (r->side == c->side) {
      float pressure = easeIn((r->slide - .146f) / .355f);
      float hold = easeIn((r->steer * c->side + .547f) / .756f);
      j->metres += distance * pressure;
      // A trigger passes through half pressure on its way back up.
      // Judge the slide over the painted road, not on that last tick.
      j->grounded += distance * pressure * easeIn((fabsf(r->plant) - .755f) / .083f);
      j->supported += distance * pressure * hold;
      j->charge = clamp(j->metres / (c->blue - c->start), 0, 1);
    }
  }
  if (from > c->end || (!released && r->s > c->end)) {
    judgeCorner(r, r->wasSliding || released ? HELD_ON : NO_SLIDE, 0);
    return;
  }
  if (!released || from < c->start)
    return;
  if (j->warning) {
    judgeCorner(r, j->warning, 0);
    return;
  }
  if (r->side != c->side) {
    judgeCorner(r, WRONG_SIDE, 0);
    return;
  }
  if (j->cut < .189f) {
    judgeCorner(r, NO_CARVE, 0);
    return;
  }
  if (j->entry < c->start - 12) {
    judgeCorner(r, SET_EARLY, 0);
    return;
  }
  if (from < c->blue || j->metres < 3.12f) {
    judgeCorner(r, TOO_SHORT, 0);
    return;
  }
  // Commit once, at the instant of release. Distance rewards a long
  // slide under control. Release accuracy, speed, and a clean return to
  // the tuck separate two riders who started at the same place.
  float timing = 1 - fabsf(2 * from - c->blue - c->end) / (c->end - c->blue);
  float carry = clamp(j->supported / (c->blue - c->start), 0, 1);
  float pace = easeIn((j->speed - 11) / 15);
  int score = (int)lroundf(250 * j->charge + 250 * carry + 250 * timing + 150 * pace + (tuck ? 100 : 0));
  bool perfect = timing >= .664f && j->charge > .842f && carry > .616f && tuck;
  if (tuck)
    j->pump = fminf(3.415f, (.55f + .337f * timing) * fmaxf(0, j->speed - r->speed));
  // Keep the release error in road metres. The player can carry a
  // concrete correction from the result straight into a corner drill.
  j->exit[i] = (Release){from - .5f * (c->blue + c->end), (int)lroundf(j->speed * 3.6f),
                         j->grounded > .33f * j->metres, tuck};
  judgeCorner(r, perfect ? PERFECT : CLEAN, score);
}
// The live title demonstration uses the same pressure and release
// windows as a recorded ride. Alternate both ways of sliding.
static void showJam(Race *r, Recording *tape) {
  int i = r->jam.completed;
  const Corner *c = &corners[i < CORNERS ? i : CORNERS - 1];
  float gap = c->start - r->s;
  float arch = easeIn((31 - gap) / 24) * easeIn((c->end + 7 - r->s) / 14);
  float bend = curve(r->s + .082f * r->speed) * r->speed * r->speed;
  float target = .63f * tanhf(48 * curve(r->s + 9)) + c->side * arch * .407f;
  float turn = (.49f * bend + 6.63f * (target - r->x) - 1.933f * r->vx) / 10.64f;
  bool slide = i < CORNERS && gap < 2.35f && r->s < (c->blue + c->end) * .5f;
  if (gap < 9 && gap > -4)
    turn = c->side * .572f;
  uint8_t keys = jamKeys(HOLD_TUCK, slide ? (i % 3 == 1 ? .53f : 1) : 0);
  if (tape)
    recordRide(tape, r, clamp(turn, -1, 1), keys);
  else
    rideKeys(r, clamp(turn, -1, 1), keys);
}
