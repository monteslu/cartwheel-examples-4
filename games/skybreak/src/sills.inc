// Portions of the current clear the two steps in the streambed. Follow
// individual sheets in free fall, starting and ending below the main flow.
// Offsets, widths and velocities are in the spring's horizontal frame.
typedef struct {
  float lip, side, width, speed, drift, descent, time;
} Spill;
static const Spill spills[] = {
    {5.71f, -.26f, .18f, 2.86f, 1.31f, .82f, .354f}, {5.54f, .123f, .29f, 2.17f, 1.34f, .21f, .381f},
    {2.68f, -.37f, .142f, 2.12f, .04f, .61f, .39f},  {2.77f, -.14f, .186f, 2.67f, .53f, .24f, .451f},
    {2.716f, .19f, .22f, 2.73f, .97f, .83f, .39f},   {2.83f, .41f, .107f, 3.13f, 1.22f, .47f, .46f},
};
enum { SPILLS = sizeof spills / sizeof *spills, JET = 23, FAN = 12 };
static void waterCell(uint16_t *idx, int *count, int q, int cols) {
  int n = *count;
  idx[n++] = q - cols - 1;
  idx[n++] = q - 1;
  idx[n++] = q - cols;
  idx[n++] = q - cols;
  idx[n++] = q - 1;
  idx[n++] = q;
  *count = n;
}
static void spillWater(P *pos, t3_vec4 *current, t3_vec4 *bottom, t3_vec2 *veil, uint16_t *idx, int *count,
                       int q) {
  for (int i = 0; i < SPILLS; i++) {
    Spill b = spills[i];
    // Start at the same advected coordinates as water still on the rock.
    float first = (7.65f - b.lip) * CHUTE / 10.45f;
    int at = (int)first * (LANES + 1);
    float start = current[at].z + (first - (int)first) * (current[at + LANES + 1].z - current[at].z);
    for (int j = 0; j <= JET; j++) {
      float progress = (float)j / JET;
      float t = b.time * progress;
      float x = b.lip - b.speed * t;
      float crown = 4 * progress * (1 - progress);
      for (int k = 0; k <= FAN; k++, q++) {
        float v = 2.f * k / FAN - 1;
        float chip = tuftField(3.88f * v + .59f * i, 4.6f * x);
        float fold = tuftField(1.73f * v + 7.53f * i, .84f * x);
        float spread = b.width * (1 + .7f * progress + .23f * chip);
        float z = runnel(b.lip) + b.side + b.drift * t + v * spread;
        float u = (z - runnel(x)) / fordWidth(x);
        float y = fordStage(b.lip) - .048f - b.descent * t - 4.905f * t * t;
        y += crown * (.079f * fold + .037f * chip - .122f * v * v);
        P point = waterPoint(x, z, y);
        pos[q] = point;
        current[q] = (t3_vec4){x, u, start + t, .61f + .23f * progress + .23f * fold};
        float slope = (b.descent + 9.81f * t) / b.speed;
        float twist = .19f * chip + .61f * v * crown;
        bottom[q] = (t3_vec4){slope, twist, cloudCover(point) * localLight(point), fold};
        veil[q] = (t3_vec2){v, 1 + crown};
        if (j && k)
          waterCell(idx, count, q, FAN + 1);
      }
    }
  }
}
