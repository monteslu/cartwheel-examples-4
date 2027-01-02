// Road contact, the rush of the air, a passing engine and the growl
// of a wheel moving sideways have separate speed and pan controls.
enum {
  WHEELS,
  AIRFLOW,
  SLIP,
  MOTOR,
  PASSBY,
  SURF,
  KICK,
  HIT,
  SNAP,
  TIMER,
  RAIN_L,
  RAIN_R,
  WASH,
  JOINT,
  SOURCES
};
static bool continuousSound(int source) { return source < KICK || (source >= RAIN_L && source <= WASH); }
static cw_voice sound[SOURCES];
static cw_voice rivalWheels[PACK_RIVALS], rivalSlip[PACK_RIVALS];
static float riderPan, riderGain;
static cw_sound sample[SOURCES];
static float motorPitch;
static cw_sound sampleFoley(int source) {
  enum { RATE = 24000, JOIN = 1200 };
  bool loop = continuousSound(source);
  int n = loop ? RATE * 3 + source * 2311 : source == HIT ? 18132 : 6529;
  float *pcm = malloc(n * sizeof *pcm);
  if (!pcm)
    CW_FATAL("Cannot allocate Foreshore sound");
  float body = 0, bass = 0, air = 0, grit = 0, rush = 0, second = 0;
  float tap = 0, angle = 0, note = 0, previous = 0;
  unsigned bits = 0x7612a18f ^ ((unsigned)source * 0x782fb59f);
  for (int i = 0; i < n + (loop ? JOIN : 0); i++) {
    bits ^= bits << 13;
    bits ^= bits >> 17;
    bits ^= bits << 5;
    float r = (bits >> 8) / 8388608.f - 1;
    float t = i / (float)RATE, phase = t * 6.283185f;
    bass += (r - bass) * .017f;
    body += (r - body) * .083f;
    second += (body - second) * .042f;
    air += (r - air) * .37f;
    grit *= .977f;
    if (r > .984f)
      grit += .32f * (1 - grit);
    rush += (bass - rush) * .004f;
    float v = 0;
    switch (source) {
    case AIRFLOW:
      v = (1.34f * bass + .537f * second + .294f * (air - body)) *
          (.887f + .148f * sinf(2.17f * t) + .121f * sinf(4.12f * t));
      break;
    case SLIP:
      v = (.271f * (air - bass) + .852f * (body - second) + .114f * r) *
          (.71f + grit + .084f * sinf(44 * phase));
      v += .072f * sinf(649 * phase + 1.67f * sinf(31.4f * phase) + 2.8f * body);
      break;
    case MOTOR: {
      float pulse = phase * 88.7f + .95f * sinf(1.59f * phase);
      v = .20f * sinf(pulse) + .13f * sinf(2 * pulse + .45f) + .068f * sinf(3 * pulse) + .43f * body +
          .17f * air;
      break;
    }
    case PASSBY:
      v = 1.27f * second + .41f * (air - body) + .67f * (body - second);
      break;
    case SURF:
      v = (.56f * body + 1.92f * rush + .117f * (r - air)) *
          (.57f + .26f * sinf(1.19f * t) + .14f * sinf(4.78f * t));
      break;
    case HIT:
      v = (.62f * r + .47f * sinf(phase * (91 - 147 * t))) * expf(-12 * t) + 1.47f * body * expf(-5.8f * t) +
          grit * r * expf(-4.17f * t);
      break;
    case KICK:
      v = (.39f * r + .54f * sinf(phase * (181 - 271 * t))) * expf(-28 * t) + .47f * air * expf(-12 * t);
      break;
    case JOINT:
      // Short, slightly hollow double knock as the two trucks cross
      // the bridge joint. Pitch controls the spacing at riding speed.
      for (int truck = 0; truck < 2; truck++) {
        float a = t - truck * .0271f;
        if (a < 0)
          continue;
        float attack = (.371f * r + .519f * air) * expf(-197 * a);
        float ring = .252f * sinf(1072 * a) * expf(-32 * a) + .179f * sinf(3118 * a) * expf(-97 * a);
        v += (attack + ring) * (truck ? .831f : 1);
      }
      break;
    case TIMER:
      // Photocell confirmation, brief enough to hear the wheels over it.
      v = (.38f * sinf(phase * 1124) + .127f * sinf(phase * 2216)) * expf(-22 * t) +
          .11f * r * expf(-190 * t);
      break;
    case SNAP:
      v = (.48f * (r - body) + .57f * sinf(phase * 782)) * expf(-64 * t) +
          .39f * sinf(phase * 247) * expf(-24 * t);
      break;
    case RAIN_L:
    case RAIN_R:
      // Independently seeded sizzle on either side of the helmet.
      // Let individual drops tick against the hard shell above it.
      if (r > .9957f) {
        tap = .085f + .226f * (r - .9957f) / .0043f;
        note = .471f + fabsf(previous) * .814f;
        angle = 0;
      }
      v = (air - body) * .412f + .116f * (r - air) + .637f * second;
      v += tap * sinf(angle);
      angle += note;
      tap *= .962f;
      previous = r;
      break;
    case WASH:
      // The fine hiss follows the board across a pool. Broader
      // bursts under it catch the water thrown up by passing tyres.
      v = (1.37f * body + .206f * air + (r - air) * .157f) * (.678f + grit) + .618f * second;
      break;
    }
    if (!loop)
      v *= ease((n - i) / 498.f);
    if (i < n)
      pcm[i] = v;
    else {
      float f = ease((i - n) / (float)JOIN);
      pcm[i - n] = pcm[i - n] * f + v * (1 - f);
    }
  }
  cw_sound s = cw_sound_from_pcm(pcm, n, 1, RATE, NULL);
  free(pcm);
  return s;
}
static void setupAudio(void) {
  sample[WHEELS] = cw_sound_load("wheels.wav", NULL);
  for (int k = 0; k < SOURCES; k++) {
    if (k != WHEELS)
      sample[k] = sampleFoley(k);
    if (continuousSound(k)) {
      sound[k] = cw_audio_play(sample[k], &(cw_play_desc){.loop = true, .volume = .001f});
      cw_voice_set_volume(sound[k], 0);
    }
  }
  const cw_play_desc loop = {.loop = true, .volume = .001f};
  for (int i = 0; i < PACK_RIVALS; i++) {
    rivalWheels[i] = cw_audio_play(sample[WHEELS], &loop);
    rivalSlip[i] = cw_audio_play(sample[SLIP], &loop);
    cw_voice_set_volume(rivalWheels[i], 0);
    cw_voice_set_volume(rivalSlip[i], 0);
  }
  motorPitch = 1;
}
// Turn the stereo field with the listener. A car to the rider's
// left can pass through the centre of the image during a glance.
// Preserve distance and Doppler in the road frame.
static float listenAngle(const Race *r) {
  return r == &g && visorView && !r->lookBack && r->phase == RIDING ? 1.36f * headTurn : 0;
}
static float bearingPan(float across, float along, float focus, float distance, float angle) {
  float x = across * cosf(angle) - along * sinf(angle);
  float z = along * cosf(angle) + across * sinf(angle);
  return x / hypotf(x, focus * fabsf(z) + distance);
}
// The sound of the other board is a cue for a rider catching us from
// behind. Pan toward their actual truck position and scrub the wheels
// into a corner even when the camera cannot see them.
static void pursuitSound(const Race *r, bool riding, float rate) {
  bool field = inPack(r);
  riderPan = riderGain = 0;
  for (int i = 0; i < PACK_RIVALS; i++) {
    if (!field && i) {
      cw_voice_set_volume(rivalWheels[i], 0);
      cw_voice_set_volume(rivalSlip[i], 0);
      continue;
    }
    const PackRider *m = field ? &r->pack.member[i] : NULL;
    const Rival *rider = m ? &m->pose : &r->blue;
    float speed = m ? m->speed : r->rivalSpeed;
    float ahead = (m ? m->s : r->rival) - r->s, side = (m ? m->x : r->rivalX) - r->x;
    float range = hypotf(ahead, side);
    float pan = bearingPan(side, ahead, .41f, .591f, listenAngle(r));
    float relative = (r->speed - speed) * ahead + (r->vx - rider->vx) * side;
    float doppler = 1 + relative / (343 * fmaxf(range, 1));
    float gain = riding && !solo(r) ? ease((16 - range) / 12) / (1 + .32f * range) : 0;
    float scrub = rider->slide;
    if (field) {
      // Each compound has its own rolling pitch. Leave room in the
      // mix for two sets of wheels passing on opposite sides.
      static const float tuning[PACK_RIVALS] = {1, .886f, 1.081f, .931f};
      doppler *= tuning[i];
      gain *= .743f;
    }
    if (gain > riderGain) {
      riderGain = gain;
      riderPan = pan;
    }
    cw_voice_set_volume(rivalWheels[i], gain * (.175f + .14f * ease((speed - 7) / 22)) * (1 - .713f * scrub));
    cw_voice_set_pitch(rivalWheels[i], rate * doppler * (.350f + .041f * speed));
    cw_voice_set_pan(rivalWheels[i], gain > 0 ? pan : 0);
    cw_voice_set_volume(rivalSlip[i], .381f * gain * scrub);
    cw_voice_set_pitch(rivalSlip[i], rate * doppler * (.72f + speed * .021f));
    cw_voice_set_pan(rivalSlip[i], gain > 0 ? pan : 0);
  }
}
static void foley(bool active) {
  const Race *run = finishCam.active ? &finishCam.run
                    : replay.active  ? &replay.run
                    : drill.state    ? &drill.run
                                     : &g;
  float rate = finishCam.active ? .5f : replay.active ? 1.f / replay.rate : 1;
  bool riding = active && run->phase == RIDING && !(replay.active && replay.paused) &&
                !(finishCam.active && finishCam.paused) &&
                (!drill.state || drill.state == IN_CONTROL ||
                 (drill.state == COUNTDOWN && drill.countdown <= drill.mark));
  float v = run->speed, wind = ease((v - 5) / 26);
  float gust = run->mode == HIGH_PASS ? passWind(run->s, run->ticks) : 0;
  pursuitSound(run, riding, rate);
  int elapsed = drill.state ? practiceFinish : finishTicks;
  float rollOutGain =
      active && !replay.active && !finishCam.active && run->phase == WON ? .161f * expf(-elapsed * .008f) : 0;
  // A loaded outside pair of wheels hisses before it breaks loose.
  // A stand-up slide carries more speed and less low-frequency scrape.
  float edge = fabsf(run->carve.rail), pulse = fabsf(run->carve.spring);
  float carve = edge * edge * (1 - run->slide) * wind;
  cw_voice_set_volume(sound[WHEELS],
                      riding ? .22f + .12f * wind + .174f * run->penalty + .066f * carve + .251f * pulse
                             : rollOutGain);
  cw_voice_set_pan(sound[WHEELS], -.154f * run->carve.rail);
  if (rollOutGain > 0)
    rate = .338f + .326f * expf(-elapsed * .009f);
  cw_voice_set_pitch(sound[WHEELS], rate * (.32f + .037f * v));
  cw_voice_set_volume(sound[SLIP], riding ? (.449f * run->slide + .136f * run->penalty +
                                             .255f * run->pack.pressure + .316f * run->scrub + .117f * carve)
                                          : 0);
  cw_voice_set_pitch(sound[SLIP],
                     rate * (.66f + v * .019f + .151f * run->carve.stand - .074f * run->carve.pitch));
  cw_voice_set_pan(sound[SLIP], run->plant * .311f - .172f * run->carve.rail * carve);
  float rush = run->sling.rush;
  cw_voice_set_pan(sound[AIRFLOW], gust * .086f - run->sling.side * rush * .427f);
  cw_voice_set_volume(sound[AIRFLOW], riding ? (.094f + .496f * wind + .043f * gust) * (1 - .44f * run->tow) *
                                                   (1 - .187f * run->tuck + .382f * run->airBrake -
                                                    .395f * run->sling.fold + .548f * rush)
                                             : 0);
  cw_voice_set_pitch(sound[AIRFLOW],
                     rate * (.756f + .48f * wind - .137f * run->airBrake + .051f * gust + .107f * rush));
  cw_voice_set_volume(sound[SURF], !active               ? 0
                                   : run->phase == TITLE ? .201f
                                                         : .047f + .15f * ease((run->s - 836) / 247));
  cw_voice_set_pan(sound[SURF], .419f * cosf(listenAngle(run)));
  float nearest = 500, pan = 0, pitch = 1;
  if (riding && motorRoad(run))
    for (int i = 0; i < CARS; i++) {
      float along = traffic(i, run->ticks) - run->s;
      if (fabsf(along) < fabsf(nearest)) {
        nearest = along;
        float across = lane(i) - run->x;
        pan = bearingPan(across, along, .262f, .84f, listenAngle(run));
        float radial = along / hypotf(along, 2.92f);
        pitch = (.792f + .137f * (i % 4)) * (1 + .003f * (12 + i % 3 + v) * radial);
      }
    }
  motorPitch += .124f * (pitch - motorPitch);
  float gain = ease((87 - fabsf(nearest)) / 71);
  bool wet = active && (run->phase == TITLE ? chosen : run->mode) == SQUALL;
  float ambience = wet ? riding ? .194f + .056f * wind : .136f : 0;
  for (int k = RAIN_L; k <= RAIN_R; k++) {
    cw_voice_set_pan(sound[k], k == RAIN_L ? -.69f : .69f);
    cw_voice_set_volume(sound[k], ambience);
    cw_voice_set_pitch(sound[k], rate * (k == RAIN_L ? .936f : 1.071f));
  }
  float spray = 0, surge = 0;
  if (wet && riding) {
    spray = runoff(run->s, run->x) * (.127f + .265f * wind + .161f * run->slide);
    surge = .45f * ease((9 - fabsf(nearest)) / 8);
    if (run == &g && visorView)
      surge += .359f * fabsf(shield.hit);
  }
  cw_voice_set_pan(sound[WASH], pan * surge / (.04f + surge + spray));
  cw_voice_set_pitch(sound[WASH], rate * (.719f + .48f * wind));
  cw_voice_set_volume(sound[WASH], spray + surge);
  cw_voice_set_pitch(sound[MOTOR], rate * (motorPitch));
  cw_voice_set_volume(sound[MOTOR], gain * (.076f + .257f * ease((32 - fabsf(nearest)) / 29)));
  cw_voice_set_pan(sound[MOTOR], pan);
  cw_voice_set_pan(sound[PASSBY], pan);
  cw_voice_set_volume(sound[PASSBY], .727f * ease((12 - fabsf(nearest)) / 11));
  cw_voice_set_pitch(sound[PASSBY], rate * (motorPitch * .81f));
}
static void impact(int id, float strength, float pitch) {
  cw_audio_play(sample[id], &(cw_play_desc){.volume = strength, .pitch = pitch});
}
