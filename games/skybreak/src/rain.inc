// Ruts and low saddles hold water. On the steeper ground only a thin
// film stays behind. Use the lateral coordinate at the tyre, in metres.
Rut rainRut(float s) {
  float ribbon = .126f * sinf(.513f * s) + .074f * cosf(.931f * s);
  float depth = .11f + .68f * spurTurn(s, 516, 4.6f) + .81f * spurTurn(s, 524, 3.7f) +
                .59f * spurTurn(s, 535, 3.8f) + .77f * spurTurn(s, 601, 8.9f) + .89f * spurTurn(s, 620, 12) +
                .66f * spurTurn(s, 638, 6.1f) + .82f * spurTurn(s, 707, 7.7f);
  return (Rut){ribbon, depth};
}
float rainWater(float s, float x) {
  Rut rut = rainRut(s);
  float depth = rut.depth, ribbon = rut.center;
  float width = .17f + depth * .48f;
  return depth * (1 - ease(fabsf(x - ribbon), width * .34f, width));
}
// The same wind profile drives drag and the red rider's pose.
float rainTuck(float s) {
  return .88f - .28f * ease(s, 567, 598) * (1 - ease(s, 616, 648)) - .24f * ease(s, 690, 711);
}
void startRain(Ride *r) {
  reset(r, CROWNLINE, true);
  r->s = RAIN_START;
  startTrail(r);
  float pitch = trailSlope(CROWNLINE, r->s).metres;
  r->marker = 1 + (int)(r->s / 45);
  r->rival = r->s + 5.2f / pitch;
  r->fastest = r->bike.speed = 20.4f;
  r->speed = r->bike.speed / pitch;
  r->guide.speed = 20.4f;
  r->rivalSpeed = r->guide.speed / trailSlope(CROWNLINE, r->rival).metres;
  float lead = separation(r);
  float line = riderLine(r, r->rival, r->s);
  r->river = (RiverRun){.active = 1, .lead = -1, .rain = 1, .margin = -lead};
  r->duel = (Duel){.attempts = 1, .distance = lead, .gap = lead, .line = line};
}
// The tyre brings up a little grit with every wet metre. Following
// a wheel adds the fine droplets in its wake. Integrate at the physics
// tick so replay, pause and practice restore the same marks on the kit.
static void soakKit(Ride *r) {
  float load[2] = {r->guide.airTicks ? 0 : rainWater(r->rival, r->duel.line) * r->guide.speed,
                   r->bike.airTicks ? 0 : rainWater(r->s, r->x) * r->bike.speed};
  float inLine = 1 - ease(fabsf(r->x - r->duel.line), .23f, 1.42f);
  float spray = inLine * (1 - ease(fabsf(r->duel.gap), 1.36f, 7.3f));
  // A tyre has to be pushing water into the air to reach the glass.
  // Record the impact in the ride, not in a camera or display tick.
  if (r->tick % 7 == 0) {
    float wake = r->duel.gap > 0 ? load[0] * spray : 0;
    float self = r->frontLift < .11f ? load[1] * .34f : 0;
    float impact = ease(wake + self, 3.9f, 17.8f);
    if (impact > .045f) {
      float side = wake > self ? r->duel.line - r->x : -.16f * r->slide;
      r->river.spray[r->tick / 7 % BURSTS] = (Splash){r->tick, side, impact};
    }
  }
  for (int bike = 0; bike < 2; ++bike) {
    bool following = bike ? r->duel.gap > 0 : r->duel.gap < 0;
    float pickup = load[bike] + (following ? 1.47f * spray * load[1 - bike] : 0);
    r->river.clay[bike] += (1 - r->river.clay[bike]) * fminf(1, pickup / (60 * 44));
  }
}
static float rainDrive(const Ride *r, Gradient slope, bool pedal, bool brake, float rough) {
  float v = r->bike.speed;
  float wet = rainWater(r->s, r->x);
  float push = pedalDrive(v, slope.down, pedal, brake);
  float drag = (.0047f - .0027f * r->tuck + .0023f * rough + .0034f * wet) * v * v;
  float loss = (.26f + rough * .415f + .51f * wet) * slope.forward + .215f * fabsf(r->slide);
  return push - loss - drag - (brake ? 11.45f - wet * 3.6f : 0);
}
