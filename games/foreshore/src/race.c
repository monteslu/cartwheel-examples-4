#include "race.h"
#include <math.h>
#include <stddef.h>

#include "profile.inc"
float heading(float s) { return atanf(.5f * (road(s + 1) - road(s - 1))); }
float curve(float s) { return (heading(s + 3) - heading(s - 3)) / 6; }
float lane(int i) { return ((i == 2 || i == 5) ? 1 : -1) * 1.93f; }
float traffic(int i, int tick) {
  const float launch[CARS] = {144, 378, 615, 827, 1090, 1392, 1617};
  return launch[i] - tick * (12 + i % 3) / 60.f;
}
static float clamp(float value, float a, float b) { return fmaxf(a, fminf(b, value)); }
static float easeIn(float t) {
  t = clamp(t, 0, 1);
  return t * t * (3 - 2 * t);
}

#include "resurfacing.inc"
#include "pace.inc"

// The weather follows the line on the road. The same centres and
// widths drive the sheen in fsseal. Tyres push water out of two narrow
// tracks on each side. A sheltered stretch can still hold a deep pool
// where the crossfall channels a sheet of water down from the bank.
float runoff(float s, float x) {
  float pocket = .448f + .213f * sinf(.081f * s + 1.63f * sinf(.053f * s) + .32f * x) +
                 .181f * sinf(.239f * s - .72f * x + .837f * sinf(.119f * s + x)) +
                 .127f * sinf(.493f * s + 1.73f * x);
  float drift = .362f * tanhf(curve(s + 4) * 68);
  float shoulder = easeIn((fabsf(x) - 1.47f) * .413f);
  float line = fabsf(fabsf(x - drift) - 2.014f);
  float swept = 1 - easeIn((fabsf(line - .798f) - .059f) / .37f);
  return clamp(.117f + easeIn((pocket - .17f) / .62f) * (.641f + .187f * shoulder) + .148f * shoulder -
                   .217f * swept,
               .028f, 1);
}

static float skateSlip(float bend, float water, float slide) {
  return easeIn((fabsf(bend) - 9.48f + 2.51f * water) / 3.75f) * (1 - slide);
}
static float gripFraction(float water, float slip) { return .909f - .348f * water - .25f * slip; }
float wetGrip(const Race *r) {
  float water = runoff(r->s, r->x), bend = curve(r->s) * r->speed * r->speed;
  float slip = skateSlip(bend, water, r->slide);
  return fminf(1, gripFraction(water, slip) + 2.6f * r->slide / (12.6f + 7.9f * r->slide));
}

static void launchPack(Race *r);
void raceClass(Race *r, int mode) {
  *r = (Race){.phase = RIDING,
              .mode = mode,
              .speed = 13,
              .peak = 13,
              .rival = 9,
              .rivalSpeed = 14.4f,
              .x = .94f,
              .rivalX = .63f,
              .blue = {.line = .63f, .wake = .63f, .hand = 1, .rolling = 9},
              .side = 1};
  if (inPack(r))
    launchPack(r);
  r->carve.crouch = r->tuck;
  if (mode == HIGH_PASS) {
    r->s = r->awardAt = PASS_START;
    r->rival += PASS_START;
  }
}
void start(Race *r) { raceClass(r, OPEN); }
int coming(const Race *r, float *metres) {
  *metres = 1e5f;
  int nearest = -1;
  if (motorRoad(r))
    for (int i = 0; i < CARS; i++) {
      float gap = traffic(i, r->ticks) - r->s;
      if (gap > 0 && gap < *metres) {
        *metres = gap;
        nearest = i;
      }
    }
  return nearest;
}
static void earn(Race *r, int event, int points) {
  r->event = event;
  r->notice = 75;
  if (r->combo > 0)
    r->lines++;
  else
    r->lines = 1;
  r->combo = 360;
  r->points += points * (r->lines > 5 ? 5 : r->lines);
  if (r->lines > r->streak)
    r->streak = r->lines;
}
// The two short combinations at the start and finish cut across the
// road. The longer intervals place a pair of timing wands just inside
// each apex. Clearance is the permitted distance of the deck centre.
const Gate gates[GATES] = {
    {44, 1.21f, 1.19f},  {78, -1.76f, 1.14f},  {151, 1.48f, 1.23f},  {231, -2.01f, 1.08f},
    {307, 1.66f, 1.09f}, {390, -1.91f, 1.17f}, {464, 1.72f, 1.02f},  {530, -1.84f, 1.17f},
    {614, 1.91f, 1.07f}, {696, -1.84f, 1.09f}, {771, 1.65f, 1.12f},  {847, -1.71f, 1.03f},
    {935, 1.87f, 1.15f}, {996, -1.85f, 1.08f}, {1043, 1.42f, 1.17f}, {1091, -1.71f, 1.22f}};
int medal(int time) {
  if (time <= 0 || time > BRONZE_TICKS)
    return NO_MEDAL;
  return time <= GOLD_TICKS ? GOLD : time <= SILVER_TICKS ? SILVER : BRONZE;
}
static void crossGate(Race *r, float from, float left) {
  TimeTrial *c = &r->trial;
  c->clock = r->ticks + MISSED_TICKS * c->missed;
  if (c->gate >= GATES)
    return;
  const Gate *pole = &gates[c->gate];
  if (pole->station > r->s || from >= pole->station)
    return;
  // Test exactly where the deck crosses the line between samples.
  float u = (pole->station - from) / (r->s - from);
  float x = left + (r->x - left) * u;
  float d = fabsf(x - pole->x);
  if (d > pole->clearance) {
    c->missed++;
    c->clock += MISSED_TICKS;
    r->combo = r->lines = 0;
    r->event = WIDE;
    r->notice = 75;
  } else if (d <= .325f) {
    c->centres++;
    earn(r, CENTRE, 225);
  } else
    earn(r, THROUGH, 100);
  c->line[c->gate] = x;
  c->split[c->gate] = c->clock;
  c->gate++;
}
// The rival reads the bend and the oncoming cars from the road ahead.
// Their pace is independent of the player's progress.
static void opponent(Race *r) {
  float speed = r->rivalSpeed;
  float ahead = r->rival + speed * .524f;
  float bend = curve(ahead);
  float forward = r->mode == HIGH_PASS ? descent(r->rival) : 1;
  if (r->mode == HIGH_PASS)
    bend *= descent(ahead);
  float target = .46f + 1.14f * tanhf(bend * 58);
  if (r->mode == HIGH_PASS)
    target -= passWind(r->rival, r->ticks) * .136f;
  bool rain = r->mode == SQUALL;
  float water = rain ? runoff(r->rival, r->rivalX) : 0;
  if (rain) {
    // Favour the drier side of an apex, then yield to approaching
    // headlights. The same line may be unsafe if the car is early.
    float scan = r->rival + speed * .639f;
    target += .67f * (runoff(scan, target - .61f) - runoff(scan, target + .61f));
  }
  for (int i = 0; i < CARS && r->mode != HIGH_PASS; i++) {
    float distance = traffic(i, r->ticks) - r->rival;
    float t = easeIn((61 - distance) / 43) * easeIn((distance + 29) / 19);
    target += (-.756f * lane(i) - target) * t;
  }
  // The wake follows the longer racing line. A quick correction
  // during an overtake moves the board before the slipstream.
  r->blue.line = target;
  r->blue.wake += clamp((target - r->blue.wake) * .065f, -.068f, .068f);
  float limit = sqrtf((r->mode == HIGH_PASS ? 10.01f
                       : r->mode == PRO     ? 11.48f
                                            : 9.87f) /
                      fmaxf(.0001f, fabsf(bend)));
  if (rain)
    limit *= .975f - .059f * water;
  float brake = clamp((speed - limit) * 1.54f, 0, 7);
  float gravity = 1.45f + 5 * (grade(r->rival) - grade(r->rival + 1));
  float drag = speed * speed * (r->mode == HIGH_PASS ? .0025f : r->mode == PRO ? .00189f : .00253f);
  if (rain)
    drag = speed * speed * (.00219f + .00113f * water * water);
  r->blue.brake = brake;
  r->rivalSpeed = clamp(speed + (gravity - drag - brake) / 60, 9, 34);
  r->rival += r->rivalSpeed * forward / 60;
}
// Read the road early enough to go around the other rider. Gradually
// reserve the oncoming lane as it fills with a car. Once the boards
// are alongside, hold the chosen side until there is space to cross.
static void steerRival(Race *r, float playerFrom, float otherFrom) {
  float gap = r->rival - r->s;
  float t = fabsf(gap), warning = 3.63f;
  float left = -3.46f, right = 3.46f, planned = 0;
  for (int i = 0; i < CARS && r->mode != HIGH_PASS; i++) {
    float d = traffic(i, r->ticks) - r->rival;
    if (d > -6 && d < 85)
      planned = lane(i) < 0 ? 1 : -1;
    float oncoming = easeIn((68 - d) / 61.f) * easeIn((d + 18) / 13.f);
    float bound = 3.46f - 2.94f * oncoming;
    if (lane(i) > 0)
      right = fminf(right, bound);
    else
      left = fmaxf(left, -bound);
  }
  if (t > warning + .31f)
    r->blue.passing = 0;
  float ahead = r->x + clamp(r->vx, -4, 4) * .195f;
  if (t <= warning && (!r->blue.passing || t > 1.78f)) {
    r->blue.passing = (r->rivalX - ahead) < 0 ? -1 : 1;
    if (ahead < left + 1.12f)
      r->blue.passing = 1;
    if (ahead > right - 1.12f)
      r->blue.passing = -1;
    if (planned)
      r->blue.passing = planned * ahead < 1.03f ? planned : -planned;
    if (t < 1.96f && fabsf(r->rivalX - r->x) > .129f)
      r->blue.passing = r->rivalX < r->x ? -1 : 1;
  }
  float side = r->blue.passing;
  float target = r->blue.line;
  if (side) {
    float need = 1.018f + side * (ahead - target);
    float a = easeIn((warning + .38f - t) / (warning - 1.32f + .38f));
    target += a * side * fmaxf(0, need);
  }
  target = clamp(target, left, right);
  // Bound lateral velocity, steering acceleration and the distance
  // required to stop against the narrowing verge.
  float desired = clamp((target - r->rivalX) * (side ? 8.f : 3.9f), -4.24f, 4.24f);
  desired =
      clamp(desired, -sqrtf(32.f * fmaxf(0, r->rivalX - left)), sqrtf(32.f * fmaxf(0, right - r->rivalX)));
  r->blue.vx += clamp(desired - r->blue.vx, -.332f, .332f);
  float from = r->rivalX;
  float next = clamp(from + r->blue.vx / 60, left, right);
  // A late move into the same space can still bring two riders
  // together. Resolve contact along the locked side, with a bounded
  // displacement for each board. The rival yields first.
  float width = .867f * easeIn((1.78f - t) / (1.78f - .925f));
  if (width > 0 && side * (next - r->x) < width) {
    next = clamp(r->x + side * width, fmaxf(left, from - .084f), fminf(right, from + .084f));
    if (side * (next - r->x) < width) {
      r->x = clamp(next - side * width, playerFrom - .078f, playerFrom + .078f);
      r->vx = clamp(60 * (r->x - playerFrom), -4.63f, 4.63f);
    }
  }
  r->rivalX = next;
  r->blue.vx = (next - from) * 60;

  // Brake into the turn, plant the inside glove and tuck for the exit.
  // Alongside a rider on the inside, leave room for both
  // bodies by keeping the hand off the road.
  Rival *blue = &r->blue;
  float speed = r->rivalSpeed;
  float bend = curve(r->rival + speed * .231f);
  float load = bend * speed * speed;
  if (r->mode == HIGH_PASS)
    load = load * descent(r->rival) + .68f * passWind(r->rival, r->ticks);
  // Pull in the balancing arm before coming shoulder to shoulder.
  // A clear gap between the decks alone can put a glove through the
  // other rider's elbow on the uphill side of the last right-hander.
  float close = easeIn((2.348f - t) / 1.36f) * easeIn((1.73f - fabsf(next - r->x)) / .68f);
  float carve = clamp(load * .081f + blue->vx * .123f, -1, 1) * (1 - .41f * close);
  blue->lean += .114f * (carve - blue->lean);
  float tuck = easeIn((speed - 12) / 8) * (.97f - .818f * easeIn((fabsf(load) - 2.5f) / 8));
  tuck = fmaxf(tuck, .96f * close);
  if (blue->brake > .22f && blue->slide < .08f)
    blue->hand = copysignf(1, curve(r->rival + speed * .51f));
  float space = hypotf(gap, (r->x - next) - .59f * blue->hand);
  float scrub = easeIn((blue->brake - .2f) / 1.64f) * easeIn((space - .96f) / .79f);
  blue->slide += clamp((scrub > blue->slide ? .139f : .173f) * (scrub - blue->slide), -.096f, .082f);
  blue->tuck += .108f * (tuck * (1 - scrub) - blue->tuck);
  float previous = r->mode == HIGH_PASS ? otherFrom : r->rival - speed / 60;
  float shift = road(r->rival) - road(previous);
  float travel = shift + next - from;
  float headingChange = atanf(shift * 60 / speed) - atanf(travel * 60 / speed);
  float distance = hypotf(speed / 60, travel);
  if (r->mode == HIGH_PASS) {
    float advance = r->rival - previous;
    headingChange = atanf(shift / advance) - atanf(travel / advance);
    distance = hypotf(hypotf(advance, travel), grade(r->rival) - grade(previous));
  }
  blue->yaw += .213f * (headingChange - blue->yaw);
  blue->rolling += distance * (1 - .911f * blue->slide);
  float angle = truckLine(blue->yaw, blue->lean, blue->hand * blue->slide).angle;
  boardLoad(&blue->pump, &blue->spring, .31f * blue->tuck + .47f * blue->slide, previous, from, r->rival,
            next, angle);
}
bool canRelease(const Race *r) {
  return r->drift >= 12 && r->drift <= 45 && r->s >= r->awardAt && r->entry > 14;
}
static void draft(Race *r, bool tuck, bool slide) {
  float gap = r->rival - r->s;
  float radius = .64f + .047f * gap;
  // The board must clear the wake at close range before the blue
  // rider can pull the player along again. Reject a detached wake
  // if a sharp correction moved the board to a different lane.
  float before = gap - r->rivalSpeed / 60;
  bool opening = r->rivalSpeed > r->speed && r->tow < .008f;
  bool hit = tuck && !slide && gap > 1.22f && before > (opening ? 1.33f : 1.13f) && gap < 15 &&
             fabsf(r->rivalX - r->x) < radius + .55f && fabsf(r->blue.wake - r->x) < radius;
  r->tow += ((hit ? 1 : 0) - r->tow) * (hit ? .047f : .079f);
  if (hit) {
    if (++r->drafting == 54 && !r->passed && !r->credited) {
      earn(r, TOW, 100);
      r->credited = true;
    }
  } else if (r->tow < .081f)
    r->drafting = 0;
  if (gap < -.93f && !r->passed) {
    earn(r, OVERTAKE, 200);
    r->passed = true;
  }
}
static void powerslide(Race *r, bool slide, bool tuck, int pressure) {
  if (slide && !r->wasSliding) {
    r->entry = r->speed;
    r->side = fabsf(r->steer) > .214f ? (r->steer > 0 ? 1 : -1) : (curve(r->s + 5) > 0 ? 1 : -1);
  }
  if (slide) {
    // Credit pressure held into a bend, never a rapid brake tap on
    // the flat. Keeping the slide too long scrubs off the saved pace.
    if (r->steer * r->side > .34f && curve(r->s + 3) * r->side > .0053f)
      r->drift++;
    else if (r->drift > 0 && r->drift <= 45)
      r->drift++;
  } else {
    if (r->wasSliding && tuck && canRelease(r)) {
      // Recover part of the lost pace as the wheels hook up again.
      // The board cannot leave faster than the entry speed.
      float saved = fminf(2.96f, .82f * fmaxf(0, r->entry - r->speed));
      if (inPack(r))
        r->pack.released += saved;
      else
        r->speed += saved;
      r->awardAt = r->s + 31;
      r->exits++;
      earn(r, EXIT, 150);
    }
    r->drift = 0;
  }
  r->wasSliding = slide;
  // A partial squeeze checks speed with both hands up. A committed
  // slide loads the glove and lets the rider steer a much tighter arc.
  float force = slide ? (pressure ? pressure / 15.f : 1) : 0;
  if (r->mode == KNOCKOUT)
    r->jam.pressure = force;
  r->slide += (force - r->slide) * .19f;
  // Slide pressure can build before the hand reaches the asphalt.
  // On a fast reversal the torso has to come back through centre.
  float hand = r->side * (.401f * easeIn(force / .49f) + .599f * easeIn((force - .56f) / .357f));
  r->plant += clamp(.194f * (hand - r->plant), -.091f, .091f);
}

#include "slingshot.inc"
#include "knockout.inc"
#include "pack.inc"
#include "jam.inc"
// Separate the direction of travel, the pressure put through the
// trucks and the slower transfer of the rider's weight. A quick left
// then right turns the front truck before the shoulders change sides.
static void loadBoard(Race *r, float from, float previousX, float oldSpeed, float oldVx, float bend) {
  Carve *c = &r->carve;
  float ds = r->s - from, dx = road(r->s) - road(from);
  float yaw = atan2f(dx, ds) - atan2f(dx + r->x - previousX, ds);
  c->yaw += .336f * (yaw - c->yaw);
  float force = clamp((bend + 60 * (r->vx - oldVx)) / 12.f, -1, 1);
  float inside = clamp(.63f * r->steer + .412f * force, -1, 1);
  c->rail += .247f * (inside - c->rail);
  c->torso += .093f * (.83f * c->rail + .17f * r->lean - c->torso);
  c->chase += .056f * (c->torso - c->chase);
  // A hard check loads the lead leg. Straightening the board lets
  // the legs extend again and return a little height past neutral.
  float brake = clamp((oldSpeed - r->speed) * 7.1f, -.65f, 1);
  c->pitch += .126f * (brake - c->pitch);
  float pressure =
      .51f * fabsf(force) + .38f * fabsf(inside - c->torso) + .21f * r->airBrake + .29f * r->slide;
  // Transfer load through the knees and into the same flexing deck
  // that supplies the sole contacts. Unwind as the shoulder clears.
  c->fold = r->sling.fold;
  c->reach = r->sling.launch * r->sling.side;
  pressure += .639f * c->fold - .367f * r->sling.launch;
  c->tap = boardLoad(&c->pump, &c->spring, pressure, from, previousX, r->s, r->x,
                     truckLine(c->yaw, c->rail, r->plant).angle);
  float feather = r->jam.pressure;
  float stand = easeIn((.821f - feather) / .248f) * easeIn(feather / .391f);
  c->stand += (stand - c->stand) * (stand > 0 ? .211f : .268f);
  if (c->stand < .0001f)
    c->stand = 0;
  // Let the upper body follow the first turn of the front wheels.
  // These filters are part of the ride so seeking a replay at any
  // frame restores the same moving joints and contact patches.
  c->wrist += .207f * (r->plant - c->wrist);
  c->standing += .249f * (c->stand - c->standing);
  if (c->standing < .0001f)
    c->standing = 0;
  // Dampen the lens over a longer interval than a quick glove check.
  float down = easeIn((r->slide - .473f) / .502f);
  c->down += .118f * (down - c->down);
  c->crouch += .124f * (r->tuck - c->crouch);
}
void ride(Race *r, float steer, bool tuck, bool slide) { rideKeys(r, steer, riderKeys(tuck, slide)); }
void rideKeys(Race *r, float steer, uint8_t keys) {
  if (r->phase != RIDING)
    return;
  bool slide = keys & HAND_SLIDE;
  bool stand = (keys & AIR_BRAKE) && !slide;
  float otherFrom = r->rival;
  bool pull = !solo(r) && !slide && (keys & PULL_IN);
  bool exit = r->sling.phase == IN_RANGE || r->sling.phase == PULL_OUT ||
              (r->sling.phase == ALONGSIDE && r->sling.ticks < 34);
  bool tuck = ((keys & HOLD_TUCK) || pull || exit) && !stand;
  r->lookBack = keys & LOOK_BACK;
  r->glance += ((float)r->lookBack - r->glance) * (r->lookBack ? .153f : .193f);
  r->airBrake += ((float)stand - r->airBrake) * (stand ? .121f : slide ? .297f : .158f);
  if (r->glance < .0001f)
    r->glance = 0;
  if (r->airBrake < .0001f)
    r->airBrake = 0;
  r->ticks++;
  if (r->notice > 0)
    r->notice--;
  if (r->combo > 0)
    r->combo--;
  if (inPack(r))
    packDraft(r, tuck, slide);
  else if (!solo(r)) {
    opponent(r);
    draft(r, tuck, slide);
  }
  r->steer += (clamp(steer, -1, 1) - r->steer) * .191f;
  r->lean += (r->steer - r->lean) * .118f;
  r->tuck += ((tuck && !slide) - r->tuck) * .156f;
  bool jam = r->mode == SLIDE_JAM;
  bool released = r->wasSliding && !slide;
  if (jam)
    jamPressure(r, keys);
  else
    powerslide(r, slide, tuck, r->mode == KNOCKOUT ? keys >> 4 : 0);
  float v = r->speed;
  float gravity = 1.45f + 5 * (grade(r->s) - grade(r->s + 1));
  float drag = v * v * (.0053f - .0034f * r->tuck) * (1 - (inPack(r) ? .779f : .61f) * r->tow);
  // The rider opens out above the slipstream. A brief check on a
  // straight trades speed for room without kicking the board sideways.
  drag += .00462f * v * v * r->airBrake * (1 - r->slide);
  float edge = easeIn((fabsf(r->x) - 3.286f) / .719f);
  r->penalty = edge;
  if (edge > .32f)
    r->brushed = 1;
  else if (r->brushed && edge == 0) {
    if (!jam)
      earn(r, SAVED, 35);
    r->brushed = 0;
  }
  float friction = 8 * r->slide + 5.58f * edge;
  if (!solo(r)) {
    float stroke = driveSling(r, slide || stand);
    if (tuck && !slide) {
      drag *= 1 - .168f * r->sling.fold * r->tow - .474f * r->sling.rush;
      friction -= stroke;
    }
  }
  if (jam) {
    float pump = fminf(r->jam.pump, .115f);
    friction -= 2.971f * r->slide + 60 * pump;
    r->jam.pump -= pump;
  }
  float longitudinal = r->mode == HIGH_PASS ? descent(r->s) : 1;
  float bend = curve(r->s) * v * v * longitudinal;
  if (r->mode == HIGH_PASS)
    bend += passWind(r->s, r->ticks) * (1 + r->airBrake - .485f * r->tuck);
  bool rain = r->mode == SQUALL;
  float water = rain ? runoff(r->s, r->x) : 0;
  float slip = 0;
  if (r->mode == HIGH_PASS) {
    // Loss of grip on unloaded wheels builds over a few board lengths.
    // A deliberate slide changes the contact patch and lines the wheels
    // up for a much quicker recovery than running wide under load.
    float load = easeIn((fabsf(bend) - 9.2f) / 4.23f) * (1 - r->slide);
    r->scrub += (load - r->scrub) * (load > r->scrub ? .096f : r->slide > .21f ? .112f : .018f);
    slip = r->scrub;
    friction += 4.6f * slip;
  }
  if (inPack(r)) {
    float chatter = easeIn((fabsf(bend) - 8.11f) / 4.56f);
    float load = chatter * (1 - r->slide);
    r->pack.pressure += (.135f + .29f * r->slide) * (load - r->pack.pressure);
    friction += 9.45f * r->pack.pressure * (1 - r->slide);
    if (r->mode == KNOCKOUT)
      friction -= .731f * r->carve.stand * r->slide;
    if (r->drift > 0 && r->drift <= 45)
      friction -= 7.16f * easeIn((fabsf(bend) - 2.7f) / 3.44f) * r->slide;
    float restored = fminf(.143f, r->pack.released);
    friction -= restored * 60;
    r->pack.released -= restored;
  }
  if (rain) {
    slip = skateSlip(bend, water, r->slide);
    friction += v * v * (.000157f + .00113f * water * water) - 1.58f * water * r->slide + 6.48f * slip;
  }
  r->speed = clamp(v + (gravity - drag - friction) / 60, 7, 34);
  if (r->peak < r->speed)
    r->peak = r->speed;
  float assist = r->mode == PRO      ? 0
                 : r->mode == CRUISE ? .67f
                 : r->mode == SLALOM ? .48f
                 : jam               ? .52f
                                     : .255f;
  float grip = 12.6f + 7.9f * r->slide;
  float damping = 2.87f + .62f * edge;
  if (jam) {
    grip = 12.6f + 1.377f * r->slide;
    damping += .538f * r->slide;
  }
  if (r->mode == HIGH_PASS) {
    grip *= 1 - .61f * slip;
    damping -= .91f * slip;
  }
  if (inPack(r)) {
    grip *= 1 - .43f * r->pack.pressure;
    damping -= .826f * r->pack.pressure;
  }
  if (rain) {
    // In standing water the board keeps carrying sideways. A loaded
    // glove and a committed slide pull it back into the turn.
    grip *= gripFraction(water, slip);
    grip += 2.6f * r->slide;
    damping -= .193f + .895f * water * (1 - r->slide);
  }
  float oldVx = r->vx;
  r->vx += (r->steer * grip - bend * (1 - assist) - r->vx * damping) / 60;
  float from = r->s, previousX = r->x;
  r->x += r->vx / 60;
  r->s += r->speed * longitudinal / 60;
  if (inPack(r))
    racePack(r, from, previousX);
  else if (!solo(r))
    steerRival(r, previousX, otherFrom);
  // The wheels slow during a sideways slide and resume rolling as
  // the truck comes back into line with the direction of travel.
  float travel = road(r->s) - road(from) + r->x - previousX;
  float rolling = hypotf(travel, r->s - from);
  if (r->mode == HIGH_PASS)
    rolling = hypotf(rolling, grade(r->s) - grade(from));
  r->rolling += rolling * (1 - .911f * r->slide);
  if (fabsf(r->x) > 4.018f) {
    if (solo(r)) {
      r->x = copysignf(3.98f, r->x);
      r->vx = -r->vx * .48f;
      r->speed *= .885f;
    } else
      r->phase = SHOULDER;
  }
  loadBoard(r, from, previousX, v, oldVx, bend);
  if (jam)
    rateSlide(r, from, released, tuck);
  if (r->mode == SLALOM)
    crossGate(r, from, previousX);
  if (motorRoad(r)) {
    for (int i = 0; i < CARS; i++) {
      float d = traffic(i, r->ticks) - r->s;
      float gap = fabsf(lane(i) - r->x);
      if (fabsf(d) < 2.382f && gap < 1.314f)
        r->phase = TRAFFIC;
      float before = d + (r->speed + 12 + i % 3) / 60;
      if (d < -2.382f && before >= -2.382f && gap < 2.21f && r->phase == RIDING) {
        r->passes++;
        earn(r, CLOSE, 225);
      }
    }
  }
  if (r->mode == PACK && r->phase == RIDING && (r->s >= FINISH || r->rival >= FINISH)) {
    // Compare every front wheel at the same instant. A slower board
    // can still be just ahead when it crosses the timing beam.
    float first = fminf(1, (FINISH - from) / (r->s - from));
    for (int i = 0; i < PACK_RIVALS; i++) {
      const PackRider *m = &r->pack.member[i];
      first = fminf(first, 1 + (FINISH - m->s) * 60 / m->speed);
    }
    r->pack.rank = 1;
    for (int i = 0; i < PACK_RIVALS; i++) {
      const PackRider *m = &r->pack.member[i];
      if (m->s - (1 - first) * m->speed / 60 > from + (r->s - from) * first)
        r->pack.rank++;
    }
    r->phase = r->pack.rank == 1 ? WON : BEATEN;
  }
  if (r->mode == HIGH_PASS && r->phase == RIDING && (r->s >= PASS_FINISH || r->rival >= PASS_FINISH)) {
    // Blue may catch a slower board between the beam and the end of
    // this tick. Measure the gap when the first rider breaks the beam.
    float a = r->s - from, b = r->rival - otherFrom;
    float when = fminf((PASS_FINISH - from) / a, (PASS_FINISH - otherFrom) / b);
    float gap = from - otherFrom + (a - b) * when;
    float margin = passMetres(PASS_FINISH) - passMetres(PASS_FINISH - fabsf(gap));
    r->passMargin = copysignf(margin, gap);
    r->phase = gap >= 0 ? WON : BEATEN;
  }
  if (r->phase == RIDING && (r->s >= FINISH || (!solo(r) && r->rival >= FINISH)))
    r->phase = solo(r) || r->s >= r->rival ? WON : BEATEN;
  if (jam && r->phase == WON && !jamValid(r))
    r->phase = BEATEN;
  slipstream(r, pull, slide || stand);
}
// Work out where the Rail camera can safely move alongside the rider.
// Its trajectory is a function of the whole recorded line. Steering
// toward the bank cannot suddenly swing the lens through the rider.
static const float sweeps[][4] = {{18, 48, 147, 43}, {342, 65, 602, 78}, {711, 76, 999, 66}};
static const float offsets[] = {0, 13, -13, 24, -18, 33, 42};
enum { SWEEPS = sizeof sweeps / sizeof *sweeps, OFFSETS = sizeof offsets / sizeof *offsets };
_Static_assert(SWEEPS == sizeof((Recording *)0)->blocked && OFFSETS <= 8, "Invalid replay camera mask");
static float sweep(int band, int offset, float station) {
  const float *edge = sweeps[band];
  float s = station - offsets[offset];
  return easeIn((s - edge[0]) / edge[1]) * easeIn((edge[2] - s) / edge[3]);
}
float railLead(const Recording *tape, float station) {
  for (int i = 0; i < SWEEPS; i++) {
    for (int k = 0; k < OFFSETS; k++) {
      if (tape->blocked[i] & (1u << k))
        continue;
      float t = sweep(i, k, station);
      if (t > 0)
        return 3.56f - 8.662f * t;
      break;
    }
  }
  return 3.56f;
}
void recordRide(Recording *tape, Race *r, float steer, uint8_t keys) {
  int tick = r->ticks;
  if (!tick)
    for (int i = 0; i < SWEEPS; i++)
      tape->blocked[i] = 0;
  if (r->phase == RIDING && tick < REPLAY_LIMIT) {
    if (tick % CHECKPOINT == 0)
      tape->state[tick / CHECKPOINT] = *r;
    tape->steer[tick] = steer;
    tape->buttons[tick] = keys;
    tape->length = tick + 1;
  }
  rideKeys(r, steer, keys);
  if (r->x < -1.19f)
    for (int i = 0; i < SWEEPS; i++)
      for (int k = 0; k < OFFSETS; k++)
        if (fabsf(3.56f - 8.662f * sweep(i, k, r->s)) < 2.47f)
          tape->blocked[i] |= 1u << k;
  if (r->ticks != tick && tick < REPLAY_LIMIT)
    tape->event[tick] = r->notice == 75 ? r->event : NONE;
}

bool playRide(const Recording *tape, Race *copy) {
  int tick = copy->ticks;
  if (tick >= tape->length || copy->phase != RIDING)
    return false;
  rideKeys(copy, tape->steer[tick], tape->buttons[tick]);
  return true;
}

void seekRide(const Recording *tape, Race *copy, int target, void (*trace)(const Race *)) {
  if (!tape->length)
    return;
  if (target < 0)
    target = 0;
  if (target > tape->length)
    target = tape->length;
  // 144 ticks cover the full 16 m tyre texture even at minimum
  // speed, plus every particle still in flight at the requested tick.
  int first = target > 144 ? (target - 144) / CHECKPOINT : 0;
  *copy = tape->state[first];
  if (trace && copy->ticks > 0 && copy->ticks == target - 144)
    trace(copy);
  while (copy->ticks < target && playRide(tape, copy)) {
    if (trace && copy->ticks >= target - 144)
      trace(copy);
  }
}

// An unattended title run takes its line from the same bends and
// traffic as a player. It exercises both slides and the tuck.
static void demonstrate(Race *r, Recording *tape) {
  if (r->mode == SLIDE_JAM) {
    showJam(r, tape);
    return;
  }
  if (inPack(r)) {
    // Leave a pocket of space before changing sides. Delay the slide
    // until the wheels are loaded enough to carry speed out of it.
    float line = .68f * tanhf(57 * curve(r->s + 9));
    float bend = curve(r->s + r->speed * .125f) * r->speed * r->speed;
    float stick = (.745f * bend + 8 * (line - r->x) - 2.054f * r->vx) / 10.4f;
    bool slide = r->drift ? r->drift <= 18 : fabsf(bend) > 10.12f && r->s >= r->awardAt;
    ride(r, stick, true, slide);
    return;
  }
  if (solo(r)) {
    int i = r->trial.gate;
    float signedTurn = curve(r->s + r->speed * .114f);
    float bend = signedTurn * r->speed * r->speed;
    float aim = r->mode == SLALOM && i < GATES ? gates[i].x : 1.733f * tanhf(48 * signedTurn);
    float effort = (r->mode == CRUISE ? .33f : .52f) * bend + 11 * (aim - r->x) - 1.41f * r->vx;
    bool sliding = fabsf(bend) > 9.3f && r->s >= r->awardAt;
    if (r->drift > 18)
      sliding = false;
    else if (r->drift > 0)
      sliding = true;
    ride(r, clamp(effort / 9.55f, -1, 1), true, sliding);
    return;
  }
  float aim = .36f + .72f * tanhf(54 * curve(r->s + 8));
  for (int j = 0; j < CARS && r->mode != HIGH_PASS; j++) {
    float gap = traffic(j, r->ticks) - r->s;
    if (gap > -8 && gap < 72)
      aim = -.92f * lane(j);
  }
  float bend = curve(r->s + r->speed * .114f) * r->speed * r->speed;
  float correction = (r->mode == PRO ? 1 : .745f) * bend + 6 * (aim - r->x) - 2.29f * r->vx;
  float steer = clamp(correction / 10, -1, 1);
  float threshold = r->mode == PRO ? 13 : r->mode == SQUALL ? 8.24f : 6.8f;
  bool brake = fabsf(bend) > threshold && r->speed > 21 && r->s >= r->awardAt;
  if (r->drift > 23)
    brake = false;
  else if (r->drift > 0)
    brake = true;
  if (tape)
    recordRide(tape, r, steer, riderKeys(true, brake));
  else
    ride(r, steer, true, brake);
}
void exhibition(Race *r) { demonstrate(r, NULL); }

#include "sprints.inc"
#include "cup.inc"

// Both advanced lessons are actual runs down the Open course. Capture
// the approach too, so that a retry has the correct line, traffic,
// momentum, slide history and rival at the handover.
int recordGuide(Recording *tape, int guide) {
  Race demo;
  if (guide == SLING_PASS) {
    // The actual Pack grid and the same control bits as a live run.
    // Mint's left shoulder opens just before the first right-hander.
    raceClass(&demo, PACK);
    for (int t = 0; t < 150 && demo.phase == RIDING; t++) {
      int steer = t >= 42 && t < 54 ? -1 : t >= 78 ? 1 : 0;
      uint8_t keys = riderKeys(true, t >= 84 && t < 108);
      recordRide(tape, &demo, steer, keys | (t < 42 ? PULL_IN : 0));
    }
    return 0;
  }
  if (slideLesson(guide)) {
    // Run the live exhibition line to the selected corner. The first
    // demonstration puts a hand down to the left. The right checks the
    // wheels using half pressure. Retain the roll-in for the countdown.
    int corner = guide == GLOVE_TURN ? 1 : 2;
    raceClass(&demo, SLIDE_JAM);
    while (demo.phase == RIDING && demo.jam.completed < corner)
      demonstrate(&demo, tape);
    int mark = demo.jam.approach[corner - 1] + 46;
    for (int i = 0; i < 24; i++)
      demonstrate(&demo, tape);
    return mark;
  }
  raceClass(&demo, OPEN);
  int mark = 0;
  float entry = guide == LEFT_PASS ? 831.8f : 942.6f;
  while (demo.phase == RIDING && demo.ticks < REPLAY_LIMIT) {
    demonstrate(&demo, tape);
    if (!mark && demo.s >= entry)
      mark = demo.ticks;
    if (guide == LEFT_PASS && demo.s >= FIRST_EXIT)
      break;
  }
  return mark;
}

void startDrill(Drill *d, const Recording *tape, int guide, int mark, void (*trace)(const Race *)) {
  if (!tape->length) {
    *d = (Drill){0};
    return;
  }
  // Starting from a result or the very end of its replay needs room
  // to change the outcome. A selected earlier tick is always honoured.
  if (mark >= tape->length)
    mark = tape->length - 4 * 60;
  if (mark < 0)
    mark = 0;
  int tries = d->tries + 1;
  *d = (Drill){.corner = slideLesson(guide) ? (guide == GLOVE_TURN ? 1 : 2) : d->corner,
               .cut = d->cut,
               .state = COUNTDOWN,
               .countdown = COUNT_IN,
               .guide = guide,
               .mark = mark,
               .tries = tries};
  seekRide(tape, &d->run, mark - COUNT_IN, trace);
}
bool drillStep(Drill *d, const Recording *tape, float steer, uint8_t keys) {
  Race *r = &d->run;
  if (d->state == COUNTDOWN) {
    // Near the start, hold the launch pose for the missing approach
    // frames. The first steerable tick is still exactly the chosen one.
    bool moved = d->countdown <= d->mark && playRide(tape, r);
    if (--d->countdown == 0)
      d->state = IN_CONTROL;
    return moved;
  }
  if (d->state != IN_CONTROL)
    return false;
  // Guided slides and passing practice use the same half-speed clock
  // as the example. A personal replay handover always runs in real time.
  if (halfSpeedGuide(d->guide)) {
    d->halfStep = !d->halfStep;
    if (d->halfStep)
      return false;
  }
  bool approaching = d->guide == LEFT_PASS && traffic(5, r->ticks) >= r->s - 2.382f;
  rideKeys(r, steer, keys);
  if (d->guide == SLING_PASS) {
    if (r->sling.swept & (1 << 3))
      d->state = COMPLETED;
    else if (r->phase != RIDING || r->sling.phase == WIDE_PASS || r->ticks >= 204 ||
             (r->ticks > 72 && (r->sling.phase == FREE_AIR || r->sling.rider != 3)))
      d->state = TRY_AGAIN;
    if (d->state != IN_CONTROL)
      d->settle = 12;
  } else if (d->corner && r->mode == SLIDE_JAM && r->jam.completed >= d->corner) {
    int k = d->corner - 1;
    bool style = !slideLesson(d->guide) || r->jam.exit[k].handDown == (d->guide == GLOVE_TURN);
    d->state = style && r->jam.split[k] ? COMPLETED : TRY_AGAIN;
    // Let a last steering correction die out. Carrying the exit line
    // into this card must not immediately restart it three seconds back.
    d->settle = 16;
  } else if (d->cut && r->mode == KNOCKOUT && (r->ko.safe >= d->cut || r->phase != RIDING)) {
    d->state = r->ko.safe >= d->cut ? COMPLETED : TRY_AGAIN;
    d->settle = 16;
  } else if (r->phase != RIDING) {
    d->state = r->phase == WON ? COMPLETED : TRY_AGAIN;
  } else if (d->guide == LEFT_PASS) {
    // The sixth car approaches in the right lane. The entire board
    // must pass on its left and the rider must stay on the road after it.
    if (approaching && traffic(5, r->ticks) < r->s - 2.382f)
      d->passedLeft = r->x < lane(5);
    if (r->s >= FIRST_EXIT)
      d->state = d->passedLeft ? COMPLETED : TRY_AGAIN;
  }
  return true;
}

// Put the rider on the same road and in the same traffic as the race.
// The second checkpoint starts in the path of car 3. The third is at
// the entrance to a sustained right turn with no traffic to distract.
static void checkpoint(Practice *p, Race *r, int lesson) {
  *p = (Practice){.lesson = lesson, .state = WAITING, .retries = p->retries};
  start(r);
  if (lesson == LESSON_DRAFT)
    return;
  bool pass = lesson == LESSON_CAR;
  r->s = pass ? 350 : 142;
  r->x = pass ? 1.725f : -.754f;
  r->ticks = pass ? 896 : 431;
  r->speed = r->peak = r->rivalSpeed = pass ? 16.5f : 21.3f;
  r->rival = r->s + 11;
  r->rivalX = pass ? -1.22f : 1.14f;
  r->blue.line = r->blue.wake = r->rivalX;
  r->blue.rolling = r->rival;
}
void practiceStart(Practice *p, Race *r) {
  *p = (Practice){0};
  checkpoint(p, r, LESSON_DRAFT);
}
static void retryLesson(Practice *p, int reason) {
  p->state = RESETTING;
  p->delay = 81;
  p->fault = reason;
  p->retries++;
}
static void lessonPassed(Practice *p) {
  p->state = PASSED;
  p->delay = 60;
}
bool practiceStep(Practice *p, Race *r, float steer, bool tuck, bool slide) {
  // Return true only for an actual simulation tick. Audio and rumble
  // cues must not repeat during a slow-motion interval or a retry.
  if (!p->lesson || p->state == READY_TO_RACE)
    return false;
  if (p->delay) {
    if (--p->delay)
      return false;
    if (p->state == PASSED && p->lesson == LESSON_SLIDE) {
      p->state = READY_TO_RACE;
      r->phase = WON;
    } else {
      checkpoint(p, r, p->lesson + (p->state == PASSED));
      p->neutral = p->lesson == LESSON_DRAFT ? tuck : fabsf(steer) > .181f || slide;
    }
    return false;
  }
  if (p->state == WAITING) {
    if (p->neutral) {
      if (!slide && !tuck && fabsf(steer) < .16f)
        p->neutral = false;
      return false;
    }
    bool begin = p->lesson == LESSON_DRAFT ? tuck && !slide
                 : p->lesson == LESSON_CAR ? steer < -.231f
                                           : steer > .241f && slide;
    if (!begin)
      return false;
    p->state = TRYING;
  }
  // Let the rider read the traffic and feel the narrow window for
  // straightening the trucks. The underlying board still runs at 60 Hz.
  int cadence = p->lesson == LESSON_SLIDE ? 3 : 2;
  if (p->elapsed++ % cadence && !(r->wasSliding && !slide))
    return false;
  bool releasing = r->wasSliding && !slide;
  ride(r, steer, tuck, slide);
  if (r->phase == SHOULDER)
    retryLesson(p, OUTSIDE);
  else if (r->phase == TRAFFIC)
    retryLesson(p, HIT_CAR);
  else if (p->lesson == LESSON_DRAFT) {
    if (r->credited)
      lessonPassed(p);
    else if (r->ticks >= 139)
      retryLesson(p, LOST_WAKE);
  } else if (p->lesson == LESSON_CAR) {
    if (traffic(2, r->ticks) < r->s - 2.39f)
      lessonPassed(p);
  } else {
    if (r->exits)
      lessonPassed(p);
    else if (releasing)
      retryLesson(p, tuck ? TOO_SOON : MISSED_TUCK);
    else if (r->drift > 45 || r->s > 177)
      retryLesson(p, TOO_LATE);
  }
  return true;
}
