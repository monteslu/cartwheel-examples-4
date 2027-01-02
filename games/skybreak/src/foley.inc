// Suspension, loose grit and the freehub are independent of the wind bed.
// Synthesize the short mechanical transients once, then vary pitch and pan
// from the contact velocity. There is no asset IO in the physics loop.
enum { TYRES, HUB, GRIT, WHOOSH, PAWL, REAR_TYRE, FORK, CHAIN, WADE, SHUTTER, FOLEY_COUNT };
static cw_sound sounds[FOLEY_COUNT];
// Keep the rush of air, freewheel and contact noise on independent
// loops. Backing off the pedals uncovers the ratchet. Dropping into
// the wake of another rider shields the helmet from the headwind.
static cw_sound rolling, airNoise, ratchet, fans, scrub, straw, rapidsSound;
static cw_voice trail, headwind, freewheel, spectators, stones, grass, waterfall;
static float rushGain, hubGain, soilGain, sodGain;
static cw_voice rivalTyres[OPPONENTS], rivalHub[OPPONENTS];
static int cheering, shoutTicks, callDelay;
static cw_voice mountainside;
static cw_voice loopAtRest(cw_sound source) {
  cw_voice v = cw_audio_play(source, &(cw_play_desc){.loop = true, .volume = .001f});
  cw_voice_set_volume(v, 0);
  return v;
}
// A continuous contact sound can start at any point in the material.
// Pebbles knock against the frame in short groups. Grass bends in
// rough swathes with a deeper hiss as the wheel passes through it.
static cw_sound scuffBed(bool leaves) {
  enum { RATE = 24000, JOIN = 720 };
  int n = leaves ? 72403 : 59051;
  float *pcm = malloc((n + JOIN) * sizeof *pcm);
  if (!pcm)
    CW_FATAL("Cannot allocate tyre audio");
  unsigned bits = leaves ? 0xfd50175fu : 0x82ce651bu;
  float bass = 0, body = 0, treble = 0, grit = 0, snap = 0, scatter = 0;
  for (int i = 0; i < n + JOIN; i++) {
    bits ^= bits << 13;
    bits ^= bits >> 17;
    bits ^= bits << 5;
    float r = (bits >> 8) / 8388608.f - 1;
    bass += .021f * (r - bass);
    body += .106f * (r - body);
    treble += .43f * (r - treble);
    scatter *= .9988f;
    if (r < -.995f)
      scatter = .59f + .41f * (bits & 255) / 255.f;
    grit *= leaves ? .993f : .981f;
    if (r > .987f - .017f * scatter)
      grit += (.36f + .75f * scatter) * (1 - grit);
    snap += ((r > .991f ? grit : 0) - snap) * .56f;
    float rustle = .24f * bass + (.32f * (body - bass) + .051f * (r - treble)) * (.43f + grit);
    float gravel = .19f * bass + .16f * (treble - body) * (.58f + grit) + .58f * r * snap;
    float sample = (leaves ? rustle : gravel) * (.67f + .61f * scatter);
    if (i < n)
      pcm[i] = sample;
    else {
      int j = i - n;
      float w = turnProgress((float)j / JOIN);
      pcm[j] = pcm[j] * w + sample * (1 - w);
    }
  }
  cw_sound sound = cw_sound_from_pcm(pcm, n, 1, RATE, NULL);
  free(pcm);
  return sound;
}
// Deep eddies below the lip carry further than the sharp noise of
// bubbles around the rocks. Vary the bubble resonance with each burst.
static cw_sound runningWater(void) {
  enum { RATE = 24000, LENGTH = 79403, JOIN = 1241 };
  float *pcm = malloc(LENGTH * sizeof *pcm);
  if (!pcm)
    CW_FATAL("Cannot allocate spring audio");
  unsigned bits = 0xec61a54fu;
  float deep = 0, mid = 0, upper = 0, bubbles = 0, phase = 0, resonance = 0;
  for (int i = 0; i < LENGTH + JOIN; ++i) {
    bits ^= bits << 13;
    bits ^= bits >> 17;
    bits ^= bits << 5;
    float sample = (bits >> 8) / 8388608.f - 1;
    deep += .022f * (sample - deep);
    mid += .175f * (sample - mid);
    upper += .49f * (sample - upper);
    if (sample > .9976f) {
      resonance = .094f + .62f * (bits & 255) / 255.f;
      bubbles = .032f + .125f * ((bits >> 8) & 255) / 255.f;
      phase = 0;
    }
    phase += resonance;
    resonance *= 1.0018f;
    bubbles *= .977f;
    float wave = .28f * (upper - mid) + .36f * (mid - deep) + .54f * deep + .92f * bubbles * sinf(phase);
    if (i < LENGTH)
      pcm[i] = wave;
    else {
      int j = i - LENGTH;
      pcm[j] += (wave - pcm[j]) * (1 - turnProgress(j / (float)JOIN));
    }
  }
  cw_sound sound = cw_sound_from_pcm(pcm, LENGTH, 1, RATE, NULL);
  free(pcm);
  return sound;
}
static void startBeds(void) {
  rolling = cw_sound_load("trail.wav", NULL);
  airNoise = cw_sound_load("headwind.wav", NULL);
  ratchet = cw_sound_load("freehub.wav", NULL);
  fans = cw_sound_load("finish.wav", NULL);
  scrub = scuffBed(false);
  straw = scuffBed(true);
  rapidsSound = runningWater();
  waterfall = loopAtRest(rapidsSound);
  stones = loopAtRest(scrub);
  grass = loopAtRest(straw);
  trail = loopAtRest(rolling);
  headwind = loopAtRest(airNoise);
  freewheel = loopAtRest(ratchet);
  for (int i = 0; i < OPPONENTS; ++i) {
    rivalTyres[i] = loopAtRest(scrub);
    rivalHub[i] = loopAtRest(ratchet);
  }
}
static void stopBeds(void) {
  cw_voice_set_volume(trail, 0);
  cw_voice_set_volume(headwind, 0);
  cw_voice_set_volume(freewheel, 0);
  for (int i = 0; i < OPPONENTS; ++i) {
    cw_voice_set_volume(rivalTyres[i], 0);
    cw_voice_set_volume(rivalHub[i], 0);
  }
  if (shoutTicks)
    cw_voice_stop(mountainside, .117f);
  shoutTicks = callDelay = 0;
  if (cheering)
    cw_voice_stop(spectators, .16f);
  cw_voice_set_volume(stones, 0);
  cw_voice_set_volume(waterfall, 0);
  cw_voice_set_volume(grass, 0);
  rushGain = hubGain = soilGain = sodGain = 0;
  cheering = 0;
}
// Each freehub stays with its bike through a pass, even if a different
// rider is now nearest. The hub spins over a jump while tyre hiss fades.
static void rivalSound(int i, float gain) {
  cw_voice tyre = rivalTyres[i], hub = rivalHub[i];
  if (!g.river.active || (i && !g.four.active)) {
    cw_voice_set_volume(tyre, 0);
    cw_voice_set_volume(hub, 0);
    return;
  }
  const Challenger *c = &g.four.rider[i];
  const Wheels *bike = g.four.active ? &c->bike : &g.guide;
  float offset = (g.four.active ? c->line : g.duel.line) - g.x;
  float ahead = g.four.active ? gapAlong(g.s, c->s) : -g.river.margin;
  float height = bike->height - g.bike.height;
  float d2 = offset * offset + ahead * ahead + height * height;
  float pan = .88f * offset / sqrtf(.38f + offset * offset + .18f * ahead * ahead);
  float speed = fminf(1, bike->speed / 29);
  float near = gain * speed / (1 + .143f * d2);
  float air = turnProgress(bike->height * 6);
  float closing = (g.bike.speed - bike->speed) * ahead / sqrtf(.85f + d2);
  float pitch = (.68f + .83f * speed) * (1 + .003f * closing);
  const float teeth[] = {1.16f, 1.37f, .93f};
  const float tread[] = {.79f, .72f, .86f};
  cw_voice_set_pan(tyre, pan);
  cw_voice_set_pitch(tyre, tread[i] * pitch);
  cw_voice_set_volume(tyre, .48f * near * (1 - air));
  cw_voice_set_pan(hub, pan);
  cw_voice_set_pitch(hub, teeth[i] * pitch);
  cw_voice_set_volume(hub, near * (.125f + .24f * air));
}
static void mountainSound(float speed, float gain, bool coast) {
  for (int i = 0; i < OPPONENTS; ++i)
    rivalSound(i, g.four.active ? .69f * gain : gain);
  // Trail can come to rest on a gradient. The ridge wind continues
  // after the tread and pawls stop, even under a held brake.
  float rollingGain = turnProgress(speed / 3.8f);
  float wind = fminf(1, speed / (g.trail ? 31.f : 55.f));
  float blast = g.trail ? turnProgress((speed - 28) / 23.f) : 0;
  if (g.trail && (speed > 17.7f || (g.crouch && speed > 12.4f)))
    coast = true;
  float lift = turnProgress(g.height * 3.3f);
  float close = cameraMode == HELMET ? 1 : cameraMode == SHOULDER ? .88f : .77f;
  float draft = g.draft * shelter(&g);
  float wake = 1 - .61f * draft - .17f * g.tuck;
  float local = 0;
  if (g.river.rain) {
    // Tail of the spray follows the bike out of each puddle. Read
    // recent tyre contacts on the replay clock, including takeoffs.
    float spray[2] = {0};
    for (int age = 0; age < 8 && age < g.tick; ++age) {
      for (int i = 0; i < 2; ++i) {
        ContactSample a = track[i][(g.tick - age) % TRAIL_TICKS];
        float flow = .65f * a.wheel[0].load + .35f * a.wheel[1].load;
        spray[i] += ((8 - age) / 36.f) * flow * turnProgress(a.speed / 23);
      }
    }
    float offset = g.duel.line - g.x;
    float d2 = offset * offset + g.river.margin * g.river.margin;
    float other = spray[0] / (1 + .22f * d2);
    local = fminf(1, .84f * close * spray[1] + .62f * other);
    cw_voice_set_pan(waterfall, .78f * tanhf(offset) * other / (.11f + other + spray[1]));
    cw_voice_set_pitch(waterfall, .96f + .46f * turnProgress(speed / 44) + .12f * local);
  } else if (g.route == CROWNLINE) {
    float metres = courseRun(CROWNLINE, springStation) - courseRun(CROWNLINE, g.s);
    local = turnProgress((51 - fabsf(metres)) / 41) / (1 + .014f * metres * metres);
    cw_voice_set_pan(waterfall, .37f * tanhf(metres * .19f) - .11f * g.lookX);
    cw_voice_set_pitch(waterfall, .733f + .27f * local + .074f * tanhf(metres / 4));
  }
  cw_voice_set_volume(waterfall, .64f * local * gain);
  if (g.trail) {
    // Rocks and bends shelter the helmet. A slight crosswind shifts
    // the rush between the ears when the rider comes into the open.
    float gust = tuftField(g.s * .133f, g.tick * .0023f + g.x * .071f);
    wake *= 1 + .22f * gust;
  }
  float rush = (.065f + .48f * wind * wind + .128f * blast + .14f * lift) * wake * close;
  float hub = (.018f + .14f * (coast || lift > .4f)) * (.51f + .49f * wind) * (1 - .72f * g.brakePull);
  // The timing camera is stationary. Keep a quiet crosswind between
  // the crowd dying away and the player returning from a replay.
  bool finish = g.river.active && atLine() && !replay;
  float breeze = finish ? .093f + .018f * sinf(.037f * podiumTime) : 0;
  // Keep the ridge audible on the starting grid. Use the same air
  // voice and envelope as the ride, with the wheels still at rest.
  bool grid = g.phase == SELECT && !replay;
  float crosswind = 0;
  if (grid) {
    float t = mountainSeconds();
    crosswind = .19f * sinf(.82f * t) - .13f * sinf(1.33f * t);
    breeze = (.168f + .036f * sinf(1.53f * t) + .023f * sinf(.61f * t)) * close;
  }
  if (g.river.pursuit) {
    float force = windStrength() - 1;
    // The front travels from the valley towards the high side. The
    // windward ear changes as the trail sweeps round the face.
    float side = dot(lateral(bearing(g.s), 1), PT(.778f, 0, .61f));
    crosswind -= .37f * side * force;
    rush *= 1 + .17f * force;
    breeze *= 1 + .48f * force;
  }
  rushGain += .121f * (gain * rush + breeze - rushGain);
  hubGain += .24f * (gain * hub * rollingGain - hubGain);
  cw_voice_set_pitch(headwind, finish ? .77f : .73f + .46f * wind + .19f * blast - .15f * draft);
  cw_voice_set_volume(headwind, rushGain);
  cw_voice_set_pan(headwind, crosswind - .15f * g.lean + .14f * g.lookX);
  cw_voice_set_pitch(freewheel, .61f + .79f * wind + .41f * blast);
  cw_voice_set_volume(freewheel, hubGain);
  cw_voice_set_pan(freewheel, .15f * g.lean);
  // Loaded gravel rasps behind the swingarm, on the side opposite
  // the turn. Bring the freewheel back in as the lever releases.
  float slip = g.trail ? fabsf(g.drift) * g.brakePull : 0;
  // Read the material at the rear tyre. Fade the two surfaces through
  // each rut and let their sounds decay separately on release.
  float speedRatio = fminf(1, speed / 24);
  float pressure = gain * close * slip * rollingGain * (1 - lift);
  float green = 0, rough = 0;
  if (pressure > .001f && g.tick > 0) {
    ContactSample a = track[1][g.tick % TRAIL_TICKS];
    green = sodAt(a.s, a.x);
    rough = tuftField(2.3f * a.s, .7f * a.x);
    pressure *= .95f + .27f * rough;
  }
  soilGain += .24f * (pressure * (.37f - .31f * green) - soilGain);
  sodGain += .19f * (pressure * .34f * green - sodGain);
  cw_voice_set_volume(stones, soilGain);
  cw_voice_set_volume(grass, sodGain);
  cw_voice_set_pitch(stones, .56f + .7f * speedRatio + .18f * rough);
  cw_voice_set_pitch(grass, .62f + .54f * speedRatio - .11f * rough);
  cw_voice_set_pan(stones, -.47f * g.drift);
  cw_voice_set_pan(grass, -.33f * g.drift);
  cw_voice_set_pan(trail, -.32f * slip * g.drift);
  cw_voice_set_pitch(trail, .64f + .77f * fminf(1, speed / 43) + .31f * slip);
  cw_voice_set_volume(trail, gain * rollingGain * (.18f + wind * .59f + .23f * slip) * (1 - .97f * lift) *
                                 (1 - .36f * g.frontLift));
}
// Locate the cheering group in the same world as the listener. The
// sound travels across the open slope, then drops behind the bike.
// Keep the end-of-course crowd separate from these shorter responses.
static void respondToTrick(float oldHeight) {
  if (g.route != CROWNLINE || g.phase != RACING || !g.trail || !hikerCount || demo)
    return;
  if (callDelay > 0)
    --callDelay;
  if (shoutTicks && !--shoutTicks)
    cw_voice_stop(mountainside, .31f);
  float slope = incline(g.s), yaw = bearing(g.s);
  P position = ground(g.s, g.x);
  position.y += 1.61f + g.height;
  float facing = yaw + (g.scope ? g.pan : g.lookX * 1.38f);
  float tilt = g.scope ? g.tilt : slope;
  P aim = add(along(facing, cosf(tilt)), PT(0, -sinf(tilt), 0));
  P velocity = add(along(yaw, g.bike.speed * cosf(slope)), PT(0, -g.bike.speed * sinf(slope), 0));
  if (g.bike.airTicks)
    velocity.y = g.bike.vertical;
  cw_audio_set_listener(position, velocity, aim, cross(lateral(facing, 1), aim));
  bool aloft = oldHeight < .84f && g.height >= .84f;
  bool cheer = g.driftBoost == SLIDE_REPORT || (g.duel.notice == CHASE_NOTICE && g.duel.won) ||
               (g.setDown == MANUAL_NOTICE && !g.overBalance);
  if (callDelay || (!aloft && !cheer) || length(route) - g.s < 31)
    return;
  float nearest = 49 * 49;
  Hiker *group = NULL;
  for (int i = 0; i < hikerCount; i++) {
    Hiker *person = &hiker[i];
    if (fabsf(person->s - g.s) > 31)
      continue;
    P gap = t3_vec3_sub(person->head, position);
    float r = dot(gap, gap);
    if (r < nearest) {
      nearest = r;
      group = person;
    }
  }
  if (!group)
    return;
  float noise = tuftField(.61f * g.s, group->offset);
  int style = cheer ? 0 : noise < -.14f ? 1 : noise > .17f ? 2 : 3;
  const float start[] = {1.57f, .19f, 3.37f, 4.58f};
  const int hold[] = {78, 64, 79, 62};
  float offset = start[style] + .142f * noise;
  cw_voice_3d place = {.position = group->head,
                       .model = CW_ATTEN_INVERSE,
                       .ref_distance = 13,
                       .max_distance = 100,
                       .rolloff = 1.21f,
                       .doppler = 1,
                       .air_absorption = .036f};
  mountainside = cw_audio_play(fans, &(cw_play_desc){.volume = cheer ? .64f : .524f,
                                                     .pitch = .86f + .049f * group->offset + .092f * noise,
                                                     .offset = (int)(offset * cw_sound_source_rate(fans)),
                                                     .fade_in = .101f,
                                                     .spatial = true,
                                                     .space = place});
  shoutTicks = hold[style];
  callDelay = 239;
}
static void finishCrowd(void) {
  float end = g.sprint ? sprintStart(g.route, g.sprint) + SPRINT_LENGTH : length(g.route);
  if (g.trap.id)
    end = speedTraps[g.trap.id - 1].beams[TRAP_BEAMS - 1].s;
  else if (g.river.active)
    end = raceLine(&g);
  float remaining = (end - g.s) / fmaxf(g.trail ? .1f : 8.f, g.speed);
  if (g.four.active) {
    const Challenger *leader = &g.four.rider[g.four.leader];
    remaining = fminf(remaining, (end - leader->s) / fmaxf(.1f, leader->speed));
  } else if (g.river.active)
    remaining = fminf(remaining, (end - g.rival) / fmaxf(.1f, g.rivalSpeed));
  if (g.trail && g.speed < .1f && (!g.river.active || g.rivalSpeed < .1f))
    return;
  if (cheering || remaining > 1.82f || g.practice || g.phase != RACING)
    return;
  cheering = 1;
  spectators = cw_audio_play(
      fans, &(cw_play_desc){.volume = .42f,
                            .pan = .28f * mountainSide(),
                            .pitch = .93f + .114f * tuftField(g.route + .38f, g.sprint + g.tick * .0048f)});
}
static void makeFoley(void) {
  enum { RATE = 24000, SAMPLES = RATE / 2 };
  static float pcm[SAMPLES];
  unsigned noise = 0x356f90c7u;
  for (int effect = 0; effect < FOLEY_COUNT; ++effect) {
    float bass = 0, air = 0, gravel = 0, ring = 0, dirt = 0;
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
      case REAR_TYRE:
      case FORK: {
        // Compress rubber and brush gravel on the first contact, then
        // hear the damper passing oil. The two axles have independent
        // onsets and resonances when the rider lands on one wheel.
        bool rear = effect == REAR_TYRE;
        dirt += .109f * (air - dirt);
        float hz = rear ? 602 : 765;
        float body = (1 - expf(-673 * t)) * expf(-(rear ? 51 : 67) * t);
        float tread = sinf(hz * t - 679 * t * t) + .34f * sinf(hz * 1.87f * t);
        float thump = (.45f * tread + .68f * dirt + .61f * bass) * body;
        float u = fmaxf(0, t - (rear ? .032f : .014f));
        float click = (air - .96f * dirt) * expf(-185 * u) * (u > 0);
        float oil = (1 - expf(-33 * u)) * expf(-17 * u);
        float whistle = sinf(2490 * u - 3170 * u * u);
        y = thump + .371f * click + oil * ((air - dirt) * .45f + .041f * whistle);
        break;
      }
      case CHAIN: {
        // Short, irregular bursts of chain on rubber. A few grains
        // continue to tap the guard beyond the initial impact.
        float a = fmaxf(0, t - .025f), b = fmaxf(0, t - .061f), c = fmaxf(0, t - .082f),
              d = fmaxf(0, t - .146f);
        float envelope = .94f * expf(-193 * t) + .71f * expf(-275 * a) * (a > 0) +
                         .52f * expf(-198 * b) * (b > 0) + .42f * expf(-277 * c) * (c > 0) +
                         .22f * expf(-319 * d) * (d > 0);
        ring += .771f + r * .076f;
        y = (.55f * air + .38f * sinf(ring) + .21f * sinf(3829 * t)) * envelope +
            .31f * gravel * r * expf(-11 * t);
        break;
      }
      case TYRES: {
        // The tread beds in before the fork loads. Stagger the
        // two footprints, then leave a short, muffled rebound.
        dirt += .17f * (air - dirt);
        float back = fmaxf(0, t - .044f);
        float frontLoad = (1 - expf(-207 * t)) * expf(-33 * t);
        float rearLoad = (1 - expf(-146 * back)) * expf(-28 * back);
        float casing = .42f * sinf(555 * t - 1100 * t * t) + .14f * sinf(1047 * t);
        float rear = .39f * sinf(449 * back - 663 * back * back);
        float tread = .95f * dirt + .6f * bass;
        y = frontLoad * (casing + tread) + rearLoad * (rear + .8f * tread);
        float rebound = fmaxf(0, t - .082f);
        y += (air - dirt) * .16f * (1 - expf(-63 * rebound)) * expf(-16 * rebound);
        break;
      }
      case SHUTTER: {
        // Two short curtains, followed by the softer stop of the
        // return spring inside the camera body.
        float snap = expf(-187 * t);
        float close = fmaxf(0, t - .038f);
        float spring = fmaxf(0, t - .096f);
        float action =
            snap + (close > 0) * expf(-112 * close) * .93f + (spring > 0) * expf(-74 * spring) * .32f;
        dirt += .092f * (air - dirt);
        y = action * (.55f * (air - dirt) + .176f * r + .23f * sinf(4032 * t));
        y += .16f * sinf(1240 * t) * snap + .247f * sinf(910 * close) * expf(-65 * close);
        break;
      }
      case WADE: {
        float slap = expf(-19.4f * t), tail = expf(-8.1f * t);
        dirt += .057f * (air - dirt);
        ring = .986f * ring + .014f * (r > .73f);
        float fizz = (.47f * (air - dirt) + .15f * r + .39f * gravel * (r - air)) * (.61f + ring * 4);
        y = slap * (1.68f * dirt + .34f * air) + tail * fizz;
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
static void crossWater(float reach, float pitch, bool haptic) {
  if ((!g.river.rain && !atFord(g.s)) || g.tick < 1 || g.phase != RACING)
    return;
  ContactSample a = track[1][g.tick % TRAIL_TICKS];
  ContactSample last = track[1][(g.tick - 1) % TRAIL_TICKS];
  for (int i = 0; i < 2; ++i) {
    float lip = g.river.rain ? .394f : .095f;
    if (a.wheel[i].load <= lip || last.wheel[i].load > lip || (g.river.rain && a.speed < 3))
      continue;
    float strength = fminf(1, .35f + .78f * a.wheel[i].load);
    hitSound(WADE, (g.river.rain ? .53f : .78f) * strength * reach,
             pitch * (i ? 1.19f : .86f) * (.81f + .21f * strength), i ? .24f : -.21f);
    if (haptic)
      cw_input_rumble(0, .13f * strength, .26f * strength, i ? 45 : 81);
  }
}
static void rideSound(float height, float oldBank, float oldGap, float oldS, bool brake) {
  if (g.phase != RACING) {
    if (g.phase == FALL) {
      cw_input_rumble(0, .53f, .21f, 142);
      hitSound(GRIT, .5f, .69f, 0);
      hitSound(WHOOSH, .43f, .67f, 0);
    } else {
      cw_input_rumble(0, .22f, .31f, 110);
      hitSound(PAWL, .47f, .82f, 0);
    }
    return;
  }
  float pan = .18f * tanhf(g.slide);
  float rate = .86f + .015f * g.speed;
  if (!height && g.height)
    hitSound(HUB, g.trail ? .13f : .24f, rate, pan);
  if (g.flip && g.tick == g.flipStart + 1)
    hitSound(WHOOSH, .48f, .89f, pan);
  if (g.flip && g.turns > 1 && g.tick - g.flipStart == (g.turns == 3 ? g.third : g.second) + 1) {
    hitSound(WHOOSH, .48f, g.turns == 3 ? 1.5f : 1.24f, pan);
    cw_input_rumble(0, .04f, .27f, 43);
  }
  if (g.flip && g.tick - g.flipStart == openFlip(&g)) {
    // A tactile cue marks the opening of the release window.
    cw_input_rumble(0, .09f, .42f, 56);
    hitSound(PAWL, .51f, 1.22f, pan);
  }
  if (height && !g.height) {
    // A wheel skipping across a ripple is far quieter than a flat
    // landing. Use the closing velocity normal to the slope.
    float load = g.trail ? turnProgress(g.contactSpeed / 6.5f) : .78f;
    float contact = (.13f + .54f * load) * (g.pumped ? .87f : 1);
    if (g.trail) {
      float tone = .93f + .011f * roadSpeed() - .156f * load;
      hitSound(REAR_TYRE, .092f + .31f * load, tone, pan * .45f);
      hitSound(CHAIN, .037f + .138f * load, .97f + .18f * tanhf(g.slide) + .13f * load, .34f);
      if (!g.rear)
        hitSound(FORK, .085f + .2f * load, tone * .953f, -pan);
      hitSound(GRIT, .026f + .064f * load, rate, -pan);
    } else {
      hitSound(TYRES, contact, 1.16f + .003f * roadSpeed() - .24f * load, pan);
      hitSound(GRIT, .043f + .11f * load, rate, -pan);
    }
  }
  if (g.bankHeight > .32f && oldBank <= .32f)
    hitSound(GRIT, g.trail ? .104f : .46f, rate, pan);
  else if (brake && (!g.trail || !g.driftTicks) && g.tick % 24 == 1 && !g.height && roadSpeed() > 1.1f)
    hitSound(GRIT, (g.trail ? .203f : .46f) * turnProgress(roadSpeed() / 9), rate, pan);
  if (g.driftTicks == 5 && brake)
    hitSound(GRIT, g.trail ? .126f : .57f, g.trail ? rate : .73f, -pan);
  if (g.trail && g.driftTicks == SLIDE_LOAD && g.driftCatch)
    cw_input_rumble(0, .035f, .33f, 51);
  if (g.driftBoost == SLIDE_REPORT) {
    cw_input_rumble(0, .27f, .19f, 80);
    if (g.trail) {
      hitSound(FORK, .25f, .93f, pan);
      hitSound(PAWL, .21f, fminf(1.54f, .86f + .16f * g.skidCount), -pan);
    } else
      hitSound(WHOOSH, .48f, rate, pan);
  }
  if (g.trail && g.gap.notice == CLIFF_REPORT) {
    hitSound(PAWL, .46f, 1.62f, -pan);
    hitSound(GRIT, .44f, .85f, pan);
  }
  if (g.trail && g.skim.notice == SKIM_REPORT) {
    hitSound(HUB, .54f, 1.53f, .32f);
    hitSound(WHOOSH, .51f, 1.13f, -.21f);
    cw_input_rumble(0, .33f, .18f, 134);
  }
  if (g.trail && g.rim.notice == EDGE_REPORT) {
    hitSound(GRIT, .33f, 1.21f, -.39f * bankSide(g.route));
    hitSound(WHOOSH, .19f + .13f * g.rim.gain, .89f + .11f * g.rim.gain, pan);
    cw_input_rumble(0, .21f + .13f * g.rim.gain, .18f, 114);
  }
  if (g.trail && g.transfer.flight && g.bike.airTicks == 1) {
    hitSound(FORK, .37f, 1.14f, .6f * bankSide(g.route));
    cw_input_rumble(0, .16f, .32f, 66);
  }
  if (g.trail && g.transfer.notice == TRANSFER_REPORT) {
    hitSound(HUB, .44f, 1.11f + .08f * g.transfer.last, pan);
    hitSound(GRIT, .31f, .9f, -.63f * bankSide(g.route));
    cw_input_rumble(0, .24f + .12f * g.transfer.gain, .11f, 119);
  }
  if (g.trail && g.berm.notice == BERM_REPORT) {
    hitSound(FORK, .22f + .061f * g.berm.gain, .89f, pan);
    hitSound(PAWL, .13f + .064f * g.berm.gain, 1.34f, -pan);
    cw_input_rumble(0, .21f + .14f * g.berm.gain, .13f, 97);
  }
  if (g.sideways == 42)
    hitSound(GRIT, .67f, .75f, pan);
  if ((g.flipNotice == 54 && g.spot == 1) || g.whipNotice == 45 || g.pumped == 48 ||
      (g.notice == 52 && g.result))
    hitSound(WHOOSH, g.trail ? .112f : .47f, rate, pan);
  if (g.copycat && g.responseTicks == 56) {
    if (g.response)
      hitSound(HUB, .64f, 1.14f + .095f * fminf(6, g.run) + .28f * (g.response == 2), pan);
    else
      hitSound(PAWL, .63f, .68f, pan);
  }
  if (g.flow && !g.copycat && g.notice == 52 && g.streak) {
    hitSound(HUB, .52f, 1.25f + .09f * fminf(6, g.streak), pan);
    cw_input_rumble(0, .21f, .29f, 75);
  }
  if (g.trail && g.duel.notice == CHASE_NOTICE) {
    hitSound(HUB, .59f, g.duel.won ? 1.46f : .69f, 0);
    if (g.duel.won) {
      hitSound(PAWL, .58f, 1.71f, .1f);
      cw_input_rumble(0, .3f, .45f, 122);
    }
  }
  if (g.trail && g.duel.time && g.duel.ahead == 1)
    cw_input_rumble(0, .16f, .12f, 72);
  if (g.cup && g.pass) {
    const Competitor *b = &g.pack[abs(g.pass) - 1];
    float side = b->x < g.x ? -.74f : .74f;
    hitSound(WHOOSH, g.passNotice == 56 ? .69f : .49f, g.pass > 0 ? .88f : 1.19f, side);
    hitSound(HUB, .4f, .83f + .09f * abs(g.pass), side);
    cw_input_rumble(0, side < 0 ? .22f : .09f, side > 0 ? .22f : .09f, 78);
  }
  if (g.four.active) {
    // Compare like with like. Switching the camera's nearest bike
    // from ahead to behind is not itself an overtake.
    for (int i = 0; i < OPPONENTS; ++i) {
      const Challenger *c = &g.four.rider[i];
      if ((oldS < c->prior) == (g.s < c->s))
        continue;
      float side = c->line < g.x ? -.77f : .77f;
      float close = 1 - .19f * fminf(4.f, fabsf(c->line - g.x));
      hitSound(WHOOSH, .38f * close, oldS < c->prior ? .87f : 1.18f, side);
      cw_input_rumble(0, (side < 0 ? .18f : .04f) * close, (side > 0 ? .18f : .04f) * close, 63);
    }
  } else if (g.river.active && ((oldGap < 0 && g.s >= g.rival) || (oldGap >= 0 && g.s < g.rival))) {
    float side = g.duel.line < g.x ? -.77f : .77f;
    hitSound(WHOOSH, .32f, oldGap < 0 ? .87f : 1.18f, side);
    cw_input_rumble(0, side < 0 ? .16f : .04f, side > 0 ? .16f : .04f, 63);
  } else if (!g.cup && !g.sprint && !g.freeride && oldGap < 0 && g.s >= g.rival)
    hitSound(WHOOSH, g.passNotice ? .76f : .57f, .86f, rivalLine(g.rival, g.s) < g.x ? -.67f : .67f);
}
static void shutdownRide(void *u) {
  for (int i = 0; i < FOLEY_COUNT; ++i)
    cw_sound_free(sounds[i]);
  stopBeds();
  cw_sound_free(rolling);
  cw_sound_free(airNoise);
  cw_sound_free(ratchet);
  cw_sound_free(fans);
  cw_sound_free(straw);
  cw_sound_free(rapidsSound);
  cw_sound_free(scrub);
  shutdownGame(u);
}
