// A smooth normal field in front of the eye. Larger beads can roll
// along the glass. The lens pass uses it to refract the resolved film
// before exposure. The source of an impact stays in the replay.
enum { VISOR_W = 480, VISOR_H = 270 };
static t3_texture *visor;
static int visorHits;
static void clearVisor(void) {
  // Neutral, even on the transparent side of a bilinear sample.
  uint8_t *p = visor->pixels;
  for (int i = 0; i < VISOR_W * VISOR_H; ++i, p += 4) {
    p[0] = p[1] = 128;
    p[2] = p[3] = 0;
  }
}
static void bead(float x, float y, float radius, float shape, float alpha, P sun) {
  if (alpha < .023f)
    return;
  int reach = (int)ceilf(1.8f * radius + 1);
  for (int j = (int)y - reach; j <= (int)y + reach; ++j)
    for (int i = (int)x - reach; i <= (int)x + reach; ++i) {
      if ((unsigned)i >= VISOR_W || (unsigned)j >= VISOR_H)
        continue;
      float v = (j + .5f - y) / radius;
      float u = (i + .5f - x) / radius + .084f * v * v * shape;
      v *= 1 + shape * .17f + v * .08f;
      float r2 = u * u + v * v;
      if (r2 >= 1.65f)
        continue;
      float edge = turnProgress((1.65f - r2) * .883f);
      float rim = turnProgress(r2 * 1.31f);
      float a = alpha * edge * (.52f + .48f * rim);
      uint8_t *p = (uint8_t *)visor->pixels + 4 * (j * VISOR_W + i);
      if (a * 255 <= p[3])
        continue;
      // Highlight from the sun on the outer cap, with a weaker
      // caustic on the opposite lip where the drop meets the glass.
      float tx = .69f * sun.x, ty = .69f * sun.y;
      float dx = u - tx, dy = v - ty;
      float highlight = expf(-10.6f * (dx * dx + dy * dy)) * (.55f + .42f * sun.z);
      float caustic = turnProgress((-u * sun.x - v * sun.y - .12f) * 1.24f) * rim;
      p[0] = (uint8_t)(128 + 96 * u);
      p[1] = (uint8_t)(128 + 96 * v);
      p[2] = (uint8_t)(255 * fminf(1, highlight + .39f * caustic));
      p[3] = (uint8_t)(255 * a);
    }
}
static void wetLens(bool helmet, P forward, P right, P up) {
  unsigned saved = seed;
  int count = 0;
  if (helmet && g.river.rain && g.phase == RACING) {
    P sun = PT(dot(day.direction, right), -dot(day.direction, up), dot(day.direction, forward));
    for (int i = 0; i < BURSTS; ++i) {
      Splash hit = g.river.spray[i];
      int age = g.tick - hit.tick;
      if (!hit.tick || age < 0 || age >= BEAD_LIFE)
        continue;
      if (!count++)
        clearVisor();
      seed = 0x6c9c59cdu ^ (unsigned)hit.tick * 0x8ee149d5u;
      float x = (rnd() + .161f * hit.side) * VISOR_W;
      float y = (.128f + .86f * rnd()) * VISOR_H;
      float radius = 2.1f + 5.4f * rnd();
      float mass = radius * radius * .019f;
      float life = .62f + .38f * rnd();
      float t = age / (BEAD_LIFE * life);
      float slip = mass * turnProgress((t - .136f) * 1.38f);
      float opacity = (.53f + .37f * rnd()) * sqrtf(hit.weight) * turnProgress(age * .33f) *
                      turnProgress((1 - t) * 1.83f);
      int drops = 3 + (int)(6 * rnd());
      for (int j = 0; j < drops; ++j) {
        float size = j ? .14f + .42f * rnd() : 1;
        float w = j ? (rnd() - .5f) * radius * 9.8f : 0;
        float h = j ? (rnd() - .5f) * radius * 6.7f : 0;
        float track = slip * size * size;
        float u = x + w + track * (.064f * (x - 240) - 16 * right.y);
        float v = y + h + track * (.038f * (y - 135) + 18 * up.y);
        // Keep the centre of the racing line legible behind the spray.
        float clear = turnProgress(hypotf(u - 240, 1.36f * (v - 137)) / 82);
        bead(u, v, radius * size, rnd() * 2 - 1, opacity * (.28f + .72f * clear), sun);
      }
    }
  }
  seed = saved;
  visorHits = count;
  if (count)
    visor->version++;
  cw_surface_set_float(lens->materials[0], "sbfilm", "splash", count ? 1 : 0);
}
