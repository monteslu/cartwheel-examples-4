// The ridge is continuous in Trail. A wheel can leave the ground under
// its own momentum at a convex crest. The point of contact on landing
// comes from the actual hill ahead, including its change in gradient.
typedef struct {
  float run, metres, down, forward;
  float line; // Lateral offset of an Open Ridge trajectory, zero on the centreline.
} Gradient;
static Gradient trailSlope(int k, float s) {
  float d = courseRun(k, s + .5f) - courseRun(k, s - .5f);
  float h = elevation(k, s - .5f) - elevation(k, s + .5f);
  float length = hypotf(d, h);
  return (Gradient){d, length, h / length, d / length, 0};
}
// On an offset curve, the horizontal arc between two stations is
// shorter by x times the angle turned. Use that arc for wheel travel
// and gravity, including the airborne prediction of the far landing.
static Gradient lineSlope(int k, float s, float x) {
  if (!x)
    return trailSlope(k, s);
  float a = s - .5f, b = s + .5f;
  float d = courseRun(k, b) - courseRun(k, a) - x * (courseHeading(k, b) - courseHeading(k, a));
  float h = elevation(k, a) - elevation(k, b) + raceRise(a, x) - raceRise(b, x);
  float length = hypotf(d, h);
  return (Gradient){d, length, h / length, d / length, x};
}
void startTrail(Ride *r) {
  r->trail = 1;
  Gradient g = trailSlope(r->route, r->s);
  r->bike.speed = 6.5f;
  r->fastest = r->guide.speed = r->bike.speed;
  r->speed = r->bike.speed / g.metres;
  r->rival = r->s + 5.2f / g.metres;
  r->rivalSpeed = r->speed;
}
static void followGround(Wheels *w, float *position, Gradient slope, float drive) {
  float speed = w->speed;
  w->speed = fmaxf(0, speed + (drive + 9.81f * slope.down) * (1.f / 60));
  *position += .5f * (w->speed + speed) * (1.f / 60) / slope.metres;
  w->pitch = 0;
}
// Integrate the flight in the vertical plane of the track. Acceleration
// due to gravity is independent of the variable station spacing. Return
// the closing speed normal to the hill when the tyres meet it.
static float stepTrail(Wheels *w, int k, float *position, Gradient slope, float drive, float hop) {
  const float dt = 1.f / 60;
  float s = *position;
  float impact = 0;
  float v = w->speed;
  if (!w->airTicks) {
    float pitch = atan2f(slope.down, slope.forward);
    Gradient exit = lineSlope(k, s + 1.15f / slope.metres, slope.line);
    float change = (atan2f(exit.down, exit.forward) - pitch) / 1.15f;
    // The fork absorbs small changes of slope. On a sharp drop the
    // surface cannot pull the bike back down, even without a hop.
    if (hop > 0 || v * v * change > 9.81f * slope.forward + 2.3f) {
      w->horizontal = fmaxf(.02f, v * slope.forward + hop * slope.down);
      w->vertical = -v * slope.down + hop * slope.forward;
    } else {
      followGround(w, position, slope, drive);
      return 0;
    }
  }
  // Ballistic motion. A two-stage estimate of the horizontal run
  // keeps the change of scale small even on the steeper traverses.
  float drag = 1.f / (1 + .0053f * v * dt);
  w->horizontal *= drag;
  w->vertical *= drag;
  float dx = w->horizontal * dt, ds = dx / slope.run;
  float run = courseRun(k, s + ds) - courseRun(k, s);
  if (slope.line)
    run -= slope.line * (courseHeading(k, s + ds) - courseHeading(k, s));
  if (run > .001f)
    ds *= dx / run;
  *position = s + ds;
  w->height += dt * (w->vertical - .5f * 9.81f * dt) + elevation(k, s) - elevation(k, *position);
  if (slope.line)
    w->height += raceRise(s, slope.line) - raceRise(*position, slope.line);
  w->vertical -= 9.81f * dt;
  ++w->airTicks;
  w->speed = hypotf(w->vertical, w->horizontal);
  Gradient landing = lineSlope(k, *position, slope.line);
  float normal = w->vertical * landing.forward + w->horizontal * landing.down;
  w->pitch = fminf(.6f, fmaxf(-.38f, atan2f(normal, fmaxf(1, w->speed))));
  if (w->height <= 0) {
    if (w->airTicks >= 6)
      impact = fmaxf(0, -normal);
    // A square landing loses energy in the fork. A slope matching
    // the angle of the bike lets it roll straight out of the jump.
    w->speed = fmaxf(0, w->horizontal * landing.forward - w->vertical * landing.down);
    w->height = w->horizontal = w->vertical = w->pitch = 0;
    w->airTicks = 0;
  }
  return impact;
}
// A trajectory depends on the grade under the landing tyres. Project
// the flight once at takeoff. Pedals and brakes cannot change its range
// after the wheels leave the ground. The bike can now follow the arc,
// then align with the approaching ground before the fork compresses.
static float rollTrail(Wheels *w, int k, float *s, Gradient slope, float drive,
                       float hop, bool deepFork, float traverse) {
  const Wheels before = *w;
  float station = *s;
  float impact = stepTrail(w, k, s, slope, drive, hop);
  if (!w->airTicks) {
    w->span = 0;
    return impact;
  }
  if (w->airTicks == 1) {
    w->takeoff = *s;
    Wheels arc = *w;
    float t = *s, clearance = arc.height;
    while (arc.airTicks && arc.airTicks < 360) {
      stepTrail(&arc, k, &t, lineSlope(k, t, slope.line), 0, 0);
      // When traversing the bank, rising ground can catch the
      // wheels immediately even on a convex section of the rut.
      if (deepFork && traverse && arc.airTicks == 2 &&
          arc.height + raceRise(t, slope.line) < raceRise(t, slope.line + traverse / 60))
        break;
      clearance = fmaxf(clearance, arc.height);
      ++w->span;
    }
    ++w->span;
    w->touchdown = t;
    // On Sun Bowl the gradient changes under both tyres. Let the
    // fork extend over a ripple, keeping steering and pedalling live.
    // A deliberate hop always releases the bike from the bank.
    if (deepFork && hop <= 0 && clearance < .086f) {
      *s = station;
      *w = before;
      followGround(w, s, slope, drive);
      return 0;
    }
  }
  float align = ease(w->airTicks, 0, 10) * ease(w->span - w->airTicks, 0, 22);
  w->pitch *= align;
  return 0;
}
// Look through a series of bends before committing to the next
// headwall. Estimate contact speed from the vertical radius. Leave
// enough distance to shift the rider back and feather both brakes.
static float approach(int k, float s, Gradient g) {
  float speed2 = 38 * 38, distance = 0;
  for (int j = 0; j < 8; j++) {
    float ahead = 1.7f + .112f * j * j;
    s += ahead / g.metres;
    Gradient next = trailSlope(k, s);
    float delta = g.forward * next.down - g.down * next.forward;
    if (delta > 0 && next.down > .55f) {
      float normal = 9.81f * next.forward * 1.09f + .8f;
      speed2 = fminf(speed2, fmaxf(45, normal * ahead / delta) + 6.45f * distance);
    }
    g = next;
    distance += ahead;
  }
  return sqrtf(speed2);
}
static float pedalDrive(float v, float down, bool pedal, bool brake) {
  // Wheel torque dominates at a walking pace. In higher gears limit
  // the drive by the power available to the rear wheel.
  float push = pedal && !brake ? fminf(3.4f, 6.23f / fmaxf(1, v)) * (1 - ease(v, 13, 18)) : 0;
  if (pedal && !brake && v < 3.2f)
    push = fmaxf(push, (2.83f - 9.81f * down) * (1 - ease(v, 1.2f, 3.2f)));
  return push;
}
static float trailDrive(const Ride *, Gradient, bool, bool, float);
static float separation(const Ride *r);
#include "rain.inc"
#include "breakaway.inc"
#include "riverrun.inc"
#include "speedtrap.inc"
static float pumpLanding(float normalSpeed) { return fminf(.89f, normalSpeed * .19f); }
#include "fourcross.inc"
static void guideTrail(Ride *r, float travel) {
  int k = r->route;
  float s = r->rival;
  Gradient g = lineSlope(k, s, r->river.open ? r->duel.line : 0);
  float lead = hypotf(courseRun(k, s) - courseRun(k, r->s), elevation(k, s) - elevation(k, r->s));
  if (s < r->s)
    lead = -lead;
  float target = 5.15f + .097f * r->bike.speed + .46f * sinf(s * .049f);
  // Come in tight before the first launch. The lead bike starts
  // accelerating down the far slope while the player is still climbing.
  if (k == CROWNLINE)
    target -= 1.86f * ease(s, 8, 28) * (1 - ease(s, 47, 64));
  if (k == CROWNLINE)
    target += 4.4f * ease(s, 524, 534) * (1 - ease(s, 550, 562));
  // Leave space to brake on the high-gradient routes.
  if (k == NARROWS || k == VERTIGO || k == CATHEDRAL || k == ICEFALL)
    target += 2.25f + .093f * r->bike.speed;
  // Set a pace a few bike lengths ahead. Lift off and wait in
  // response to braking. Always ride up and over the same terrain.
  float desired = fminf(travel, r->bike.speed) + 1.16f * (target - lead);
  float wanted = fminf(approach(k, s, g), fmaxf(0, desired));
  float change = fminf(6.5f, fmaxf(-9.8f, 3.5f * (wanted - r->guide.speed)));
  // Starting on a steep descent can add more speed than pedalling.
  // Look a second ahead and let the lead rider release the brake as
  // the gap closes. Do not cap the acceleration below gravity here.
  float closing = r->bike.speed - r->guide.speed;
  float risk = ease(4.4f - lead + 1.04f * closing, .1f, 2.85f);
  float driveOut = fminf(11.88f, 3.5f * closing + 2.84f * (5.3f - lead) + 9.81f * fmaxf(0, g.down));
  change += risk * fmaxf(0, driveOut - change);
  // Hop the first crest at low speed. Further down, show the line
  // from the last shoulder above the platforms into the chute. Let a
  // natural takeoff from the preceding shelf carry over the first lip.
  float hop = 0;
  if (k == CROWNLINE && r->guide.speed > 7.2f && s >= 42.5f && s - r->rivalSpeed / 60 < 42.5f)
    hop = (inBowl(r, s) ? 6.6f : 4.4f) * g.forward *
          (1 - .65f * ease(r->guide.speed, 14.5f, 18.5f));
  if (k == CROWNLINE && !r->guide.airTicks && s > 526 && s < 556) {
    static const float lip[] = {526.12f, 534.74f, 554.84f};
    for (int i = 0; i < 3; ++i)
      if (s >= lip[i] && s - r->rivalSpeed / 60 < lip[i])
        hop = (i ? 3.84f : 3.27f) * g.forward * ease(r->guide.speed, 2.5f, 6.2f);
  }
  float drive = (r->duel.time || r->river.active) ? chasePace(r, g) : change - 9.81f * g.down;
  bool bowl = inBowl(r, s);
  // On Enduro, watch Red unweight the bike on the approach, then
  // drive both wheels down the reverse slope. Use the same return as
  // the player's pump, provided the landing is clear of a turn.
  bool press = wholeRidge(r) && r->guide.airTicks >= 24 && r->guide.span - r->guide.airTicks <= 8 &&
               fabsf(r->duel.rate) < 2.1f;
  float impact = rollTrail(&r->guide, k, &r->rival, g, drive, hop, bowl, 0);
  if (r->river.redPump)
    --r->river.redPump;
  // Red loads the landing below the first crest. The fork can
  // return energy only when the bike is pointing down the hill.
  bool launch = bowl && r->guide.takeoff > 40 && r->guide.takeoff < 46 && fabsf(r->duel.rate) < 2.6f;
  if (impact > 0 && (launch || press)) {
    r->guide.speed += pumpLanding(impact);
    r->river.redPump = 18;
  }
  r->rivalSpeed = 60 * (r->rival - s);
  float pedal = 1 - ease(g.down, .024f, .43f);
  if ((r->river.rain || r->river.open) && (r->guide.speed > 12.4f || r->guide.airTicks)) {
    float level = 3.14159265f * floorf(r->rivalCrank / 3.14159265f + .5f);
    r->rivalCrank += .107f * (level - r->rivalCrank);
  } else if (!r->guide.airTicks)
    r->rivalCrank += fminf(.153f, .013f * r->guide.speed) * pedal;
}
// Rear-brake slides use the tyre's velocity in metres per second.
// The front contact still follows the rider's input. A locked rear
// carries lateral momentum, even after the lever comes back out.
static void releaseSlide(Ride *r) {
  r->driftTicks = r->driftCatch = 0;
  r->skidRun = 0;
}
static void trailSlide(Ride *r, float steer, bool brake, bool offGround) {
  Wheels *w = &r->bike;
  if (r->driftBoost)
    --r->driftBoost;
  if (r->skidTime)
    --r->skidTime;
  if (offGround || r->sideways || r->rear || r->frontLift || w->speed < 4.4f) {
    releaseSlide(r);
    r->drift = offGround ? 0 : .68f * r->drift;
  } else if (brake && fabsf(steer) > .45f && (w->speed >= 6.8f || r->driftTicks)) {
    if (r->drift * steer < 0)
      releaseSlide(r);
    float load = .66f + .34f * ease(w->speed, 5, 14);
    r->drift += (steer * load - r->drift) * .159f;
    r->driftTicks++;
    if (r->driftTicks >= SLIDE_LOAD && fabsf(r->drift) > .49f && r->skidRun >= 1.85f)
      r->driftCatch = SLIDE_CATCH;
  } else {
    if (!brake && r->driftCatch && r->drift * steer < -.104f) {
      // Recover a fraction of the sideways velocity and let the
      // rider pump the fork on the bank as the wheels straighten.
      float bank = ease(r->bankHeight, .032f, .47f);
      float slip = r->slide * r->slide;
      float store = slip * .73f + bank * 3.27f;
      w->speed = sqrtf(w->speed * w->speed + store);
      r->forkVelocity -= .36f + .26f * bank;
      r->slide *= .38f;
      // Reverse the turn and catch again inside two seconds
      // to add to the same distance. Exclude any time rolling
      // straight, airborne or waiting to catch on the countersteer.
      int side = r->drift > 0 ? 1 : -1;
      if (!r->skidTime || side == r->skidSide) {
        r->skidCount = 0;
        r->skidChain = 0;
      }
      r->skidCount++;
      r->skidChain += r->skidRun;
      r->skidTime = SLIDE_LINK;
      r->skidSide = side;
      r->bestSkid = fmaxf(r->bestSkid, r->skidChain);
      r->driftBoost = SLIDE_REPORT;
      r->drifts++;
      releaseSlide(r);
    }
    if (r->driftCatch)
      --r->driftCatch;
    if (!r->driftCatch)
      releaseSlide(r);
    r->drift *= r->driftCatch ? .933f : .73f;
  }
  if (fabsf(r->drift) < .004f)
    r->drift = 0;
}
// Roll off speed into tight bends. A tuck trades the extra grip and
// visibility for a lower drag area and a later braking point.
static float trailDrive(const Ride *r, Gradient g, bool pedal, bool brake, float rough) {
  int k = r->route;
  float v = r->bike.speed;
  if (r->river.open)
    return ridgeDrive(r, g, pedal, brake);
  if (r->river.rain)
    return rainDrive(r, g, pedal, brake, rough);
  if (r->trap.id)
    return trapDrive(r, g, pedal, brake, rough);
  float look = 1 + r->speed * .47f;
  float bend = fabsf(courseHeading(k, r->s + look) - courseHeading(k, r->s));
  float curve = bend / (look * g.metres);
  float limit = 21.6f - 10.4f * ease(curve, .012f, .082f) + 3.8f * r->tuck;
  float trim = 9.25f * ease(v - limit, -2.6f, 2.7f);
  float push = pedalDrive(v, g.down, pedal, brake);
  float drag = v * v * (.0047f - .0018f * r->tuck);
  float rolling = g.forward * (.21f + .48f * rough) + rough * .0041f * v * v + .23f * fabsf(r->slide);
  float entry = approach(k, r->s, g);
  // Scrub excess speed before leaving the bank. The takeoff above
  // the river has a short backslope, followed by a much steeper step.
  if (k == CROWNLINE && r->s < 44) {
    float reach = fmaxf(0, courseRun(k, 42) - courseRun(k, r->s));
    entry = fminf(entry, sqrtf(12.62f * 12.62f + 8.65f * reach));
  }
  float control = (v - entry) * 4;
  // A rear lock leaves the front tyre free to steer. Both
  // brakes come back on as the bars return to centre.
  float slip = fabsf(r->drift);
  // Squeezing the lever for longer than a second progressively
  // applies the front brake too, even while turning downhill.
  float rearOnly = 1 - ease(r->driftTicks, 54, 103);
  float braking = brake ? 12.7f - 7.39f * slip * rearOnly : 0;
  float roll = push - rolling - drag - fmaxf(trim, braking);
  return fminf(roll, fmaxf(-5.7f, -control) - 9.81f * g.down);
}
// A bend rotates the local frame under both tyres. In Direct steering
// the rider must lean into it. The gradient determines horizontal speed.
// Limit the share that reaches the bars on a pitched or banked surface.
static float cornerLoad(const Ride *r, Gradient slope) {
  float step = fmaxf(.54f, .132f * r->speed);
  float angle = courseHeading(r->route, r->s + step) - courseHeading(r->route, r->s - step);
  float yaw = angle * r->speed / (2 * step);
  float velocity = r->bike.airTicks ? r->bike.horizontal : r->bike.speed * slope.forward;
  return 13.5f * tanhf(yaw * velocity / 19.f);
}
#include "manual.inc"
#include "skim.inc"
#include "sweep.inc"
#include "berm.inc"
#include "transfer.inc"
#include "edge.inc"
#include "braketap.inc"
#include "catch.inc"
#include "shoulders.inc"
// Use the time to actual wheel contact from rollTrail. A short ripple
// under the tyres or the last few feet of a long fall cannot start a flip.
// The same Up tap calls for a duel when the tyres are on the ground.
bool trailFlipWindow(const Ride *r) {
  const Wheels *w = &r->bike;
  return r->phase == RACING && r->trail && !r->scope && !r->flip && !r->rear && !r->tap.stage && !r->hands.stage && !r->sideways &&
         (!r->jump.id || (r->jump.launch && !r->jump.landing)) && w->airTicks > 0 && w->airTicks <= 28 &&
         w->span - w->airTicks >= 68 && r->lift > 0 && r->peakKick < .15f;
}
bool startTrailFlip(Ride *r, float steer) {
  if (!trailFlipWindow(r))
    return false;
  r->turns = 1;
  r->second = r->third = r->extended = 0;
  r->flipStart = r->tick;
  r->flipStation = r->s;
  r->flip = r->bike.span - r->bike.airTicks;
  r->offAxis = steer < -.42f ? -1 : steer > .42f ? 1 : 0;
  r->spot = r->flipNotice = 0;
  r->kick = r->peakKick = 0;
  return true;
}

static void rideTrail(Ride *r, float steer, bool pedal, bool brake, bool jump) {
  int k = r->route, uphill = bankSide(k);
  float s = r->s, approachX = r->x, entrySpeed = r->bike.speed;
  bool meadow = r->river.open;
  Gradient slope = lineSlope(k, s, meadow ? r->x : 0);
  Wheels *w = &r->bike;
  if (r->pumped)
    --r->pumped;
  if (r->landing)
    --r->landing;
  if (r->linked)
    --r->linked;
  unsigned moves = 0;
  bool air = w->airTicks > 0;
  if (r->flipNotice)
    --r->flipNotice;
  if (r->flip) {
    // Leaning into the first quarter sets the axis. Once inverted,
    // the rider can line the wheels up with a turning landing again.
    if ((r->tick - r->flipStart) * 4 <= r->flip)
      steer = 0;
    r->holdJump = false;
  }
  if (r->rear)
    jump = false;
  if (r->whipNotice)
    --r->whipNotice;
  if (r->sideways)
    --r->sideways;
  if (meadow) {
    releaseGrips(r, brake);
    if (r->hands.reach) {
      steer = 0;
      brake = jump = false;
      r->holdJump = r->pulling = 0;
    }
  }
  if (air) {
    if (meadow)
      rotateDown(r, brake, pedal, steer);
    // Flick the rear wheel with the rear brake and bars. Steering
    // now twists the frame under the hips, leaving flight unchanged.
    float target = brake && !r->flip ? steer : 0;
    r->kick += (target - r->kick) * (target * r->kick < 0 ? .169f : .098f);
    r->peakKick = fmaxf(r->peakKick, fabsf(r->kick));
    if (brake)
      steer = 0;
  } else {
    r->kick *= .74f;
    if (fabsf(r->kick) < .005f || jump)
      r->kick = 0;
    r->peakKick = 0;
  }
  trailSlide(r, steer, brake, air || (jump && !brake));
  float tuck = r->crouch && !brake && !air && !r->rear ? 1 : 0;
  r->tuck += (tuck - r->tuck) * .11f;
  r->lean += (steer - r->lean) * .129f;
  // Once the gearing runs out the freehub takes over. Settle the
  // feet onto level cranks instead of spinning through the descent.
  if (w->speed > 17.7f || (r->crouch && w->speed > 12.4f) || air) {
    float level = 3.14159265f * floorf(r->crank / 3.14159265f + .5f);
    r->crank += .107f * (level - r->crank);
  } else if (pedal && !brake && !r->rear)
    r->crank += fminf(.156f, .015f * w->speed);
  // With assist a neutral stick follows the rut. Either setting can
  // leave it, including onto the slope above or over the outer edge.
  float fork = outsideLine(k, s);
  float lane = ease(-fork, .8f, 2.2f) * ease(-r->x, 1.28f, 2.14f);
  float follow = lane * outsideLine(k, s + .35f * r->speed);
  float offset = uphill * r->x;
  float bank = ease(offset, .96f, 1.67f);
  float face = 10 * (bankRise(s, offset + .05f) - bankRise(s, offset - .05f));
  float grip = ease(w->speed, .04f, 2.1f);
  float slide;
  steer *= 1 - .42f * r->frontLift;
  if (meadow) {
    // Keep a chosen line when the stick returns to neutral. A light
    // uphill correction holds the traverse. A steep bank releases
    // the rider back onto the grass in either steering mode.
    face = 10 * (raceRise(s, offset + .05f) - raceRise(s, offset - .05f));
    bank = ease(fabsf(offset), 1.55f, 4.9f);
    slide = steer * (25.f - 2.13f * r->tuck) - (r->direct ? .72f * cornerLoad(r, slope) : 0);
    if (wholeRidge(r)) {
      // Ease the leverage back as two bike widths of grass give way
      // to the hard line. Assisted steering settles into the rut on
      // neutral. Neither mode steers the bike in the air.
      float narrow = 1 - ridgeMeadow(s);
      float tread = r->direct ? steer * (18.6f - 2.9f * r->tuck) - .65f * cornerLoad(r, slope)
                              : steer * 16.4f - (1 - ease(fabsf(steer), 0, .86f)) * 14 * r->x;
      slide += narrow * (tread - slide);
      bank += narrow * (ease(offset, .96f, 1.67f) - bank);
    }
  } else if (r->direct) {
    float corner = cornerLoad(r, slope);
    float lever = 17.4f - 3.7f * r->tuck;
    slide = steer * lever - corner;
  } else {
    slide = steer * 16.4f + (1 - ease(fabsf(steer), 0, .86f)) * 17 * (follow - r->x);
  }
  float lock = fabsf(r->drift);
  if (r->river.rain)
    slide *= .96f - .27f * rainWater(s, r->x);
  slide *= 1 - .29f * lock;
  slide -= uphill * bank * 9.81f * face;
  if (meadow)
    slide -= 26 * fmaxf(0, offset - (raceRim(s, 1) - .92f));
  else
    slide -= uphill * 52 * fmaxf(0, offset - fminf(2.17f, edge(k, s) - .43f));
  float damp = air ? 1.9f : brake ? 5.53f : 4.15f;
  damp *= 1 - .51f * lock;
  if (air && (r->transfer.flight || meadow)) {
    // In flight a rider can trim the line, but can't steer on the bank
    // or be pulled back to the rut by a tyre that's off the ground.
    r->slide += (1.48f * steer - .71f * r->slide) / 60;
  } else
    r->slide += ((air ? .22f : grip) * slide - damp * r->slide) / 60;
  if (!air && !grip)
    r->slide = 0;
  r->x += r->slide / 60;
  float rise = bankRise(s, uphill * r->x);
  if (meadow) {
    // A diagonal carve trades kinetic energy for height. In flight,
    // rising ground comes up to meet the wheels, with no extra work.
    rise = raceRise(s, r->x);
    float climb = rise - raceRise(s, approachX);
    if (air)
      w->height -= climb;
    else
      w->speed = sqrtf(fmaxf(0, w->speed * w->speed - 19.62f * climb));
    slope = lineSlope(k, s, r->x);
  } else if (bank > 0 && !air)
    w->speed = sqrtf(fmaxf(0, w->speed * w->speed - 19.62f * (rise - bankRise(s, offset))));
  bool launch = jump && (r->crouch || r->berm.ready) && !brake && lock <= .08f && uphill * steer < .18f &&
                canTransfer(r) && rise >= .2f && uphill * r->slide < .84f;
  pumpBerm(r, rise, uphill * steer, air || brake || jump || r->rear || lock > .08f);
  float rough = ease(fminf(fabsf(r->x), fabsf(r->x - fork)), .42f, 1.4f);
  float drive = trailDrive(r, slope, pedal && !r->rear, brake, rough);
  if (r->four.active)
    drive = slipstream(r, drive, brake);
  else if (r->duel.time || r->river.active)
    drive = pursue(r, drive, brake);
  // Load the rear tyre against the concave side of the lip. On a
  // fast approach the fork is already unloading as the rider rises.
  float pop = 2.69f;
  if (k == CROWNLINE)
    pop *= 1 + .43f * spurTurn(s, 42, 8) * (1 - .86f * ease(w->speed, 11, 15));
  float hop = jump && !air && !brake ? pop * slope.forward * ease(w->speed, .85f, 5.4f) : 0;
  if (launch)
    hop = transferOff(r, rise, face);
  if (!air) {
    r->takeoff = s;
    r->takeoffRun = courseRun(k, s);
  }
  int span = w->span;
  float impact = rollTrail(w, k, &r->s, slope, drive, hop, inBowl(r, s),
                           r->slide);
  r->contactSpeed = impact;
  r->speed = (r->s - s) * 60;
  float distance = (r->s - s) * slope.metres;
  if (!air && w->airTicks) {
    if (meadow) {
      r->tap = (BrakeTap){.held = brake, .landed = r->tap.landed};
      r->hands.stage = r->hands.full = 0;
    }
    r->drift = 0;
    releaseSlide(r);
  } else if (brake && r->driftTicks && !air) {
    r->skidRun += distance * ease(fabsf(r->drift), .065f, .62f);
  }
  bool cleanTouch = false;
  int entry = MANUAL;
  // The flight solver measures from the centre line. Draw the bike
  // relative to the bank under it until it has crossed the slope.
  r->height = w->height;
  if (!meadow && r->transfer.flight && w->airTicks)
    r->height = fmaxf(.001f, w->height - bankRise(r->s, uphill * r->x));
  r->lift = 0;
  if (w->airTicks) {
    Gradient exit = lineSlope(k, r->s, slope.line);
    r->lift = w->vertical * exit.forward + w->horizontal * exit.down;
    if (r->tap.pitch)
      r->tap.pitch = fminf(r->tap.pitch, .27f * ease(r->height, 0, .38f));
  }
  bool noHander = meadow && air && !w->airTicks &&
                  landNoHander(r, impact, fabsf(r->kick) < .21f && !brake);
  if (impact > 0) {
    float metres = courseRun(k, r->s) - r->takeoffRun;
    if (metres > 1.8f) {
      r->jumps++;
      r->lastJump = metres;
      r->longestJump = fmaxf(r->longestJump, metres);
      r->landing = 44;
      bool flip = r->flip != 0;
      bool caught = fabsf(r->kick) < .21f && (!flip || r->spot == 1);
      cleanTouch = caught;
      if (flip) {
        r->flipNotice = 54;
        if (caught)
          r->flips += r->turns;
        else {
          // A flat landing bottoms the suspension. The speed loss
          // replaces the boost, and the next clean jump starts a chain.
          w->speed *= r->spot == -1 ? .78f : .7f;
          r->forkVelocity += r->spot == -1 ? 1.1f : 2.2f;
        }
      }
      bool whipped = caught && r->peakKick > .72f;
      bool loaded = caught && r->pumpReady && fabsf(r->slide) < 2.6f;
      // Count exactly those flights that showed the timing bar.
      // A ripple under the tyres should leave the streak intact.
      if (span >= TRICK_FLIGHT) {
        if (whipped)
          moves |= 1u << SWEEP_WHIP;
        if (loaded)
          moves |= 1u << SWEEP_PUMP;
        r->streak = (whipped || loaded || noHander || (flip && caught)) ? r->streak + 1 : 0;
        if (r->streak > r->longest)
          r->longest = r->streak;
        r->linked = r->streak >= 2 ? 82 : 0;
      }
      if (!caught) {
        w->speed *= 1 - .23f * r->kick * r->kick;
        r->sideways = 42;
        r->kick *= .22f;
      } else if (whipped) {
        ++r->whips;
        r->whipNotice = 45;
      }
      entry = whipped ? (loaded ? WHIP_PUMP : WHIP) : loaded ? PUMP : MANUAL;
      if (loaded) {
        w->speed += pumpLanding(impact);
        r->pumped = 48;
        ++r->pumps;
      }
    }
    r->forkVelocity += fminf(4, .42f * impact) * (1 - .83f * ease(r->frontLift, .045f, .27f));
  }
  if (meadow && air && !w->airTicks)
    catchTap(r, impact, cleanTouch, brake);
  if (!w->airTicks) {
    r->flip = 0;
    r->pumpReady = 0;
  }
  trailManual(r, slope, brake, impact > 0, distance);
  if (impact > 0 && r->rear)
    r->manualEntry = entry;
  float load = !w->airTicks ? r->brakePull * .056f * grip : 0;
  if (r->berm.load)
    load += .035f * r->berm.load / BERM_PRESS;
  r->forkVelocity += (237 * (load - r->compression) - 19 * r->forkVelocity) / 60;
  r->compression = fminf(.148f, fmaxf(-.022f, r->compression + r->forkVelocity / 60));
  float rim = meadow ? raceRim(r->s, 1) : edge(k, r->s);
  if (uphill * r->x > rim) {
    r->x = uphill * rim;
    r->slide = uphill * fminf(0, uphill * r->slide);
  }
  r->bankHeight = meadow ? raceRise(r->s, r->x) : bankRise(r->s, uphill * r->x);
  float roll = air ? 0 : uphill * atanf(face) * bank;
  r->bankRoll += .14f * (roll - r->bankRoll);
  settleRider(r, slope, impact);
  r->marker = 1 + (int)(r->s / 45);
  float red = r->rival;
  if (!r->trap.id && !r->four.active)
    guideTrail(r, 60 * distance);
  float clearance = dropRim(r, r->s) + uphill * r->x;
  if ((clearance < 0 && !w->airTicks) || (meadow && clearance < -1.25f))
    r->phase = FALL;
  else if (r->s >= length(k) && !wholeRidge(r))
    r->phase = FIRST;
  if (r->trap.id) {
    crossBeam(r, s, approachX, entrySpeed);
    r->fastest = fmaxf(r->fastest, w->speed);
    return;
  }
  if (!meadow)
    crossNotch(r, s, approachX, air, cleanTouch);
  rideOut(r, uphill * steer, brake, cleanTouch);
  skimFord(r, brake);
  runEdge(r, distance, uphill * steer, clearance,
          air || w->airTicks || brake || jump || r->rear || r->washout || lock > .08f);
  r->fastest = fmaxf(r->fastest, w->speed);
  if (r->four.active)
    runFourCross(r, s, approachX);
  else
    chaseLine(r);
  if (r->river.rain)
    soakKit(r);
  if (r->river.active && !r->four.active)
    finishRiver(r, s, red);
  sweepTrail(r, moves);
}
