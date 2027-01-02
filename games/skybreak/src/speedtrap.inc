// Two splits and a speed beam. Stations follow the same physical
// headwalls as the full Trail descent. Each pair of flags stands on
// the ground, either side of the line the rider must thread.
const Drop speedTraps[TRAPS] = {
    {"High Dive", 506, 160, {{542, -.46f, .72f}, {570, .76f, .61f}, {588, -.751f, .64f}}},
    {"Bell Tower", 743, 145, {{774, .84f, .6f}, {799, -.82f, .59f}, {821, .77f, .57f}}},
    {"Cascade", 1059, 145, {{1080, -.78f, .56f}, {1096, .83f, .515f}, {1131, -.98f, .5f}}},
};
void startTrap(Ride *r, int id) {
  reset(r, CROWNLINE, true);
  if (id < 1 || id > TRAPS)
    id = 1;
  r->s = speedTraps[id - 1].start;
  startTrail(r);
  r->trap.id = id;
  r->marker = 1 + (int)(r->s / 45);
  r->fastest = r->bike.speed = 20;
  r->speed = r->bike.speed / trailSlope(CROWNLINE, r->s).metres;
}
bool cleanTrap(const Ride *r) { return r->trap.id && r->trap.hits == TRAP_BEAMS && r->trap.exitSpeed > 0; }
static void crossBeam(Ride *r, float s, float x, float speed) {
  SpeedTrap *race = &r->trap;
  if (race->flash)
    --race->flash;
  if (r->phase != RACING || race->passed >= TRAP_BEAMS)
    return;
  const Drop *run = speedTraps + race->id - 1;
  Beam gate = run->beams[race->passed];
  if (r->s < gate.s || r->s <= s)
    return;
  // Sample both wheel position and rolling speed at the beam, even
  // when it falls between frames. Side slip never raises the reading.
  float u = fminf(1, fmaxf(0, (gate.s - s) / (r->s - s)));
  race->offset = x + u * (r->x - x) - gate.line;
  race->miss = fabsf(race->offset) - gate.radius;
  race->hits += race->miss <= 0;
  race->flash = TRAP_FEEDBACK;
  if (++race->passed < TRAP_BEAMS)
    return;
  race->exitSpeed = (int)lroundf(360 * (speed + u * (r->bike.speed - speed)));
  r->phase = cleanTrap(r) ? FIRST : SECOND;
}
// The race marshal closes this stretch of trail. Release the normal
// automatic speed check here. Gravity, the contact force at each crest,
// braking traction and aerodynamic drag still govern the whole ride.
static float trapDrive(const Ride *r, Gradient slope, bool pedal, bool brake, float rough) {
  float v = r->bike.speed;
  float push = pedal && !brake ? fminf(3.4f, 6.23f / fmaxf(1, v)) * (1 - ease(v, 13, 18)) : 0;
  if (pedal && !brake && v < 3.2f)
    push = fmaxf(push, (2.83f - 9.81f * slope.down) * (1 - ease(v, 1.2f, 3.2f)));
  float drag = (.0047f - .0027f * r->tuck + rough * .0052f) * v * v;
  float loss = (.21f + rough * .61f) * slope.forward + .26f * fabsf(r->slide);
  return push - loss - drag - (brake ? 13.45f : 0);
}
