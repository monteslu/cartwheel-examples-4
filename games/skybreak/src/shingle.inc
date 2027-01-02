// Angular slabs at the spring become flat rounded shingle after
// tumbling over the sills. Use the trail's actual supporting triangle
// for the bottom ring, including where the bank turns into the shelf.
static float pebble(Footing f, float r, float angle, float damp, float roll) {
  int points = r > .073f ? 8 : 5;
  BlockEdge skirt[8], belt[8];
  float width = .47f + rnd() * .45f, high = (.27f + rnd() * .47f) * roll;
  P major = add(mul(f.across, cosf(angle)), mul(f.uphill, sinf(angle)));
  P minor = cross(f.normal, major);
  float source = rnd();
  Tint base = source < .31f   ? (Tint){.528f, .397f, .272f}
              : source < .79f ? (Tint){.274f, .296f, .331f}
                              : (Tint){.62f, .618f, .546f};
  float beam = cloudCover(f.base);
  base = lit(base, (.54f + .69f * rnd()) * (1 - .52f * damp));
  P up = mul(f.normal, high * r);
  P top = add(add(f.base, up), mul(major, (.38f * rnd() - .19f) * r));
  BlockEdge cap = {top, f.normal, 1.04f, 0};
  for (int j = 0; j < points; ++j) {
    float a = 6.28318f * (j + .33f * rnd()) / points;
    P radius = add(mul(major, cosf(a)), mul(minor, width * sinf(a)));
    P delta = mul(radius, (.87f + .24f * rnd()) * r);
    skirt[j] = (BlockEdge){add(add(f.base, delta), mul(f.normal, -.37f * r)), unit(radius), .13f, 0};
    P lip = add(add(f.base, mul(delta, .86f)), mul(up, .39f + .37f * rnd()));
    belt[j] = (BlockEdge){lip, unit(add(radius, mul(f.normal, .77f))), .75f + rnd() * .16f, 0};
  }
  for (int i = 0; i < points; ++i) {
    int j = (i + 1) % points;
    fragmentFace(skirt[i], skirt[j], belt[i], base, beam);
    fragmentFace(belt[i], skirt[j], belt[j], base, beam);
    fragmentFace(belt[j], cap, belt[i], base, beam);
  }
  return r * high;
}
enum { PEBBLES = 1813 };
static int impressions;
static t3_vec4 gravelPrint[PEBBLES];
// The stream bed is persistent geometry. Imprint the same stones again
// each time their three-metre strip streams into view, even in reverse.
static void shingleShade(int id) {
  if (route != CROWNLINE || id < 33 || id > 35)
    return;
  for (int i = 0; i < impressions; ++i) {
    t3_vec4 p = gravelPrint[i];
    float t = p.x - id * METRES;
    if (t < 0 || t >= METRES)
      continue;
    Footing f = footing(t, p.y);
    imprint(t, p.y, f, p.z * 1.26f, p.w, cloudCover(f.base));
  }
}
static void fordGravel(void) {
  t3_vec4 spacing[PEBBLES];
  int made = 0;
  // The same three-metre bedding grid is used by wheel contact,
  // grass roots and their shadows. Generate it before streaming starts.
  for (int id = 33; id <= 35; ++id) {
    beginStrip(id);
    for (int i = 0; i < 5774 && made < PEBBLES; ++i) {
      float t = METRES * rnd();
      float s = id * METRES + t;
      if (s < 101.12f || s > 105.62f)
        continue;
      float x = 6 * rnd() - 3;
      if (fabsf(x) + .04f > shoulder(s, x > 0 ? 1 : -1))
        continue;
      Footing f = footing(t, x);
      float margin = fordMargin(f.base);
      float patch = tuftField(x * 1.94f - 2.6f * s, x * 1.47f + s);
      if (margin > .39f + .23f * patch || (margin > .05f && patch < -.16f))
        continue;
      // Wheel traffic keeps the middle clear of larger blocks.
      float cleft = turnProgress((fabsf(x - wheelRut(s)) - .12f) * 1.36f);
      float size = turnProgress((fabsf(x) - 1.24f) * .88f);
      float scale = rnd();
      float r = .012f + (.038f + cleft * .054f + size * .122f) * (scale * scale) * (1 + .39f * patch);
      float along = dot(t3_vec3_sub(f.base, springOrigin), springRun);
      bool buried = false;
      for (int j = made - 1; j >= 0; j--) {
        float dx = x - spacing[j].x;
        if (fabsf(dx) > .51f)
          continue;
        float dy = along - spacing[j].y;
        float gap = .75f * (r + spacing[j].z);
        if (dx * dx + dy * dy < gap * gap) {
          buried = true;
          break;
        }
      }
      if (buried)
        continue;
      spacing[made++] = (t3_vec4){x, along, r, 0};
      float angle = .39f * patch + (.53f + 1.54f * rnd()) * (rnd() - .5f);
      float rise = pebble(f, r, angle, turnProgress((.39f - margin) * 2), .73f + .53f * cleft);
      gravelPrint[made - 1] = (t3_vec4){s, x, r, rise};
    }
  }
  impressions = made;
}
