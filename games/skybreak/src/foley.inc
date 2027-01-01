// Suspension, loose grit and the freehub are independent of the wind bed.
// Synthesize the short mechanical transients once, then vary pitch and pan
// from the contact velocity. There is no asset IO in the physics loop.
enum { TYRES, HUB, GRIT, WHOOSH, PAWL, FOLEY_COUNT };
static cw_sound sounds[FOLEY_COUNT];
static void makeFoley(void) {
  enum { RATE = 24000, SAMPLES = RATE / 2 };
  static float pcm[SAMPLES];
  unsigned noise = 0x356f90c7u;
  for (int effect = 0; effect < FOLEY_COUNT; ++effect) {
    float bass = 0, air = 0, gravel = 0, ring = 0;
    for (int i = 0; i < SAMPLES; ++i) {
      float t = (float)i / RATE;
      noise ^= noise << 13;
      noise ^= noise >> 17;
      noise ^= noise << 5;
      float r = (float)(noise >> 8) / 8388608.f - 1;
      bass += .036f * (r - bass);
      air += .28f * (r - air);
      gravel *= .966f;
      if (r > .989f)
        gravel = r;
      float y = 0;
      switch (effect) {
      case PAWL: {
        // One shifter detent and its spring return.
        float bounce = fmaxf(0, t - .023f);
        float tick = (r - air) * (.72f * expf(-380 * t) + .38f * expf(-405 * bounce) * (bounce > 0));
        y = tick + .43f * sinf(4820 * t) * expf(-121 * t) + .29f * sinf(1670 * bounce) * expf(-128 * bounce);
        break;
      }
      case TYRES: {
        // Front tyre, rear tyre, then the frame ringing down.
        float back = fmaxf(0, t - .051f);
        y = .59f * expf(-29 * t) * sinf(416 * t - 94 * t * t) + .49f * expf(-26 * back) * sinf(335 * back);
        y += (air + .42f * r) * (.39f * expf(-51 * t) + .28f * expf(-50 * back) * (back > 0));
        break;
      }
      case HUB: {
        float u = fmodf(t, .017f);
        ring += .56f + .12f * r;
        y = (.5f * (r - air) + .31f * sinf(ring)) * expf(-650 * u) * expf(-14 * t);
        break;
      }
      case GRIT:
        y = (.45f * air + .65f * gravel * r) * sinf(6.283185f * t) * expf(-2.8f * t);
        break;
      case WHOOSH:
        y = (1.5f * bass + .21f * air) * sinf(6.283185f * t) * expf(-1.9f * t);
        break;
      }
      pcm[i] = y * fminf(1, t * 2000) * fminf(1, (.5f - t) * 65);
    }
    sounds[effect] = cw_sound_from_pcm(pcm, SAMPLES, 1, RATE, NULL);
  }
}
static void hitSound(int effect, float gain, float pitch, float pan) {
  cw_audio_play(sounds[effect], &(cw_play_desc){.volume = gain, .pitch = pitch, .pan = pan});
}
static void rideSound(float height, float oldBank, float oldGap, bool brake) {
  if (g.phase != RACING)
    return;
  float pan = .18f * tanhf(g.slide);
  float rate = .86f + .015f * g.speed;
  if (!height && g.height)
    hitSound(HUB, .35f, rate, pan);
  if (height && !g.height) {
    hitSound(TYRES, g.pumped ? .75f : .56f, .77f + .01f * g.speed, pan);
    hitSound(GRIT, .34f, rate, -pan);
  }
  if ((g.bankHeight > .32f && oldBank <= .32f) || (brake && g.tick % 24 == 1 && !g.height))
    hitSound(GRIT, .46f, rate, pan);
  if (g.driftTicks == 5 && brake)
    hitSound(GRIT, .57f, .73f, -pan);
  if (g.driftBoost == 42) {
    cw_input_rumble(0, .27f, .19f, 80);
    hitSound(WHOOSH, .48f, rate, pan);
  }
  if (g.sideways == 42)
    hitSound(GRIT, .67f, .75f, pan);
  if (g.whipNotice == 45 || g.pumped == 48 || (g.notice == 52 && g.result))
    hitSound(WHOOSH, .47f, rate, pan);
  if (g.flow && g.notice == 52 && g.streak) {
    hitSound(HUB, .52f, 1.25f + .09f * fminf(6, g.streak), pan);
    cw_input_rumble(0, .21f, .29f, 75);
  }
  if (g.cup && g.pass) {
    const Competitor *b = &g.pack[abs(g.pass) - 1];
    float side = b->x < g.x ? -.74f : .74f;
    hitSound(WHOOSH, g.passNotice == 56 ? .69f : .49f, g.pass > 0 ? .88f : 1.19f, side);
    hitSound(HUB, .4f, .83f + .09f * abs(g.pass), side);
    cw_input_rumble(0, side < 0 ? .22f : .09f, side > 0 ? .22f : .09f, 78);
  }
  if (!g.cup && !g.freeride && oldGap < 0 && g.s >= g.rival)
    hitSound(WHOOSH, g.passNotice ? .76f : .57f, .86f, rivalLine(g.rival, g.s) < g.x ? -.67f : .67f);
}
static void shutdownRide(void *u) {
  for (int i = 0; i < FOLEY_COUNT; ++i)
    cw_sound_free(sounds[i]);
  shutdownGame(u);
}
