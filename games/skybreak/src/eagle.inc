// A golden eagle rides the updraft off the first bluff. The trigger is in
// the ride history. A stopped rider sees the bird keep flying, and replay
// can wind the wingbeat all the way back to the upstroke.
enum { PLUMAGE = 14000 };
static t3_mesh *eagle;
static P farPrimary;
typedef struct {
  P origin, forward, right, up;
  P *position;
  Tint *colour;
  int n;
  float open, elbow, wrist, twist, sun;
} Glide;
static void launchEagle(void) {
  material(PLAIN);
  memset(xyz, 0, sizeof(P) * PLUMAGE);
  memset(rgb, 0, sizeof(Tint) * PLUMAGE);
  n = PLUMAGE;
  eagle = (t3_mesh *)flush();
  eagle->base.frustum_culled = false;
  eagle->base.visible = false;
  eagle->geometry->attributes[T3_ATTR_POSITION]->usage = T3_DYNAMIC_DRAW;
  eagle->geometry->attributes[T3_ATTR_COLOR]->usage = T3_DYNAMIC_DRAW;
}
static P plumage(const Glide *f, float x, float y, float z) {
  return add(f->origin, add(mul(f->right, x), add(mul(f->up, y), mul(f->forward, z))));
}
static void pinion(Glide *f, P a, P b, P c, P d, Tint hue, float band) {
  P nrm = t3_vec3_normalize(cross(t3_vec3_sub(b, a), t3_vec3_sub(d, a)));
  float beam = dot(day.direction, nrm);
  // A feather lets a little warm light through the trailing edge.
  Tint base = irradiance(hue, f->sun * (.17f + .59f * fabsf(beam)), .47f);
  base = lit(base, .74f + .26f * fabsf(dot(nrm, f->up)));
  int k = f->n;
  if (k + 6 > PLUMAGE)
    CW_FATAL("Skybreak wing vertex budget exceeded");
  f->n += 6;
  P *p = &f->position[k];
  Tint *t = &f->colour[k];
  p[0] = p[3] = a;
  p[1] = b;
  p[2] = p[4] = c;
  p[5] = d;
  t[0] = t[3] = base;
  t[1] = lit(base, 1.07f);
  t[2] = t[4] = lit(base, band);
  t[5] = lit(base, band * .93f);
}
// Spanwise elbow and wrist rotations, followed by the washout of the
// primary quills. Both wings use one handedness-independent rest shape.
static P airfoil(const Glide *f, int side, float span, float sweep, float y) {
  float arm = fminf(span, .632f), hand = span - arm;
  float angle = f->wrist + .051f * hand;
  float x = arm * cosf(f->elbow) + hand * cosf(angle);
  y += arm * sinf(f->elbow) + hand * sinf(angle);
  y += f->twist * hand * sweep + .081f * hand * hand;
  return plumage(f, side * x, y, sweep - f->open * hand);
}
static void vane(Glide *f, int side, float sx, float sz, float tx, float tz, float width, float height,
                 Tint root, Tint tip) {
  float dx = tx - sx, dz = tz - sz;
  float k = width / sqrtf(dx * dx + dz * dz);
  P a = airfoil(f, side, sx + dz * k * .47f, sz - dx * k * .47f, height);
  P b = airfoil(f, side, sx - dz * k * .47f, sz + dx * k * .47f, height + .002f);
  for (int n = 1; n <= 6; n++) {
    float t = n == 6 ? 1.f : n * .187f;
    float half = k * (.49f + .49f * sinf(3.07f * t)) * sqrtf(1 - t * t * .999f);
    float x = sx + t * dx + .036f * t * (1 - t), z = sz + t * dz + .053f * t * (1 - t);
    float rise = height + .017f * sinf(t * 3.14f) - .027f * t * t;
    P c = airfoil(f, side, x - dz * half, z + dx * half, rise + .004f);
    P d = airfoil(f, side, x + dz * half, z - dx * half, rise);
    pinion(f, a, b, c, d, n <= 3 ? root : tip, n == 6 ? .67f : 1);
    a = d;
    b = c;
  }
}
static void spread(Glide *f, int side) {
  // Overlapping secondaries form a scalloped inner edge. Beyond the
  // wrist the primaries separate and the tips bend up in the air stream.
  for (int i = 0; i < 14; i++) {
    float t = i / 13.f;
    float x = .061f + .048f * i, stop = -.228f - .077f * sinf(3.52f * t) - .039f * t;
    vane(f, side, x, .063f + .07f * t, x + .13f * t, stop, .052f, .007f - .0012f * i, t3_color_hex(0x6a4930),
         lit(t3_color_hex(0x332724), .84f + .28f * cosf(i * 4.3f)));
  }
  static const float fingers[][2] = {{.81f, -.267f},   {.86f, -.248f},   {.916f, -.245f},  {.974f, -.245f},
                                     {1.045f, -.242f}, {1.086f, -.201f}, {1.134f, -.129f}, {1.112f, -.047f},
                                     {1.081f, .034f},  {1.015f, .113f},  {.916f, .151f}};
  for (int i = 0; i < 11; i++) {
    float reach = .638f + .017f * i;
    float u = fingers[i][0], v = fingers[i][1];
    vane(f, side, reach, .007f + .014f * i, u, v, .049f - .00095f * i, .002f + .00083f * i,
         t3_color_hex(i > 2 ? 0xb2a592 : 0x80634a), lit(t3_color_hex(0x251f1d), .83f + .3f * sinf(i * 2.8f)));
    // Sample an actual vertex, after all articulation, for replay checks.
    if (side < 0 && i == 6)
      farPrimary = f->position[f->n - 1];
  }
  // The convex leading edge covers the shafts and keeps a thickness in
  // the silhouette even when looking straight along the glide.
  P prev[7];
  for (int j = 0; j <= 18; j++) {
    float t = j / 18.f, x = .048f + .804f * t;
    float leading = .104f + .038f * sinf(2.63f * t) + .025f * sinf(8.81f * t);
    float chord = .296f + .033f * sinf(3.54f * t) - .221f * t * t * t;
    P here[7];
    for (int k = 0; k < 7; k++) {
      float u = k <= 4 ? k * .25f : (7 - k) / 3.f;
      float y = (k <= 4 ? 1 : -.71f) * (.029f - .014f * t) * sinf(3.14159f * sqrtf(u));
      here[k] = airfoil(f, side, x, leading - chord * u, .011f + y);
    }
    if (j)
      for (int k = 0; k < 7; k++) {
        int next = (k + 1) % 7;
        Tint pigment = t3_color_hex(k == 0 ? 0x80664b : k == 1 ? 0x614934 : k < 4 ? 0x4a3327 : 0x342721);
        pinion(f, prev[k], here[k], here[next], prev[next], lit(pigment, .94f + .12f * cosf(j * 2.57f)),
               .83f);
      }
    memcpy(prev, here, sizeof prev);
  }
}
static void plumageBody(Glide *f) {
  // Tail fan, dark terminal band, tawny nape and a hooked bill.
  for (int j = -6; j <= 6; j++) {
    float a = j * .069f;
    vane(f, a < 0 ? -1 : 1, .012f + .068f * fabsf(a), -.181f, .004f + fabsf(.312f * sinf(a)),
         -.195f - .297f * cosf(a), .034f, -.007f - .0005f * abs(j), t3_color_hex(0xc3b7a3),
         t3_color_hex(0x312422));
  }
  static const struct {
    float z, y, w, h;
    unsigned tone;
  } rings[] = {{-.311f, .008f, .015f, .014f, 0x251d19},  {-.229f, .008f, .067f, .05f, 0x403029},
               {-.101f, -.012f, .108f, .087f, 0x513729}, {.019f, -.017f, .119f, .106f, 0x4e3524},
               {.119f, .003f, .107f, .103f, 0x573d29},   {.187f, .028f, .077f, .072f, 0x8d6536},
               {.237f, .044f, .063f, .067f, 0xac7b3f},   {.279f, .044f, .056f, .062f, 0x84552c},
               {.309f, .036f, .047f, .046f, 0x4f3521},   {.331f, .033f, .026f, .022f, 0xd19637},
               {.362f, .03f, .019f, .014f, 0x5f4936},    {.373f, .014f, .01f, .012f, 0x282021},
               {.369f, .002f, .002f, .002f, 0x20191a}};
  P prev[16];
  for (unsigned j = 0; j < sizeof rings / sizeof *rings; j++) {
    P row[16];
    for (int k = 0; k < 16; k++) {
      float a = k * .39269908f;
      row[k] = plumage(f, rings[j].w * cosf(a), rings[j].y + rings[j].h * sinf(a), rings[j].z);
    }
    if (j)
      for (int k = 0; k < 16; k++) {
        int q = (k + 1) % 16;
        float c = .82f + .37f * sinf((k + .5f) * .39269908f);
        unsigned col = (j == 8 && (k == 0 || k == 7)) ? 0x161316 : rings[j].tone;
        pinion(f, prev[k], prev[q], row[q], row[k], lit(t3_color_hex(col), c), 1.17f);
      }
    memcpy(prev, row, sizeof prev);
  }
}
static void overflight(void) {
  float elapsed = (g.tick - g.eagleTick) / 60.f;
  eagle->base.visible = g.eagleTick && elapsed >= 0 && elapsed < 21;
  if (!eagle->base.visible)
    return;
  // A banked turn over the lip, then a tangent glide away over the
  // valley. The bird flies independently of steering and pedal speed.
  // Begin below the near bluff so the bird rises into sight over
  // the grass. Continue down the valley, past the second bend.
  float dt = elapsed - 5.55f;
  float turn = fmaxf(-1.49f, fminf(1.49f, dt * .474f));
  float tail = dt * .474f - turn;
  float forward = 6.55f + 27.3f * (sinf(turn) + tail * cosf(turn));
  float side = -4.76f - 27.3f * (1 - cosf(turn) + tail * sinf(turn));
  float h = .29f * dt - 1.36f * dt * dt;
  float heading = crownAxis(47) + .109f;
  P at = add(centerline(47), add(along(heading, forward), lateral(heading, side)));
  at.y = elevation(route, 47) + 3.79f + h;
  float yaw = heading - turn;
  P fwd = unit(add(along(yaw, 12.94f), PT(0, .29f - 2.72f * dt, 0)));
  P starboard = lateral(yaw, 1);
  P normal = cross(starboard, fwd);
  // Bank to balance the centripetal acceleration, and relax the
  // shoulders as the wings come level over open air.
  float bank = .561f * turnProgress((3.45f - fabsf(dt)) * 2.14f);
  P wing = add(mul(starboard, cosf(bank)), mul(normal, sinf(bank)));
  float phase = (dt + 2.46f) * 16.5f;
  float beat = turnProgress((-.67f - dt) * 1.5f) * turnProgress((dt + 3.58f) * 1.6f);
  float span = turnProgress((dt - .7f) * .81f);
  float tilt = .034f * sinf(phase * .217f);
  Glide bird = {.origin = at,
                .forward = fwd,
                .right = wing,
                .up = cross(wing, fwd),
                .sun = cloudCover(at),
                .elbow = .109f + tilt + beat * .42f * sinf(phase),
                .wrist = .022f + tilt + .62f * beat * sinf(phase - 1.07f) - .31f * span,
                .twist = .12f + beat * .67f * cosf(phase),
                .open = .06f + .56f * span};
  t3_attribute *pos = eagle->geometry->attributes[T3_ATTR_POSITION];
  t3_attribute *colour = eagle->geometry->attributes[T3_ATTR_COLOR];
  bird.position = pos->array;
  bird.colour = colour->array;
  spread(&bird, -1);
  spread(&bird, 1);
  plumageBody(&bird);
  eagle->geometry->draw_count = bird.n;
  ++pos->version;
  ++colour->version;
}
