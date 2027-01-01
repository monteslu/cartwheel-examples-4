#include "race.h"
#include <math.h>

// A coastal descent with long sweepers and tighter, linked bends.
float road(float s) {
  return 18 * sinf(.017f * s + .38f) + 7.8f * sinf(.041f * s - 1.8f) + 5 * sinf(.029f * s + 1);
}
float grade(float s) { return -.102f * s + 1.65f * cosf(.033f * s); }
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

void raceClass(Race *r, int mode) {
  *r = (Race){.phase = RIDING,
              .mode = mode,
              .speed = 13,
              .peak = 13,
              .rival = 9,
              .rivalSpeed = 14.4f,
              .x = .94f,
              .rivalX = .63f,
              .side = 1};
}
void start(Race *r) { raceClass(r, OPEN); }
int coming(const Race *r, float *metres) {
  *metres = 1e5f;
  int nearest = -1;
  if (r->mode != CRUISE)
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
// The rival reads the bend and the oncoming cars from the road ahead.
// Their pace is independent of the player's progress.
static void opponent(Race *r) {
  float speed = r->rivalSpeed;
  float bend = curve(r->rival + speed * .524f);
  float target = .46f + 1.14f * tanhf(bend * 58);
  for (int i = 0; i < CARS; i++) {
    float distance = traffic(i, r->ticks) - r->rival;
    float t = easeIn((61 - distance) / 43) * easeIn((distance + 29) / 19);
    target += (-.756f * lane(i) - target) * t;
  }
  r->rivalX += clamp((target - r->rivalX) * .065f, -.068f, .068f);
  float limit = sqrtf((r->mode == PRO ? 11.48f : 9.87f) / fmaxf(.0001f, fabsf(bend)));
  float brake = clamp((speed - limit) * 1.54f, 0, 7);
  float gravity = 1.45f + 5 * (grade(r->rival) - grade(r->rival + 1));
  float drag = speed * speed * (r->mode == PRO ? .00189f : .00253f);
  r->rivalSpeed = clamp(speed + (gravity - drag - brake) / 60, 9, 34);
  r->rival += r->rivalSpeed / 60;
}
bool canRelease(const Race *r) {
  return r->drift >= 12 && r->drift <= 45 && r->s >= r->awardAt && r->entry > 14;
}
static void draft(Race *r, bool tuck, bool slide) {
  float gap = r->rival - r->s;
  float radius = .64f + .047f * gap;
  bool hit = tuck && !slide && gap > 1.22f && gap < 15 && fabsf(r->rivalX - r->x) < radius;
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
static void powerslide(Race *r, bool slide, bool tuck) {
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
      r->speed += saved;
      r->awardAt = r->s + 31;
      r->exits++;
      earn(r, EXIT, 150);
    }
    r->drift = 0;
  }
  r->wasSliding = slide;
  r->slide += (slide - r->slide) * .19f;
}

void ride(Race *r, float steer, bool tuck, bool slide) {
  if (r->phase != RIDING)
    return;
  r->ticks++;
  if (r->notice > 0)
    r->notice--;
  if (r->combo > 0)
    r->combo--;
  if (r->mode != CRUISE) {
    opponent(r);
    draft(r, tuck, slide);
  }
  r->steer += (clamp(steer, -1, 1) - r->steer) * .191f;
  r->lean += (r->steer - r->lean) * .118f;
  r->tuck += ((tuck && !slide) - r->tuck) * .156f;
  powerslide(r, slide, tuck);
  float v = r->speed;
  float gravity = 1.45f + 5 * (grade(r->s) - grade(r->s + 1));
  float drag = v * v * (.0053f - .0034f * r->tuck) * (1 - .61f * r->tow);
  float edge = easeIn((fabsf(r->x) - 3.286f) / .719f);
  r->penalty = edge;
  if (edge > .32f)
    r->brushed = 1;
  else if (r->brushed && edge == 0) {
    earn(r, SAVED, 35);
    r->brushed = 0;
  }
  float friction = 8 * r->slide + 5.58f * edge;
  r->speed = clamp(v + (gravity - drag - friction) / 60, 7, 34);
  if (r->peak < r->speed)
    r->peak = r->speed;
  float bend = curve(r->s) * v * v;
  float assist = r->mode == PRO ? 0 : r->mode == CRUISE ? .67f : .255f;
  float grip = 12.6f + 7.9f * r->slide;
  r->vx += (r->steer * grip - bend * (1 - assist) - r->vx * (2.87f + .62f * edge)) / 60;
  r->x += r->vx / 60;
  r->s += r->speed / 60;
  if (fabsf(r->x) > 4.018f) {
    if (r->mode == CRUISE) {
      r->x = copysignf(3.98f, r->x);
      r->vx = -r->vx * .48f;
      r->speed *= .885f;
    } else
      r->phase = SHOULDER;
  }
  if (r->mode != CRUISE) {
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
    // Avoid interpenetration in a shoulder-to-shoulder pass. A rider
    // already in front holds the line while the other yields space.
    float split = r->x - r->rivalX;
    if (fabsf(r->s - r->rival) < 1.13f && fabsf(split) < .871f)
      r->rivalX = clamp(r->x - copysignf(.871f, split), -3.26f, 3.26f);
  }
  if (r->phase == RIDING && (r->s >= FINISH || (r->mode != CRUISE && r->rival >= FINISH)))
    r->phase = r->mode == CRUISE || r->s >= r->rival ? WON : BEATEN;
}
// An unattended title run takes its line from the same bends and
// traffic as a player. It exercises both slides and the tuck.
void exhibition(Race *r) {
  float aim = .36f + .72f * tanhf(54 * curve(r->s + 8));
  for (int j = 0; j < CARS; j++) {
    float gap = traffic(j, r->ticks) - r->s;
    if (gap > -8 && gap < 72)
      aim = -.92f * lane(j);
  }
  float bend = curve(r->s + r->speed * .114f) * r->speed * r->speed;
  float correction = .745f * bend + 6 * (aim - r->x) - 2.29f * r->vx;
  float steer = clamp(correction / 10, -1, 1);
  bool brake = fabsf(bend) > 6.8f && r->speed > 21 && r->s >= r->awardAt;
  if (r->drift > 23)
    brake = false;
  else if (r->drift > 0)
    brake = true;
  ride(r, steer, true, brake);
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
