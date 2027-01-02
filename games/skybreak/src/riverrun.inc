// No pace correction or catch-up in the River Run. Red rolls out
// from the same mark every time. The gap is the arc on the road.
void startRiverRun(Ride *r) {
  reset(r, CROWNLINE, true);
  startTrail(r);
  float lead = separation(r);
  float line = riderLine(r, r->rival, r->s);
  r->river = (RiverRun){.active = 1, .lead = -1, .margin = -lead};
  r->duel = (Duel){.attempts = 1, .distance = lead, .gap = lead, .line = line};
}
// High Wire trades the opening draft for a rolling start. Red has the
// faster wheel. The undulating section rewards well-timed landings.
void startHighWire(Ride *r) {
  reset(r, CROWNLINE, true);
  r->s = WIRE_START;
  startTrail(r);
  float pitch = trailSlope(CROWNLINE, r->s).metres;
  r->marker = 1 + (int)(r->s / 45);
  r->rival = r->s - 3 / pitch;
  r->fastest = r->bike.speed = 18;
  r->speed = r->bike.speed / pitch;
  r->guide.speed = 19.2f;
  r->rivalSpeed = r->guide.speed / trailSlope(CROWNLINE, r->rival).metres;
  float lead = -separation(r);
  float line = riderLine(r, r->rival, r->s);
  r->river = (RiverRun){.active = 1, .lead = 1, .wire = 1, .margin = lead};
  r->duel = (Duel){.attempts = 1, .distance = lead, .gap = -lead, .line = line};
}
// Open Ridge crosses two steep headwalls. Height and length of the
// chosen line matter here. A rider can cut inside a bend, bank high
// on entry and dive back out of it or tuck for the steepest drop.
static void startMeadow(Ride *r, bool upper) {
  reset(r, CROWNLINE, true);
  r->s = upper ? 0 : RIDGE_START;
  startTrail(r);
  r->river = (RiverRun){.active = 1, .open = upper ? UPPER_RIDGE : LOWER_RIDGE, .lead = -1};
  float scale = trailSlope(CROWNLINE, r->s).metres;
  r->marker = 1 + (int)(r->s / 45);
  r->rival = r->s + (upper ? 6.5f : 4.8f) / scale;
  r->fastest = r->bike.speed = upper ? 9.3f : 17.8f;
  r->speed = r->bike.speed / scale;
  r->guide.speed = r->bike.speed;
  float lead = separation(r);
  float line = guideTrack(r, r->rival);
  r->rivalSpeed = r->guide.speed / lineSlope(CROWNLINE, r->rival, line).metres;
  r->river.margin = -lead;
  r->duel = (Duel){.attempts = 1, .distance = lead, .gap = lead, .line = line};
}
void startRidge(Ride *r) { startMeadow(r, false); }
void startBowl(Ride *r) { startMeadow(r, true); }
const float enduroLine[ENDURO_CHECKS] = {WIRE_FINISH, RAIN_FINISH, RIDGE_FINISH};
void startEnduro(Ride *r) {
  startMeadow(r, true);
  r->river.open = WHOLE_RIDGE;
}
// The lower leg begins on the move. Convert the signed margin at the top
// to a physical stagger on this hill. It can cross several changes in
// gradient, so solve for the distance measured by the finish camera.
void startPursuit(Ride *r, int carryCm) {
  startRidge(r);
  r->river.pursuit = 1;
  float gap = -.01f * fmaxf(-PURSUIT_CM, fminf(PURSUIT_CM, carryCm));
  float lo = r->s - 8, hi = r->s + 8;
  for (int i = 0; i < 18; ++i) {
    r->rival = .5f * (lo + hi);
    float delta = separation(r) - gap;
    if (fabsf(delta) < .0002f)
      break;
    if (delta < 0)
      lo = r->rival;
    else
      hi = r->rival;
  }
  float line = guideTrack(r, r->rival);
  // Leave a handlebar's width between riders on a close restart.
  float side = copysignf(1, line);
  float space = 1.27f * (1 - ease(fabsf(gap), 3.38f, 5.61f));
  line = side * fmaxf(fabsf(line), space);
  r->rivalSpeed = r->guide.speed / lineSlope(CROWNLINE, r->rival, line).metres;
  r->river.margin = -separation(r);
  r->river.lead = carryCm < 0 ? -1 : 1;
  r->duel = (Duel){.attempts = 1, .distance = fabsf(gap), .gap = gap, .side = side, .line = line};
}
static float ridgeDrive(const Ride *r, Gradient g, bool pedal, bool brake) {
  float v = r->bike.speed;
  float push = pedalDrive(v, g.down, pedal, brake);
  float rolling = g.forward * (.29f + .19f * ease(fabsf(r->x), .42f, 1.74f));
  float drag = v * v * (.0057f - .0026f * r->tuck);
  float scrub = .024f * r->slide * r->slide + .14f * fabsf(r->drift) * v;
  float braking = brake ? 13.f - 6.7f * fabsf(r->drift) * (1 - ease(r->driftTicks, 54, 103)) : 0;
  return push - rolling - drag - scrub - braking;
}
static void finishRiver(Ride *r, float prior, float priorRed) {
  if (r->phase != RACING)
    return;
  RiverRun *event = &r->river;
  // Interpolate the first crossing inside this simulation step. The
  // other rider is measured at that same instant, even on a dead heat.
  if (wholeRidge(r)) {
    // Compare both riders at a fixed gate. These stamps live in the
    // rewind snapshots, so looking back never awards a second split.
    for (int i = 0; i < ENDURO_CHECKS; ++i) {
      float post = enduroLine[i];
      if (prior < post && r->s >= post) {
        event->split[i] = r->tick;
        event->sector = i + 1;
      }
      if (priorRed < post && r->rival >= post)
        event->redSplit[i] = r->tick;
    }
  }
  float line = raceLine(r);
  bool home = r->s >= line;
  bool away = r->rival >= line;
  if (home || away) {
    float bike = home ? (line - prior) / (r->s - prior) : 2;
    float red = away ? (line - priorRed) / (r->rival - priorRed) : 2;
    float fraction = fminf(bike, red);
    r->phase = bike <= red ? FIRST : SECOND;
    r->s = bike <= red ? line : prior + (r->s - prior) * fraction;
    r->rival = red <= bike ? line : priorRed + (r->rival - priorRed) * fraction;
    event->time = (int)roundf((r->tick - 1 + fraction) * (1000.f / 60));
  }
  event->margin = -separation(r);
  r->duel.gap = -event->margin;
  r->duel.ahead = event->margin >= 0 ? r->duel.ahead + 1 : 0;
  if (event->lead * event->margin < 0) {
    event->lead = -event->lead;
    event->passes++;
  }
}
