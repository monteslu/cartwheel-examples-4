#pragma once
#include <math.h>

static inline float ease(float t) {
  t = fmaxf(0, fminf(1, t));
  return t * t * (3 - 2 * t);
}
