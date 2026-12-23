// A tiny pizzicato band. One 16th note per eight ticks. All samples are mono.
static cw_sound notes[8];
static void instruments(void) {
  static float pcm[19200];
  unsigned seed = 42;
  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < 19200; j++) {
      float t = j / 48000.f;
      float phase = 6.283185f * 220 * t;
      seed = seed * 1664525u + 1013904223u;
      float noise = ((seed >> 12) / 524288.f - 1);
      float v;
      switch (i) {
      case 0:
        v = sinf(phase) + .4f * sinf(2.01f * phase) + .24f * sinf(3 * phase);
        break;
      case 1:
        v = sinf(phase * .5f) + .25f * sinf(phase);
        break;
      case 2:
        v = sinf(phase * .27f + 7 * (1 - expf(-t * 41)));
        break;
      case 3:
        v = noise * .6f + sinf(phase * .84f) * .38f;
        break;
      case 4:
        v = sinf(phase * (1.9f - t * 2)) + .43f * sinf(phase * 4.3f);
        break;
      case 7:
        // Rubber chicken squeak.
        v = tanhf(2.3f * sinf(6.283185f * (530 * t + 1120 * t * t) + 2.6f * sinf(83 * t)));
        break;
      case 6:
        // Rubber cup releasing with a fast upward pitch sweep.
        v = sinf(6.283185f * (88 * t + 2050 * t * t)) + .21f * sinf(phase * 2);
        break;
      default:
        v = noise * sinf(phase * (.4f + t)) * .4f;
        break;
      }
      pcm[j] = v * .58f * fminf(t * 600, 1) *
               expf(-t * (i == 5   ? 64
                          : i == 3 ? 33
                                   : 13)) *
               fminf(1, (19200 - j) * .004f);
    }
    notes[i] =
        cw_sound_from_pcm(pcm, 19200, 1, 48000, &(cw_sound_desc){.mode = CW_SOUND_SAMPLE, .max_voices = 6});
  }
}
static void play(int i, int semis, float v, bool music) {
  cw_audio_play(notes[i], &(cw_play_desc){.volume = v,
                                          .pitch = powf(2, semis / 12.f),
                                          .bus = music ? cw_shell_music_bus() : cw_shell_sfx_bus()});
}
static void score(void) {
  static const int root[] = {0, 0, -5, -2, -4, -4, -5, -2};
  static const int tune[] = {12, -1, 15, 19, 17, 15, -1, 12, 10, 12, -1, 15, 10, -1, 7,  -1,
                             15, 17, 19, -1, 22, 19, 17, 15, 12, -1, 10, 7,  10, 12, -1, -1};
  if (!(g.tick % 8)) {
    int j = g.tick / 8, n = j % 16, b = root[j / 16 % 8];
    if (!(n % 4)) {
      play(1, b - 5, .33f, true);
      play(2, 0, .24f, true);
    }
    if (n % 8 == 4)
      play(3, 1, .17f, true);
    if (n % 4 == 2)
      play(5, 4, .16f, true);
    if (tune[j % 32] >= 0)
      play(0, b + tune[j % 32] - 5, .13f, true);
    if (g.mode == FIGHT && n % 2)
      play(1, b + (n % 4 == 1 ? 7 : 12), .13f, true);
  }
  if (g.mode == FIGHT)
    for (int i = 0; i < 3; i++)
      if (g.u[i].kind == GOOSE && g.u[i].lunge == 6 && g.u[i].hp)
        play(6, 1, .44f, false);
  if (g.mode == FIGHT)
    for (int i = 3; i < 6; i++) {
      if (g.u[i].lunge != 13)
        continue;
      if (g.u[i].kind == DOG)
        play(7, 2, .27f, false);
      if (g.u[i].kind == TRUCK) {
        play(2, -4, .52f, false);
        play(3, -9, .37f, false);
      }
    }
  switch (g.voice) {
  case 1:
    play(0, 14, .45f, false);
    break;
  case 2:
    play(3, -6, .45f, false);
    break;
  case 3:
    play(4, 5, .51f, false);
    play(2, 6, .7f, false);
    break;
  case 4:
    play(4, 9, .41f, false);
    break;
  case 5:
    play(2, -6, .9f, false);
    play(4, 1, .5f, false);
    break;
  case 6:
    play(0, -6, .26f, false);
    break;
  case 7:
    play(3, -11, .53f, false);
    play(2, -4, .73f, false);
    break;
  case 8:
  case 9:
    for (int i = 0; i < 3; i++)
      play(4, i * 4, .32f, false);
    break;
  case 10:
    play(1, -10, .66f, false);
    break;
  }
}
