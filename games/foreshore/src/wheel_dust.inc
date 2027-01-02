// A dry slide sheds a low, light suspension of urethane. Drift it
// downhill from the actual wheel contact so the cloud stays where the
// slide happened, even when the rider changes sides or the tape seeks.
enum { DUST_TICKS = 35, PUFFS = (PACK_RIVALS + 1) * 4 * DUST_TICKS };
_Static_assert((int)PUFFS <= (int)DROPS, "Wheel dust exceeds the weather mesh");
typedef struct {
  P origin, speed;
  float opacity, span, length, angle, grade;
  int birth, life;
} Puff;
static struct {
  Puff motes[PUFFS];
  int count;
} dust;

static void advanceDust(int tick) {
  int keep = 0;
  for (int i = 0; i < dust.count; i++) {
    Puff *p = &dust.motes[i];
    if (tick - p->birth < p->life)
      dust.motes[keep++] = *p;
  }
  dust.count = keep;
}

static void scatterDust(const Race *run, P point, int k, int id, float pressure, bool gravel) {
  if (run->mode == SQUALL || dust.count == PUFFS)
    return;
  float speed = id ? run->rivalSpeed : run->speed;
  float side = id ? run->blue.hand : gravel ? copysignf(1, run->x) : copysignf(1, run->plant);
  float edge = gravel ? run->penalty : 0;
  float force = fmaxf(pressure, edge) * ease((speed - 8) / 13);
  if (force < .063f || wetRandom(k, 61) > .223f + force * .613f)
    return;
  float mass = wetRandom(k, 8);
  float lift = (.21f + .77f * mass + .21f * force) * (.637f + edge);
  float drift = rand2(k, 97) * 1.74f - side * (.391f + 1.13f * force);
  float flow = speed * (.161f + .531f * wetRandom(k, 59));
  float along = -point.z;
  float slopeX = road(along + 1) - road(along);
  float slopeY = grade(along + 1) - grade(along);
  float jitter = .006f + .021f * wetRandom(k, 57);
  float spin = rand2(k, 111) * .488f;
  dust.motes[dust.count++] = (Puff){.origin = add(point, PT(0, .019f, 0)),
                                    .speed = PT(drift + flow * slopeX, lift + flow * slopeY, -flow),
                                    .opacity = (.026f + .073f * mass + .183f * edge) * force,
                                    .span = .061f + jitter + .071f * force,
                                    .length = .483f + .467f * wetRandom(k, 13),
                                    .angle = spin,
                                    .grade = gravel ? .71f + .28f * mass : .36f * mass,
                                    .birth = run->ticks,
                                    .life = 12 + (int)(22 * wetRandom(k, 71))};
}

static void drawDust(const Race *r, P origin, P forward) {
  shower.origin = origin;
  shower.forward = forward;
  shower.right = unit(cross(forward, eye->base.up));
  shower.up = cross(shower.right, forward);
  shower.focal = tanf(eye->fov * .00872664626f);
  for (int i = 0; i < dust.count; i++) {
    Puff *p = &dust.motes[i];
    int tick = r->ticks - p->birth;
    float t = tick / 60.f;
    float age = tick / (float)p->life;
    float drag = t / (1 + 1.88f * t);
    P pos = add(p->origin, mul(p->speed, drag));
    // Crosswind drags loose dust seaward. Larger stones underneath
    // follow a separate ballistic path and bounce on the crown.
    pos.x += .631f * t * t;
    pos.y += t * (.137f + .11f * p->grade - .39f * t);
    float z = frontOfLens(pos);
    if (z <= 0 || z > 31)
      continue;
    float radius = p->span + p->length * t;
    float opacity = p->opacity * (1 - .497f * age) * ease((1 - age) * 1.31f) * ease((z - .411f) / 1.6f) *
                    ease((31 - z) / 16);
    float tilt = p->angle * (.29f + age);
    P axis = add(shower.right, mul(shower.up, tilt));
    P high = add(shower.up, mul(shower.right, -tilt));
    droplet(pos, mul(high, radius * (.421f + .252f * age)), mul(axis, radius * 1.67f), opacity, 2 + p->grade);
  }
  commitSpray();
}
