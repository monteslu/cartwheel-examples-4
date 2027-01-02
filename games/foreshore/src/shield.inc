// Water on the polycarbonate. Track the drops in the helmet frame:
// tiny beads pin to the surface, larger ones shear with the air and
// leave a line of smaller beads behind. Advect on the race clock, even
// when the player looks back. A repeated render must not move a drop.
enum { GLASS_W = 640, GLASS_H = 360, MAX_BEADS = 348 };
typedef struct {
  float x, y, vx, vy, r, contact, age, life;
} Bead;
static struct {
  Bead drop[MAX_BEADS];
  int count, joins, dirty, splashes;
  float hit;
  uint32_t seed;
} shield;
static float glassRandom(void) {
  shield.seed = shield.seed * 1664525u + 1013904223u;
  return (float)(shield.seed >> 8) / 16777216.f;
}
static void hitGlass(float x, float y, float radius, float age) {
  if (shield.count == MAX_BEADS)
    return;
  float radiusScale = radius / 3.7f;
  float life = 40 + 164 * glassRandom();
  Bead *b = &shield.drop[shield.count++];
  *b = (Bead){x, y, 0, 0, radius, .33f + glassRandom() * .48f, age * life, life + 28 * radiusScale};
}
static void freshGlass(void) {
  shield.seed = 19530607;
  shield.count = shield.joins = shield.splashes = 0;
  shield.hit = 0;
  shield.dirty = 1;
}
// The rear contact patch passes the rider. One fan per crossing.
// Spray begins on the passing side. Most large beads stay there.
static void catchSpray(const Race *r, float previous, float turn) {
  if (r->mode != SQUALL || r->phase != RIDING)
    return;
  for (int i = 0; i < CARS; ++i) {
    float axle = traffic(i, r->ticks) + 1.41f;
    if (axle > r->s || traffic(i, r->ticks - 1) + 1.41f <= previous)
      continue;
    float across = lane(i) - r->x;
    float side = copysignf(1, across);
    float intensity = ease((2.91f - fabsf(across)) / 1.42f);
    intensity *= fmaxf(.1f, 1 + .53f * turn * side);
    if (intensity <= .01f)
      continue;
    shield.hit = side * fminf(1, intensity);
    shield.splashes++;
    shield.dirty = 1;
    int count = (int)(101 * intensity);
    for (int k = 0; k < count && shield.count < MAX_BEADS; k++) {
      float reach = glassRandom(), rise = glassRandom(), u = glassRandom();
      float x = side * (.507f - .651f * reach * reach - .165f * turn * side);
      float y = .84f - .719f * rise * (.64f + reach) + .181f * glassRandom();
      hitGlass((.5f + x) * GLASS_W, y * GLASS_H, 1.04f + 5.06f * u * u * u, 0);
      Bead *b = &shield.drop[shield.count - 1];
      b->vx = side * (-1.6f - 4.51f * reach);
      b->vy = -3.68f * rise;
    }
  }
}
static void wetGlass(const Race *r, float headTurn, float headDip) {
  if (r->mode != SQUALL)
    return;
  shield.hit *= .89f;
  int n = !r->ticks ? 119 : 1 + (glassRandom() < r->speed * .027f);
  for (int i = 0; i < n; i++) {
    float x = glassRandom() * GLASS_W, y = glassRandom() * GLASS_H;
    float u = glassRandom();
    float radius = .64f + 3.78f * u * u * u * u;
    hitGlass(x, y, radius, !r->ticks ? glassRandom() : 0);
  }
  float turn = .62f * headTurn + .22f * r->plant;
  float flow = r->speed * r->speed * .0018f;
  for (int i = shield.count - 1; i >= 0; i--) {
    Bead *b = &shield.drop[i];
    if (++b->age >= b->life || b->x < -10 || b->x > GLASS_W + 10 || b->y < -10 || b->y > GLASS_H + 10) {
      *b = shield.drop[--shield.count];
      continue;
    }
    float dx = b->x / GLASS_W - .5f, dy = b->y / GLASS_H - .5f;
    float slip = fmaxf(0, b->r * .327f - b->contact);
    // Rising out of a tuck puts the helmet in clean air.
    // Expose the visor to shed pinned drops at speed.
    float clear = r->airBrake * flow;
    float air = (slip + .58f * clear) * flow;
    float side = air * (dx * 1.22f + turn) + r->lean * .09f * slip;
    float lift = air * (dy * .54f - .427f - .18f * headDip) + slip * .268f;
    b->vx = .897f * b->vx + side;
    b->vy = .897f * b->vy + lift;
    float stride = hypotf(b->vx, b->vy);
    if (stride > 2.6f && b->r > 2 && glassRandom() < .211f) {
      hitGlass(b->x, b->y, .61f + .456f * glassRandom(), .625f);
      b->r -= .044f;
    }
    b->x += b->vx;
    b->y += b->vy;
    // Two intersecting spherical caps pool their water. Leave enough
    // surface tension for little beads to stick to the incoming drop.
    for (int j = i - 1; j >= 0; j--) {
      Bead *other = &shield.drop[j];
      float spread = .86f * (b->r + other->r);
      float x = b->x - other->x, y = b->y - other->y;
      if (x * x + y * y >= spread * spread)
        continue;
      float a = b->r * b->r * b->r, c = other->r * other->r * other->r;
      float share = a / (a + c);
      other->x += x * share;
      other->y += y * share;
      other->vx += (b->vx - other->vx) * share;
      other->vy += (b->vy - other->vy) * share;
      other->r = fminf(6.4f, cbrtf(a + c));
      other->age = fminf(other->age, b->age);
      shield.joins++;
      *b = shield.drop[--shield.count];
      break;
    }
  }
  shield.dirty = 1;
}
static void paintGlass(uint8_t *field) {
  if (!shield.dirty)
    return;
  shield.dirty = 0;
  memset(field, 0, GLASS_W * GLASS_H * 4);
  for (int k = 0; k < shield.count; ++k) {
    Bead *b = &shield.drop[k];
    float scale = ease(b->age / 3) * ease((b->life - b->age) / 21);
    float radius = b->r * (.79f + .21f * scale);
    float speed = hypotf(b->vx, b->vy);
    float ax = speed > .001f ? b->vx / speed : 0;
    float ay = speed > .001f ? b->vy / speed : 1;
    float trail = radius + fminf(speed * .88f, 7);
    int extent = (int)ceilf(trail + 1);
    for (int y = (int)b->y - extent; y <= (int)b->y + extent; ++y)
      for (int x = (int)b->x - extent; x <= (int)b->x + extent; ++x) {
        if ((unsigned)x >= GLASS_W || (unsigned)y >= GLASS_H)
          continue;
        float dx = x + .5f - b->x, dy = y + .5f - b->y;
        float along = ax * dx + ay * dy;
        float shift = along < 0 ? along * (radius / trail - 1) : 0;
        float nx = (dx + shift * ax) / radius, ny = (dy + shift * ay) / radius;
        float r2 = nx * nx + ny * ny;
        if (r2 >= 2.25f)
          continue;
        float fade = scale * ease((1.23f - sqrtf(r2)) * 1.74f);
        uint8_t *p = field + 4 * (y * GLASS_W + x);
        if (p[3] >= 255 * fade)
          continue;
        // Premultiply the normal to keep the dry texels neutral
        // under bilinear filtering. B gives a proxy for thickness.
        p[0] = (uint8_t)((127.5f + 101.f * nx) * fade);
        p[1] = (uint8_t)((127.5f + 101.f * ny) * fade);
        p[2] = (uint8_t)(255 * fade * fminf(1, radius * .22f));
        p[3] = (uint8_t)(255 * fade);
      }
  }
}
