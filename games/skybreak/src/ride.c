#include "ride.h"
#include <math.h>
// The original three tables occupy the first 18 save words. Extra
// routes append all their records together, keeping prior saves valid.
int recordIndex(int route, int mode) {
  return route < CROWNLINE ? 6 * mode + route : 18 + (route - CROWNLINE) * MODES + mode;
}
int length(int route) {
  static const int distance[ROUTES] = {1080, 1800, 2700, 1350, 1620, 2160, 1440};
  return distance[route];
}
// The long turn around the river valley sets the direction of the
// cliff walls. The singletrack cuts back and forth across its crest.
float crownAxis(float s) { return 3.84f * s / 1440; }
float path(int route, float s) {
  if (route == CROWNLINE)
    return -3.04f * cosf(.089f * s + .17f) + 1.12f * sinf(.157f * s - .73f) + 4.13f * sinf(.028f * s - 1.5f);
  if (route == TIDEFALL)
    return 13 * sinf(.022f * s) + 2.7f * sinf(.069f * s) + .52f * cosf(.131f * s);
  if (route == CATHEDRAL)
    return 3.1f * cosf(.075f * s) + 1.19f * sinf(.117f * s) + .45f * sinf(.161f * s);
  if (route == ICEFALL)
    return 7 * sinf(.037f * s) - 1.38f * sinf(.082f * s) + .31f * cosf(.176f * s);
  float t = s * (1 + .13f * route) + route * 89;
  return 5 * sinf(t * .037f) + 1.65f * sinf(t * .083f) + .59f * sinf(t * .164f);
}
// A compact change of heading with a level tangent at both ends.
// Open a grassy hollow between two spurs before the first crest.
static float spurTurn(float s, float centre, float span) {
  float t = (s - centre) / span;
  float f = fmaxf(0, 1 - t * t);
  return f * f;
}
// Blend long traverses with tighter bends. The varying phase keeps the
// reversals out of sync with the regular downhill gate spacing.
float courseHeading(int route, float s) {
  float q = s + 57 * route;
  float tangent = (path(route, s + 3) - path(route, s - 3)) / 6;
  if (route == CROWNLINE) {
    float direction = crownAxis(s) + 1.19f * tangent + .124f * sinf(.051f * s - 2.4f);
    float bowl = .226f * spurTurn(s, 10, 10) - .339f * spurTurn(s, 26, 11) + .147f * spurTurn(s, 40, 10);
    return direction + bowl;
  }
  float sweep = .55f * sinf(.081f * q + .81f * sinf(.039f * q) + 2.37f);
  return 1.22f * atanf(1.86f * tangent + sweep + .33f * sinf(.031f * q - 1.1f));
}
static float ease(float s, float a, float b) {
  float t = fmaxf(0, fminf(1, (s - a) / (b - a)));
  return t * t * (3 - 2 * t);
}
static float profile(int route, float s) {
  if (route == CROWNLINE) {
    // A crown, a long picnic meadow, two headwalls and a rolling
    // descent towards the water. Smooth joins preserve suspension speed.
    return -.0875f * s - 32 * ease(s, 0, 31) - 98 * ease(s, 48, 105) - 24 * ease(s, 263, 326) +
           18 * ease(s, 349, 445) - 228 * ease(s, 523, 605) - 117 * ease(s, 645, 714) -
           192 * ease(s, 759, 847) - 142 * ease(s, 932, 1045) - 143 * ease(s, 1070, 1136) -
           91 * ease(s, 1161, 1276) - 85 * ease(s, 1302, 1415);
  }
  // Integrate long pitches with different wavelengths and a rounded summit.
  // Subtract the linear endpoint error to anchor the finish exactly.
  const float drop[] = {2700, 5400, 10800, 3600, 5940, 9900};
  float end = length(route), grade = drop[route] / end;
  float f = .045f + .003f * route, h = .113f - .005f * route;
  if (route == TIDEFALL) {
    f = .027f;
    h = .091f;
  }
  if (route == CATHEDRAL) {
    f = .074f;
    h = .144f;
  }
  if (route == ICEFALL) {
    f = .032f;
    h = .097f;
  }
  float waves = .47f * sinf(f * s) / f + .27f * sinf(h * s) / h + .22f * sinf(.018f * s) / .018f;
  float tail = .47f * sinf(f * end) / f + .27f * sinf(h * end) / h + .22f * sinf(.018f * end) / .018f;
  return grade * (waves - s * (1 + tail / end));
}
// Horizontal spacing follows the underlying grade. A local rise must
// never reverse travel or squeeze the inside of a switchback.
float courseRun(int route, float s) {
  if (route == CROWNLINE)
    return 1.86f * s - .53f * profile(route, s);
  return s - (route == CLOUDSPIRE ? .91f : .42f) * profile(route, s);
}
// Match the speedometer and wind to the same sustained descent as
// advance(). Local rollers trade altitude for run without changing pace.
float paceScale(int route, float s) {
  float grade = .5f * (profile(route, s - 1) - profile(route, s + 1));
  return hypotf(route == CROWNLINE ? 1.86f + .53f * grade : 1, grade);
}
#include "ridges.inc"
float elevation(int route, float s) {
  float y = profile(route, s);
  if (route == CROWNLINE) {
    // Roll across two changing gradients into the first takeoff.
    // This leaves the gate stations, timing and cut lips fixed.
    float lip = -2.9f * ease(s, 7, 29) + 3.4f * ease(s, 29, 38) + 5.83f * ease(s, 36, 45) -
                5.1f * ease(s, 46, 61) - 2.03f * ease(s, 45, 54) + .8f * ease(s, 54, 73);
    float roll =
        4.9f * sinf(.064f * s + .45f * sinf(.017f * s)) + 1.66f * sinf(.154f * s) + .93f * cosf(.237f * s);
    float hollow = .74f * spurTurn(s, 7, 6.5f) - 1.86f * spurTurn(s, 23, 12) + .48f * spurTurn(s, 33, 5);
    float shoulders = -6 * ease(s, 178, 216) + 6 * ease(s, 260, 320) - 17 * ease(s, 360, 416) -
                      9 * ease(s, 455, 495) + 14 * ease(s, 501, 556) + 12 * ease(s, 583, 615);
    return y + lip + hollow + shoulders + crownShelves(s) +
           roll * ease(s, 53, 78) * (1 - ease(s, 1370, 1440));
  }
  if (route == VERTIGO && s >= 0 && s < 150) {
    // The hanging valley drops into a grass bowl. Carry speed up a
    // rounded counter-slope before the first exposed landing.
    static const float knots[][3] = {
        {0, 0, -.23f},    {12, -13, -1.8f},  {26, -42, -1.45f},  {33, -48, 0},        {44, -39, .35f},
        {51, -46, -2.4f}, {74, -136, -4.9f}, {105, -298, -3.6f}, {122, -346, -3.15f}, {150, -537.2f, -5.4f}};
    int i = 0;
    while (s > knots[i + 1][0])
      ++i;
    const float *a = knots[i], *b = knots[i + 1];
    float h = b[0] - a[0], u = (s - a[0]) / h, v = 1 - u;
    float section =
        (1 + 2 * u) * v * v * a[1] + u * v * v * h * a[2] + u * u * (1 + 2 * v) * b[1] - u * u * v * h * b[2];
    return section + ease(s, 130, 150) * (y - section);
  }
  if (route != CLOUDSPIRE)
    return y;
  // Dive into a grassy cirque, climb its far rim and fall away
  // beyond the lip. Blend back into the original grade before gate two.
  if (s > 6 && s < 78)
    y += -14 * ease(s, 6, 32) + 33 * ease(s, 32, 47) - 19 * ease(s, 47, 78);
  return y;
}
// Half-span in forward coordinates, aligned to the half-metre mesh rows.
float gap(int route, int index) {
  if (index < 1 || 45 * index >= length(route))
    return 0;
  static const unsigned char sectors[ROUTES][31] = {
      {1, 4, 6, 9, 13, 14, 18, 22},
      {1, 3, 6, 7, 10, 13, 15, 16, 18, 21, 25, 28, 29, 33, 35, 38},
      {1,  3,  4,  6,  8,  11, 12, 15, 17, 18, 19, 22, 24, 26, 27,
       31, 32, 34, 35, 38, 41, 42, 45, 47, 48, 51, 53, 54, 56, 59},
      {1, 3, 7, 9, 10, 15, 18, 21, 24, 26, 29},
      {1, 2, 5, 8, 9, 12, 14, 16, 17, 21, 23, 25, 26, 30, 31, 34},
      {1, 4, 5, 6, 8, 10, 11, 15, 17, 20, 21, 23, 25, 26, 29, 31, 34, 35, 36, 39, 41, 43, 44, 46, 47},
      {1, 4, 5, 7, 10, 12, 13, 17, 19, 22, 25, 26, 30, 31}};
  for (int j = 0; sectors[route][j]; j++) {
    if (sectors[route][j] == index)
      return 2 + .5f * ((index - 1 + 3 * j) % (route % 3 + 2));
  }
  return 0;
}
static const float missedGateSpeed = .86f;
// Budget for the 14% penalty at a missed gate and allow two frames of
// margin before the fork touches down on frame 42.
float jumpWindow(float speed, float half) { return speed * (40.f / 60) - half * (1 + 1 / missedGateSpeed); }
bool jumpOverGap(const Ride *r) {
  // A late takeoff at full speed can carry the rider well beyond the
  // flags. Keep the pump cue visible until the tyres actually touch.
  int crossing = (int)floorf(r->takeoff / 45) + 1;
  float cut = gap(r->route, crossing);
  float approach = 45 * crossing - r->takeoff;
  return cut > 0 && approach >= cut && approach < 22.5f;
}
// Signed distance from the middle of a jump, normalized to the
// airborne interval. Non-jump gates have no approach or landing phase.
float rivalAir(int route, float s) {
  int sector = (int)(s / 45 + .5f);
  return gap(route, sector) ? (s - 45 * sector) / 5.5f : 4;
}
bool voidAt(int route, float s) {
  int index = (int)floorf(s / 45 + .5f);
  return fabsf(s - 45 * index) < gap(route, index);
}
int bankSide(int route) { return route == NARROWS || route == ICEFALL ? -1 : 1; }
// Cross section shared by the tyres and the mesh. Offset is positive uphill.
float bankRise(float s, float offset) {
  float d = fmaxf(0, offset - .9f);
  return d * d * (.34f + .034f * sinf(.24f * s) + .026f * cosf(.47f * s));
}
float edge(int route, float s) {
  int end = length(route);
  route %= 3;
  float full = 2.79f - .12f * route + .29f * cosf(s * .143f) + .22f * sinf(s * .38f);
  int sector = (int)(s / 45);
  if (sector < 1 || sector * 45 >= end || (sector * 7 + route) % 11 < 3 - route)
    return full;
  float center = 45 * sector + 22 + 1.4f * sinf(2.67f * sector);
  float span = 4 + 1.5f * cosf(1.72f * sector + route);
  float u = fminf(1, fmaxf(0, (fabsf(s - center) - span) / 5));
  float blade = .97f - .14f * route + .11f * sinf(.49f * s);
  return blade + (full - blade) * u * u * (3 - 2 * u);
}
// Six optional lines around the outside of Crownline. Each has a
// narrower scoring gate and a different approach. These do not overlap
// takeoffs or landings. Negative offsets face the river.
float outsideGate(int route, int i) {
  if (route != CROWNLINE)
    return 0;
  switch (i) {
  case 3:
    return -3.64f;
  case 6:
    return -4.19f;
  case 9:
    return -3.45f;
  case 15:
    return -3.97f;
  case 21:
    return -3.54f;
  case 28:
    return -4.34f;
  default:
    return 0;
  }
}
float outsideLine(int route, float s) {
  if (route != CROWNLINE)
    return 0;
  int i = floorf(s / 45);
  if (!outsideGate(route, i))
    ++i;
  float aim = outsideGate(route, i);
  if (!aim)
    return 0;
  float u = s - 45 * i;
  if (u < -37 || u > 37)
    return 0;
  float shape = ease(u, -37, -3) * (1 - ease(u, 3, 37));
  return shape * (aim + .34f * sinf(.22f * u) * sinf(i * 1.7f + .09f * u));
}
float downhillEdge(int route, float s) {
  float primary = edge(route, s);
  if (route != CROWNLINE)
    return primary;
  // A sliver of exposed chalk runs between the first crest and
  // the notch. Use the same edge for the tyres and the hillside.
  float spur = ease(s, 46, 52) * ease(70 - s, 0, 8);
  float notch = 1.01f + .122f * sinf(.77f * s) + .083f * cosf(.41f * s);
  primary += spur * (fminf(primary, notch) - primary);
  float d = -outsideLine(route, s);
  float width = 1.24f + .19f * sinf(.32f * s) + .11f * cosf(.69f * s);
  float past = s - floorf(s / 45) * 45;
  if (outsideGate(route, (int)floorf(s / 45)))
    width += .95f * ease(past, 2, 15);
  if (s > 1260 && s < 1297) {
    // The sixth exit bends away from the bike. Carry a shoulder
    // through the turn while the camber brings the two lines together.
    width += 1.4f * ease(past, 10, 24);
  }
  return primary + ease(d, .04f, 1.04f) * (fmaxf(primary, d + width) - primary);
}
float gate(int route, int i) {
  return (sinf(5.1f * i + route * 2) + .2f * cosf(i * 2.73f)) * (.85f + .32f * (route % 3));
}
float gateTolerance(void) { return .38f; }
#include "split.inc"
void reset(Ride *r, int route, bool racing) {
  *r = (Ride){.route = route, .phase = racing ? RACING : SELECT, .rival = 6.5f, .speed = 8, .marker = 1};
}
// Mark the first stable stretch after each landing. Keep the previous
// approach if the rider is still in trouble or too close to the next jump.
void saveCheckpoint(Ride *saved, const Ride *r) {
  float beyond = r->s - 45 * (r->marker - 1);
  if (r->phase != RACING || saved->marker == r->marker || r->height || r->frontLift ||
      r->bankHeight > .1f || fabsf(r->slide) > 2)
    return;
  float ahead = r->x + .3f * r->slide;
  if (r->four.active) {
    // Riders are often several metres off the centre of the meadow
    // when passing. Leave room on both sides for the first correction.
    if (beyond < 7 || beyond > 31 || r->bike.speed < 5 || r->duel.blocked ||
        fabsf(ahead) > raceRim(r->s, ahead < 0 ? -1 : 1) - 1.78f)
      return;
  } else if (beyond < 10 || beyond > 20 || fabsf(r->x) > .8f ||
             fabsf(ahead) > edge(r->route, r->s) - .45f)
    return;
  // A bend can throw a centred bike straight over the edge. Test
  // the actual line before offering it as a place to resume.
  Ride coast = *r;
  for (int i = 0; i < 24; i++) {
    advance(&coast, 0, true, false, false);
    if (coast.phase != RACING || coast.bankHeight > .24f ||
        (r->four.active && coast.x + dropRim(&coast, coast.s) < 1.31f))
      return;
  }
  *saved = *r;
  saved->practice = 1;
}
// Pull back on the descent. A fresh input is needed for every landing.
void pump(Ride *r) {
  if (r->phase == RACING && r->height > 0 && r->lift < 0 && !r->hands.reach)
    r->pumpReady = 1;
}
// Interpolate one revolution with a faster tuck through inversion.
// Derive rotation from simulation ticks so an orbit or a dropped frame
// cannot change either the catch window or the final wheel position.
float flipTurn(int elapsed, int span) {
  if (elapsed <= 0 || span <= 0)
    return 0;
  if (elapsed >= span)
    return 1;
  float t = elapsed / (float)span;
  return t - .065f * sinf(6.2831853f * t);
}
// Unfold after the rider can see the landing. Leave a short interval
// for the suspension to extend before the tyres meet the ground.
int openFlip(const Ride *r) {
  int percent = r->turns == 3 ? 69 : r->turns == 2 ? 58 : 40;
  return (r->flip * percent + 99) / 100;
}
int closeFlip(const Ride *r) {
  int percent = r->turns == 3 ? 82 : r->turns == 2 ? 85 : 90;
  return (r->flip * percent) / 100;
}
int releaseWindow(const Ride *r) {
  int age = r->tick - r->flipStart;
  return age < openFlip(r) ? -1 : age > closeFlip(r) ? -2 : 1;
}
// Commit to a faster spin before the first inversion. Leave enough
// time to spot the landing. A long hold is always a single rotation.
bool tuckAvailable(const Ride *r) {
  if (!r->trail || r->phase != RACING || !r->flip || r->spot || !r->bike.airTicks || r->turns >= 3)
    return false;
  int age = r->tick - r->flipStart;
  if (r->turns == 2)
    return r->flip >= 157 && age >= r->second + 7 && age * 3 <= r->flip && r->flip - age >= 111;
  return r->turns == 1 && r->flip >= 93 && age >= 0 && age * 4 <= r->flip && r->flip - age >= 76;
}
// Integral of a trapezoidal angular speed profile. Draw the frame
// under the rider over the first fifth, then extend for landing.
// The extra turn starts and finishes with zero angular velocity.
static float extraTurn(int age, int start, int span) {
  if (age <= start)
    return 0;
  if (age >= span)
    return 1;
  float t = (age - start) / (float)(span - start);
  const float in = .20f, out = .28f, speed = 1.f / (1 - .5f * (in + out));
  if (t < in)
    return .5f * speed * t * t / in;
  if (t > 1 - out)
    return 1 - .5f * speed * (1 - t) * (1 - t) / out;
  return speed * (t - .5f * in);
}
float riderTurn(const Ride *r) {
  const int age = r->tick - r->flipStart;
  float angle = flipTurn(age, r->flip);
  if (r->flip && r->turns >= 2)
    angle += extraTurn(age, r->second, r->flip);
  if (r->flip && r->turns == 3)
    angle += extraTurn(age, r->third, r->flip);
  return angle;
}
static void score(Ride *r, int move, int value) {
  if (!r->freeride)
    return;
  if (r->combo < 5)
    r->combo++;
  r->lastMove = move;
  r->award = value * r->combo;
  r->points += r->award;
  r->showAward = 62;
  r->expires = 240;
}
// Pull the front axle up around the rear hub. Feathering the input
// sustains a manual. Releasing it sets the front tyre down progressively.
static void balanceBike(Ride *r, bool air, bool braking) {
  if (r->setDown)
    r->setDown--;
  if (r->overBalance && !r->pulling && !r->frontLift)
    r->overBalance = 0;
  bool pull = r->pulling && !r->overBalance && !air && !braking && r->speed > 5;
  if (air || braking || r->bankHeight > .4f) {
    r->manualTicks = 0;
    r->manualDistance = 0;
    if (r->frontLift)
      r->overBalance = 1;
    pull = false;
  }
  float previous = r->frontLift;
  r->frontLift = fmaxf(0, previous + (pull ? .024f - .017f * previous : air ? -.065f : -.044f));
  if (r->frontLift >= 1) {
    r->frontLift = 1;
    r->overBalance = 1;
    r->speed *= .84f;
  }
  if (r->frontLift >= .42f && !r->overBalance) {
    r->manualTicks++;
    r->manualDistance += r->speed / 60;
  }
  if (previous > 0 && !r->frontLift) {
    if (!air)
      r->forkVelocity += r->overBalance ? 1.65f : .72f;
    if (!r->overBalance && r->manualTicks >= 22 && r->manualSector != r->marker && fabsf(r->x) < 1 &&
        fabsf(r->slide) < 3.6f) {
      r->manualSector = r->marker;
      r->manuals++;
      r->setDown = 46;
      r->speed = fminf(31, r->speed + 2.4f);
      score(r, MANUAL, 150 + 5 * (int)fminf(50, r->manualDistance));
    }
    r->manualTicks = 0;
    r->manualDistance = 0;
  }
}
// Lock the rear tyre under steering load. The bike stays sideways
// briefly after release, giving the rider time to steer into the slide.
static void rearBrake(Ride *r, float steer, bool brake, bool air) {
  if (r->driftBoost)
    --r->driftBoost;
  bool loaded = !air && !r->sideways && !r->frontLift && r->speed >= 7 && r->bankHeight < .45f;
  if (!loaded) {
    r->driftTicks = r->driftCatch = 0;
    r->drift = air ? 0 : .69f * r->drift;
    return;
  }
  if (brake && fabsf(steer) > .45f) {
    if (r->drift * steer < 0)
      r->driftTicks = 0;
    r->drift += .15f * (steer - r->drift);
    r->driftCatch = ++r->driftTicks >= 11 && fabsf(r->drift) > .62f ? 13 : 0;
    return;
  }
  if (!brake && r->driftCatch && steer * r->drift < -.17f) {
    if (r->driftSector != r->marker && fabsf(r->x) < 1.17f) {
      r->driftSector = r->marker;
      r->drifts++;
      r->driftBoost = 42;
      r->speed = fminf(30, r->speed + 4.5f);
      score(r, DRIFT, 225 + 5 * (r->driftTicks > 30 ? 30 : r->driftTicks));
    }
    r->slide *= .47f;
    r->driftCatch = 0;
  }
  if (r->driftCatch)
    --r->driftCatch;
  else
    r->driftTicks = 0;
  r->drift *= r->driftCatch ? .91f : .72f;
  if (fabsf(r->drift) < .005f)
    r->drift = 0;
}
#include "cup.inc"
#include "meadow.inc"
static float guideTrack(const Ride *r, float t) {
  if (r->river.open) {
    float line = (r->river.pursuit ? .52f : .67f) * ridgeApex(t + (inBowl(r, t) ? 1.9f : 2.5f));
    if (wholeRidge(r))
      line *= .32f + .68f * ridgeMeadow(t);
    return line;
  }
  float corner = courseHeading(r->route, t + 2) - courseHeading(r->route, t - 2);
  float inside = .33f * tanhf(corner * 3) + .077f * sinf(t * .74f) + .043f * cosf(.241f * t);
  if (r->route == CROWNLINE)
    inside -= .51f * spurTurn(t, 55, 8);
  return inside;
}
float riderLine(const Ride *r, float t, float s) {
  if (r->trail)
    return r->duel.attempts ? r->duel.line : guideTrack(r, t);
  if (r->cup)
    return r->pack[0].x;
  if (r->flow) {
    // The lead rider demonstrates the scoring line through each pair
    // of flags and returns to the tread before the next narrow ridge.
    int sector = (int)(t / 45 + .5f);
    if (sector < 1 || sector * 45 >= length(r->route))
      return 0;
    float arc = 1 - ease(fabsf(t - 45 * sector), 2, 15);
    float limit = edge(r->route, t) - .18f;
    return fminf(limit, fmaxf(-limit, arc * gate(r->route, sector)));
  }
  float close = fmaxf(0, 1 - fabsf(t - s) / 5);
  float base = .45f * sinf(t * .21f);
  if (r->passSide) {
    float room = 1 - ease(fabsf(t - s), 1.3f, 5);
    float limit = edge(r->route, t) - .18f;
    float lane = r->passSide * fminf(limit, 1.04f);
    return base + room * (lane - base);
  }
  if (r->route != CLOUDSPIRE || t < 50)
    return base + 1.18f * close;
  // Give the pass room on the outside of the second takeoff. Return
  // to the tread before the next pinch and stay inside the rocky lip.
  float blend = fminf(1, (t - 50) / 7);
  float lane = 1.18f - 2.52f * fminf(1, fmaxf(0, (t - 149) / 14));
  float line = base + (1.18f + blend * (lane - 1.18f)) * close;
  float limit = edge(CLOUDSPIRE, t) - .15f;
  return fminf(limit, fmaxf(-limit, line));
}
// Ride in the wake of the opposing rider. The pocket widens and
// weakens with distance. Keep some momentum when pulling out to pass.
static void tuckBike(Ride *r, bool air, bool brake) {
  if (r->passNotice)
    r->passNotice--;
  float gap = r->rival - r->s;
  // Choose one side before overlap and keep it until the two bikes
  // have separated. A moving target here would swap lanes mid-pass.
  if (fabsf(gap) >= 5)
    r->passSide = 0;
  else if (!r->cup && !r->passSide && gap > 4.25f && r->draft > .08f)
    r->passSide = (r->x + .18f * r->slide > 0) ? -1 : 1;
  bool low = r->crouch && !brake && !air && !r->frontLift && !r->sideways && r->bankHeight < .3f;
  r->tuck += ((low ? 1.f : 0) - r->tuck) * (low ? .082f : .18f);
  if (!low && r->tuck < .001f)
    r->tuck = 0;
  float wake = 0;
  if (low && !r->freeride && !r->sprint) {
    for (int i = 0; i < (r->cup ? OPPONENTS : 1); i++) {
      float t = r->cup ? r->pack[i].s : r->rival;
      float distance = t - r->s;
      if (distance <= 0 || distance >= 12 || fabsf(rivalAir(r->route, t)) < 1)
        continue;
      float x = r->cup ? r->pack[i].x : riderLine(r, t, r->s);
      float pocket = (1 - ease(fabsf(r->x - x), .24f, .89f + .08f * distance)) * (1 - ease(distance, 5, 12));
      if (r->cup && pocket > .16f)
        r->pack[i].pocket = 58;
      if (pocket > wake) {
        wake = pocket;
        r->wake = i + 1;
      }
    }
    wake *= ease(r->speed, 6, 11);
  }
  r->draft += (wake - r->draft) * (wake > r->draft ? .052f : .023f);
  if (brake || r->draft < .001f)
    r->draft = 0;
}
// In Flow, keep an early press until the crossing is safe. Otherwise
// leave room to time a jump, then lift the front wheel at the lip.
// Below takeoff speed the rider must still pedal to clear a washout.
static bool flowJump(Ride *r, bool jump) {
  if (r->height)
    return jump;
  float half = gap(r->route, r->marker);
  float left = r->marker * 45 - r->s - half;
  if (!half || left > 1.04f * r->speed + half) {
    r->queued = 0;
    return jump;
  }
  if (jump)
    r->queued = 1;
  if (left > jumpWindow(r->speed, half))
    return false;
  if (r->queued) {
    r->queued = 0;
    return true;
  }
  if (left > .189f * r->speed)
    return false;
  ++r->autoJumps;
  return true;
}
int copyTotal(int route) {
  int total = 0;
  for (int i = 1; i * 45 < length(route); ++i)
    total += gap(route, i) > 0;
  return total;
}
// Teach the three moves one at a time, then use a different line on
// each mountain. The next cue stays fixed until the wheels meet dirt.
int copyMove(int route, int attempt) {
  static const int first[] = {SPIN, WHIP, FLIP};
  if (attempt < 3)
    return first[attempt];
  unsigned block = (unsigned)(attempt / 3) * 0x85ebca6bu ^ (unsigned)(route + 1) * 0xbb67ae85u;
  block ^= block >> 16;
  int direction = (block & 1) ? 1 : 2;
  return first[((block >> 1) % 3 + direction * (attempt % 3)) % 3];
}
static void copyLanding(Ride *r, int move) {
  int wanted = copyMove(r->route, r->attempts++);
  int extra = wanted == FLIP ? FLIP_PUMP : wanted == WHIP ? WHIP_PUMP : SPIN_PUMP;
  r->responseTicks = 56;
  r->response = 0;
  if (move != wanted && move != extra) {
    r->run = 0;
    return;
  }
  unsigned bit = 1u << (r->attempts - 1);
  r->copiedMoves |= bit;
  ++r->matches;
  ++r->run;
  if (r->run > r->bestRun)
    r->bestRun = r->run;
  r->response = 1;
  if (move == extra) {
    r->pumpedMoves |= bit;
    ++r->doubles;
    r->response = 2;
  }
}

#include "notches.inc"
#include "trail.inc"
#include "bigair.inc"
void advance(Ride *r, float steer, bool pedal, bool brake, bool jump) {
  if (r->phase != RACING)
    return;
  // Judge the button edge against the frame showing the cue. Incrementing
  // first would reject a release on the last green frame one tick late.
  if (r->flip && !r->spot && !r->pulling) {
    r->spot = releaseWindow(r);
    r->extended = r->tick - r->flipStart;
  }
  if (jump && r->pulling && tuckAvailable(r)) {
    int age = r->tick - r->flipStart;
    if (r->turns == 1)
      r->second = age;
    else
      r->third = age;
    ++r->turns;
    jump = false;
  }
  r->tick++;
  if (r->flip && !r->spot && releaseWindow(r) == -2)
    r->spot = -2;
  r->brakePull += ((brake ? 1.f : 0) - r->brakePull) * (brake ? .35f : .26f);
  if (r->brakePull < .0001f)
    r->brakePull = 0;
  if (r->trail) {
    float previous = r->s;
    rideTrail(r, fminf(1, fmaxf(-1, steer)), pedal, brake, jump);
    if (r->route == CROWNLINE && previous < 8.5f && r->s >= 8.5f)
      r->eagleTick = r->tick;
    if (r->jump.id)
      measureJump(r, previous);
    return;
  }
  if (r->responseTicks)
    --r->responseTicks;
  if (r->showAward)
    --r->showAward;
  if (r->expires && !--r->expires)
    r->combo = 0;
  if (r->pumped)
    --r->pumped;
  bool landed = false;
  float s = r->s;
  steer = fminf(1, fmaxf(-1, steer));
  int k = r->route;
  float curve = (path(k, s + 4) + path(k, s - 4) - 2 * path(k, s)) / 16;
  // After the introductory gap the wider sweeps also pull the bike outward.
  float bend = (courseHeading(k, s + 3) - courseHeading(k, s - 3)) / 6;
  float blend = fminf(1, fmaxf(0, (s - 53) / 15));
  curve += blend * (.18f * bend - .36f * curve);
  // Pace follows the sustained grade, carrying momentum through short rollers.
  float grade = (profile(k, s - 2) - profile(k, s + 2)) * .25f;
  r->lean += (steer - r->lean) * .12f;
  if (r->landing)
    r->landing--;
  if (r->flipNotice)
    r->flipNotice--;
  if (r->whipNotice)
    r->whipNotice--;
  if (r->sideways)
    r->sideways--;
  // Hold the rear brake and turn to throw the bike sideways. Letting go
  // unwinds the rear end. Countersteer brings it back more quickly.
  if (r->height > 0 && !r->spin && !r->flip) {
    float target = brake ? steer : 0;
    float rate = (target * r->kick < 0) ? .23f : .135f;
    r->kick += (target - r->kick) * rate;
    r->peakKick = fmaxf(r->peakKick, fabsf(r->kick));
    if (brake)
      steer = 0;
  } else if (!r->height) {
    r->kick *= .72f;
    if (fabsf(r->kick) < .005f || jump)
      r->kick = 0;
  }
  if (r->flow || r->cup || r->sprint)
    jump = flowJump(r, jump);
  if (jump && !r->flip && !r->spin && !r->peakKick && r->height > 0 && r->lift > 0) {
    if (r->pulling) {
      // The 5 m/s takeoff and 14 m/s² downward acceleration below
      // give the remaining number of fixed steps, including this one.
      r->flip = (int)floorf((r->lift + 5) * (60.f / 14));
      r->flipStart = r->tick - 1;
      r->spot = r->flipNotice = 0;
    } else {
      r->spin = steer < 0 ? -1 : 1;
      r->spinStart = r->tick;
    }
  }
  if (jump && r->height == 0) {
    r->takeoff = r->s;
    r->lift = 5;
  }
  bool air = r->lift > 0 || r->height > 0;
  balanceBike(r, air, brake);
  rearBrake(r, steer, brake, air);
  tuckBike(r, air, brake);
  if (pedal && !brake && !air && !r->frontLift)
    r->crank += fminf(.174f, .0085f * r->speed);
  // The bike follows the tangent. Banking cancels only part of centrifugal drift.
  float force = steer * (19 - 5 * r->frontLift - 5.7f * r->tuck) - curve * r->speed * r->speed * .57f;
  if (r->flow) {
    // Lean into the bend with a neutral stick. Let the player take
    // over continuously, including full steering up onto the bank.
    float guide = 1 - ease(fabsf(steer), 0, .93f);
    float returnToLine = -14 * r->x - 1.56f * r->slide;
    float drift = -curve * 1.8f;
    force += guide * (returnToLine + drift + curve * r->speed * r->speed * .57f);
    // If the landing runs into a pinch, start coming back to the
    // centre before the ground falls away. Holding out still overrides it.
    int bank = bankSide(k);
    float pinch = edge(k, s + .38f * r->speed);
    float risk = -bank * (r->x + .26f * r->slide) + .32f - pinch;
    if (risk > 0 && pinch < 1.75f)
      force += bank * 35 * risk * (1 - ease(-bank * steer, .42f, .97f));
  }
  float fork = outsideLine(k, s);
  // The bank of the second trail helps turn the tyres back towards
  // the join without taking steering away while the rider is choosing.
  float lane = fork < -.15f ? ease(-r->x, 1.31f, 2.15f) : 0;
  if (lane > 0 && !air) {
    float ahead = outsideLine(k, s + .29f * r->speed);
    force += lane * (.42f + .58f * (1 - fabsf(steer))) * (8.2f * (ahead - r->x) - 1.29f * r->slide);
  }
  if (r->outsideBoost)
    --r->outsideBoost;
  int uphill = bankSide(k);
  float offset = uphill * r->x;
  float rim = edge(k, s);
  float slope = 10 * (bankRise(s, offset + .05f) - bankRise(s, offset - .05f));
  // The bike can traverse the hillside under steering load. With the
  // stick released gravity pulls it down the face. Ease into the upper
  // lip instead of bouncing off a fixed lateral wall.
  float high = fminf(1, fmaxf(0, (offset - 1.35f) * 2.5f));
  if (!air) {
    float lip = fmaxf(0, offset - fminf(2.14f, rim - .56f));
    force -= uphill * (high * 9.81f * slope + 49 * lip);
  }
  float grip = 1 - .56f * fabsf(r->drift);
  r->slide += ((air ? (r->flow ? .82f : .38f) : grip) * force - r->slide * (air     ? 1.6f
                                                                            : brake ? 6 * grip
                                                                                    : 3.6f)) /
              60;
  r->x += r->slide / 60;
  float rise = bankRise(s, uphill * r->x);
  if (!air && high > 0) {
    float delta = rise - bankRise(s, offset);
    r->speed = sqrtf(fmaxf(9, r->speed * r->speed - 19.62f * high * delta));
  }
  if (air) {
    r->lift -= 14.f / 60;
    r->height += r->lift / 60;
    if (r->height < 0) {
      landed = true;
      r->forkVelocity -= (r->pumpReady ? .62f : .46f) * r->lift;
      r->height = r->lift = 0;
    }
  } else {
    float rough = fminf(1, fmaxf(0, (fabsf(r->x) - .87f) * 1.15f));
    // The alternate strip is hardpack. Cutting directly across the grass
    // loses momentum on either side of it.
    if (fork < -.26f && r->x < -1.31f)
      rough = fminf(rough, ease(fabsf(r->x - fork), .59f, 1.46f));
    float target = 9.05f + fminf(6, grade * 1.3f) + (pedal ? 6 : 0) - rough * (9 - 5 * high);
    target += (2.16f * r->tuck + 3.48f * r->draft) * (1 - rough);
    r->speed = fmaxf(3, r->speed + (brake ? -17 : (target - r->speed) * .97f) / 60);
  }
  // Damped fork travel in metres. Brake load follows speed, the spring
  // extends in flight, and the landing impulse comes from vertical velocity.
  float load = r->height > 0 || r->frontLift > .1f ? -.025f : brake ? .061f * fminf(1, r->speed / 8) : 0;
  r->forkVelocity += (420 * (load - r->compression) - 19 * r->forkVelocity) / 60;
  r->compression = fminf(.105f, fmaxf(-.03f, r->compression + r->forkVelocity / 60));
  bool behind = r->rival > r->s;
  r->s += r->speed / 60;
  // The rival earns momentum at the same gates. Pace is independent of
  // the player's position, so a clean landing can win a real overtake.
  if (r->cup)
    advancePack(r, s);
  else if (r->flow)
    r->rival = r->s + (r->copycat ? 8.47f : 6.5f) + 1.26f * sinf(r->s * .079f);
  else if (r->freeride || r->sprint)
    r->rival = 0;
  else if ((k == CLOUDSPIRE || k == CROWNLINE) && r->rivalSpeed > 0) {
    float t = r->rival;
    float gradeAhead = (profile(k, t - 2) - profile(k, t + 2)) * .25f;
    float target = 15.05f + fminf(6, 1.3f * gradeAhead);
    if (fabsf(rivalAir(k, t)) > 1)
      r->rivalSpeed += (target - r->rivalSpeed) * .97f / 60;
    r->rival += r->rivalSpeed / 60;
    int gateIndex = (int)(r->rival / 45);
    if ((int)(t / 45) < gateIndex)
      r->rivalSpeed = fminf(26, r->rivalSpeed + (gateIndex < 4 ? 6.85f : 4.65f));
  } else {
    r->rival += (15.3f + 1.2f * (k % 3) + 1.5f * sinf(r->tick * .011f)) / 60;
    if (k == VERTIGO && r->tick <= 520) {
      // The rival checks speed on the headwall and pedals out of the
      // bowl. The time is recovered on the open traverse below.
      float t = r->tick;
      r->rival -= 16.f * (ease(t, 0, 154) - ease(t - 1, 0, 154));
      r->rival += 16.f * (ease(t, 238, 520) - ease(t - 1, 238, 520));
    }
    if (k == CLOUDSPIRE || k == CROWNLINE) {
      float t = r->tick;
      r->rival -= 11.8f * (ease(t, 0, 135) - ease(t - 1, 0, 135));
      if (r->rival >= 45)
        r->rivalSpeed = 22.4f;
    }
  }
  if (!r->cup && !r->freeride && !r->sprint && behind && r->s >= r->rival && r->draft > .12f) {
    r->passes++;
    r->passNotice = 56;
  }
  if (!r->cup) {
    float flight = fabsf(rivalAir(k, r->rival));
    r->rivalCrank += .133f * ease(flight, 1, 1.55f);
  }
  if (voidAt(k, r->s) && r->height <= 0) {
    r->missedGap = 1;
    r->phase = FALL;
    return;
  }
  if (r->notice)
    r->notice--;
  if (r->s >= 45 * r->marker && 45 * r->marker < length(k)) {
    float outer = outsideGate(k, r->marker);
    bool bonus = outer != 0 && fabsf(r->x - outer) < .76f;
    float dx = fabsf(r->x - (bonus ? outer : gate(k, r->marker)));
    r->marker++;
    if (r->flow) {
      if (dx < gateTolerance()) {
        ++r->centres;
        if (++r->streak > r->longest)
          r->longest = r->streak;
      } else
        r->streak = 0;
    }
    if (dx < 1.05f) {
      r->chain++;
      r->gates++;
      score(r, bonus ? OUTSIDE : GATE, bonus ? 520 : 100);
      r->result = air ? 2 : 1;
      r->speed = fminf(26, r->speed + 2 + r->result + fminf(2, r->chain * .5f));
      if (r->flow && r->streak)
        r->speed = fminf(30, r->speed + 1 + .65f * r->streak);
      if (bonus) {
        ++r->outsideGates;
        r->outsideBoost = 66;
        r->speed = fminf(33, r->speed + 7.5f);
      }
    } else {
      r->chain = 0;
      r->combo = r->expires = r->showAward = 0;
      r->result = 0;
      r->speed *= missedGateSpeed;
    }
    r->notice = 52;
    r->splitTick = r->tick;
  }
  int i = r->marker - 1;
  float span = gap(k, i);
  if (span && s < 45 * i + span && r->s >= 45 * i + span)
    r->cleared++;
  if (r->spin && !r->height) {
    if (span && r->s >= 45 * i + span && r->takeoff <= 45 * i - span && fabsf(r->x) < .87f) {
      r->speed = fminf(29, r->speed + 4);
      r->tricks++;
      r->landing = 45;
    }
    r->spin = 0;
  }
  rim = edge(k, r->s);
  if (landed) {
    // Only a jump spanning the whole cut can earn style points. A pump
    // on solid dirt still loads the fork but cannot farm boosts.
    bool across = span && r->s >= 45 * i + span && r->takeoff <= 45 * i - span;
    bool flip = r->flip > 0;
    bool caught = r->spot == 1 && fabsf(r->x) < 1.05f && fabsf(r->slide) < 4;
    bool skid = fabsf(r->kick) > .24f || (flip && !caught);
    if (flip && (skid || across)) {
      r->flipNotice = 54;
      if (skid && r->spot == 1)
        r->spot = -3;
    }
    r->flip = 0;
    bool whip = r->peakKick >= .74f && !skid && fabsf(r->x) < 1 && fabsf(r->slide) < 3.6f;
    if (skid) {
      r->sideways = 42;
      r->speed *= .8f;
      r->slide += 2.4f * r->kick;
      r->forkVelocity += 1.35f;
      r->combo = r->expires = r->showAward = 0;
    }
    r->peakKick = 0;
    if (across && skid && r->copycat)
      copyLanding(r, AIR);
    if (across && !skid) {
      if (flip) {
        r->flips++;
        r->speed = fminf(32, r->speed + 5.5f);
      }
      if (whip) {
        r->whips++;
        r->whipNotice = 45;
        r->speed = fminf(30, r->speed + 3);
      }
      bool spin = r->landing == 45;
      bool clean = r->pumpReady && fabsf(r->x) < .9f && fabsf(r->slide) < 3.6f;
      if (clean) {
        r->pumped = 48;
        r->speed = fminf(flip ? 34 : 31, r->speed + 3.25f);
      }
      int move = flip   ? (clean ? FLIP_PUMP : FLIP)
                 : whip ? (clean ? WHIP_PUMP : WHIP)
                 : spin ? (clean ? SPIN_PUMP : SPIN)
                        : (clean ? PUMP : AIR);
      if (r->copycat)
        copyLanding(r, move);
      score(r, move, 150 + (flip ? 650 : whip ? 450 : spin ? 350 : 0) + (clean ? 200 : 0));
    }
    r->pumpReady = 0;
  }
  // The bench can narrow beneath the rider. Track its upper contour,
  // retaining forward and downhill velocity even at the outermost vertex.
  if (uphill * r->x > rim) {
    r->x = uphill * rim;
    r->slide = uphill * fminf(0, uphill * r->slide);
  }
  r->bankHeight = bankRise(r->s, uphill * r->x);
  float roll = air ? 0 : uphill * atanf(slope) * high;
  r->bankRoll += .14f * (roll - r->bankRoll);
  // Link a high line back to dirt without jumping. Once per gate interval.
  if (r->freeride) {
    if (air)
      r->bankTicks = 0;
    else if (r->bankHeight > .52f && r->bankSector != r->marker)
      r->bankTicks = 90;
    else if (r->bankTicks && --r->bankTicks && fabsf(r->x) < .8f && r->speed > 6) {
      r->bankSector = r->marker;
      r->bankTicks = 0;
      r->carves++;
      score(r, CARVE, 250);
    }
  }
  if (uphill * r->x < -downhillEdge(k, r->s))
    r->phase = FALL;
  else if (r->sprint) {
    if (r->s >= sprintStart(k, r->sprint) + SPRINT_LENGTH)
      r->phase = FIRST;
  } else if (r->cup && r->s >= length(k)) {
    r->place = cupPlace(k, r->tick);
    r->phase = r->place == 1 ? FIRST : SECOND;
  } else if (r->s >= length(k))
    r->phase = r->flow || r->s > r->rival ? FIRST : SECOND;
  else if (!r->cup && !r->flow && r->rival >= length(k))
    r->phase = SECOND;
}

// The title demonstration rides the course using the same controls as
// the player. It never touches the player's best time or input state.
void demoStep(Ride *r) {
  if (r->trail) {
    // Crownline. Pop off the lip just behind the guide, whip left,
    // square up and pump into the downslope.
    int tick = r->tick + 1;
    bool swing = tick >= 467 && tick <= 501;
    if (tick == 532)
      pump(r);
    advance(r, swing ? -1 : 0, true, swing, tick == 447);
    return;
  }
  float d = 45 * r->marker - r->s;
  float aim = gate(r->route, r->marker) * fmaxf(0, 1 - fmaxf(0, d - 3) / 16);
  float err = aim - r->x - .21f * r->slide;
  advance(r, (err > .09f) - (err < -.09f), true, false, d < 6 && d > 5 && r->height == 0);
}
