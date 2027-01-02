#pragma once
#include <math.h>
// The waterline is shared between the streamed mesh, the wheel
// sensors and the clock that tells the rider when to pull up.
static const float springStation = 103.4f;
static inline float fordEase(float t) {
  t = fminf(1, fmaxf(0, t));
  return t * t * (3 - 2 * t);
}
static inline float runnel(float x) {
  // Follow the joint in the bedrock, then carry the stream's horizontal
  // momentum over the lip. Nothing steers the water during free fall.
  float t = fmaxf(x, -2.8f);
  float fall = fmaxf(-x - 9.6f, 0);
  float swing = 1.59f * fordEase(fall / 6.3f) - 2.74f * fordEase((fall - 7) / 7.7f) +
                2.82f * fordEase((fall - 17) / 9.43f);
  return -.314f * t - .349f * sinf(.96f * t) + .12f * sinf(1.83f * t) + .075f * (x - t) + swing;
}
static inline float fordWidth(float x) {
  if (x < -2.8f) {
    float fall = fmaxf(0, -x - 9.6f);
    float stony = .48f * sinf(.83f * fall) + .29f * sinf(1.37f * fall) - .35f * cosf(.43f * fall);
    return .78355f + .086f * fminf(6.8f, -x - 2.8f) + .69f * stony * fordEase(fall * .51f);
  }
  float spread = .731f / (1 + .44f * x * x);
  float narrow = .151f * fordEase((x - 1.76f) * 1.16f);
  return .543f + spread - narrow + .068f * sinf(2.52f * x + .8f) + .076f * sinf(1.61f * x);
}
