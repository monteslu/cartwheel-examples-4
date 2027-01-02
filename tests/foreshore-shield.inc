#include "ease.h"
#include "shield.inc"

static void shieldChecks(void) {
  // Across all seven cars and both shoulders, cross each rear axle
  // once. A wide pass leaves a dry shield. Looking toward the nearer
  // tyre exposes more of the visor than looking toward the verge.
  for (int i = 0; i < CARS; i++) {
    float side = copysignf(1, lane(i));
    Race r = {.mode = SQUALL, .phase = RIDING, .ticks = 270, .speed = 22};
    float previous = traffic(i, r.ticks - 1) + 1.33f;
    r.s = traffic(i, r.ticks) + 1.52f;
    freshGlass();
    r.x = lane(i) - side * 3.03f;
    catchSpray(&r, previous, 0);
    assert(shield.count == 0 && shield.splashes == 0);
    r.x = lane(i) - side * 1.54f;
    catchSpray(&r, previous, -side);
    int away = shield.count;
    freshGlass();
    catchSpray(&r, previous, side);
    assert(shield.splashes == 1 && shield.count > away * 2);
    assert(shield.hit * side > .9f);
    r.ticks++;
    previous = r.s;
    r.s += .36f;
    catchSpray(&r, previous, side);
    assert(shield.splashes == 1);
  }

  // A pinned drop adheres at rest and peels off under air braking.
  float rise[2] = {0};
  for (int brake = 0; brake < 2; ++brake) {
    freshGlass();
    hitGlass(330, 173, .78f, 0);
    Race r = {.mode = SQUALL, .ticks = 42, .speed = 25, .airBrake = brake};
    for (int k = 0; k < 17; ++k) {
      wetGlass(&r, 0, 0);
      r.ticks++;
    }
    rise[brake] = 173 - shield.drop[0].y;
  }
  assert(fabsf(rise[0]) < .01f && rise[1] > 12);

  static uint8_t field[GLASS_W * GLASS_H * 4], sample[sizeof field];
  for (int run = 0; run < 2; ++run) {
    freshGlass();
    Race r = {.mode = SQUALL, .speed = 29};
    for (r.ticks = 0; r.ticks < 375; ++r.ticks) {
      wetGlass(&r, sinf(.104f * r.ticks), cosf(.057f * r.ticks));
      assert(shield.count > 0 && shield.count <= MAX_BEADS);
      if (!(r.ticks % 10))
        paintGlass(field);
    }
    paintGlass(field);
    int covered = 0;
    for (int i = 3; i < (int)sizeof field; i += 4)
      covered += field[i] > 35;
    assert(covered > 40 && covered < GLASS_W * GLASS_H / 16);
    assert(shield.joins > 0 && !shield.dirty);
    if (!run)
      memcpy(sample, field, sizeof field);
    else
      assert(!memcmp(sample, field, sizeof field));
  }
}
