// Coastal safety flags mark the approach to the Cup timing gate.
// In launch order they carry sunrise, wing and breaking-wave motifs.
static const struct {
  float s, x, top, width;
  unsigned ink, trim, pip;
} colours[] = {
    {967, 4.71f, 4.08f, .95f, 0xee4723, 0xffd871, 0x171c31},
    {1004, -4.54f, 3.67f, .933f, 0x132548, 0x5fcedf, 0xf3e3c2},
    {1032, 4.75f, 4.19f, .887f, 0xffe6ac, 0xf83a14, 0x152441},
    {1065, -4.61f, 3.83f, 1.11f, 0x0d766f, 0x87edf2, 0xfcf3d8},
    {1083, 4.76f, 4.42f, .954f, 0x23385a, 0xf6611f, 0xfaf1e1},
    {1103, -4.53f, 4.17f, 1.053f, 0xe64724, 0x192745, 0xffdb7d},
    {1111, 4.67f, 3.88f, .907f, 0xffb62b, 0xf33b19, 0x16192e},
    {1132, -4.6f, 4.61f, 1.09f, 0x142441, 0xffb21b, 0xef3f1c},
    {1144, 4.76f, 4.29f, .995f, 0xed4624, 0xffe5b3, 0x182f44},
};
enum {
  FLAGS = sizeof colours / sizeof *colours,
  STREAM = 15,
  DROP = 46,
  STITCH = STREAM + 1,
  CLOTH_POINTS = STITCH * (DROP + 1),
  FLAG_POINTS = FLAGS * CLOTH_POINTS,
  DIAL_PARTS = 5 * 7 + 3,
  LIGHT_VERTICES = 12
};
static struct {
  t3_object *rig;
  t3_material *paint, *fabric;
  P anchors[FLAGS];
  t3_attribute *points, *folds, *display;
  int readout;
} meet;

// Integrate unit length strips outward from each luff. A gust can
// furl the edge but cannot stretch the fabric. The same tick gives
// exactly the same shape when seeking in the finish camera.
static void flyFlags(float t, bool wet) {
  P *positions = meet.points->array, *normals = meet.folds->array;
  for (int k = 0; k < FLAGS; k++) {
    float phase = k * 2.48f + colours[k].s * .071f;
    float speed = wet ? 1.42f : 1;
    float wind = speed * t;
    float gust = sinf(1.527f * wind + phase);
    float high = colours[k].top - .97f;
    float angle = .408f + .261f * gust + .218f * sinf(.911f * wind + .149f * colours[k].s);
    int root = k * CLOTH_POINTS;
    for (int i = 0; i <= DROP; i++) {
      float v = i / (float)DROP;
      float trim = 1 - .196f * v * v - .419f * powf(1 - v, 14);
      float span = colours[k].width * trim / STREAM;
      float wave = phase - wind * (7.1f + .127f * k) + 3.6f * v + .75f * sinf(5 * v + phase);
      float torsion = .233f * sinf(3.112f * wind - phase - 4.51f * v);
      P p = add(meet.anchors[k], PT(-.03f, colours[k].top - high * v, 0));
      positions[root + i * STITCH] = p;
      for (int j = 1; j <= STREAM; j++) {
        float u = (j - .5f) / STREAM;
        float fold = (.38f + .381f * u) * sinf(wave + 5.97f * u);
        float curl = .17f * u * sinf(16.3f * u + 12.7f * v + 1.733f * wave);
        float yaw = angle + torsion + fold + curl;
        float pitch = .147f * sinf(.67f * wave + 6 * u) - .107f - .188f * u + (wet ? .109f : .039f) * gust;
        float along = span * cosf(pitch);
        p = add(p, PT(-along * cosf(yaw), span * sinf(pitch), along * sinf(yaw)));
        positions[root + i * STITCH + j] = p;
      }
    }
    for (int i = 0; i <= DROP; i++)
      for (int j = 0; j <= STREAM; j++) {
        int at = root + i * STITCH + j;
        P along = t3_vec3_sub(positions[at + (j != STREAM)], positions[at - (j != 0)]);
        P down = t3_vec3_sub(positions[at + (i != DROP) * STITCH], positions[at - (i != 0) * STITCH]);
        normals[at] = unit(cross(along, down));
      }
  }
  meet.points->version++;
  meet.folds->version++;
}
static void hangCloth(t3_object *group, t3_attribute **positions, t3_attribute **normals, uint32_t *faces,
                      int count, int points, t3_vec4 *print, Tint *base, Tint *trim, Tint *pip) {
  t3_geometry *mesh = t3_geometry_new();
  t3_attribute *indices = t3_attribute_new(T3_UINT32, faces, count, 1);
  t3_geometry_set_index(mesh, indices);
  t3_release(indices);
  (*positions) = t3_attribute_new(T3_FLOAT32, xyz, points, 3);
  (*normals) = t3_attribute_new(T3_FLOAT32, xyz, points, 3);
  (*positions)->usage = (*normals)->usage = T3_DYNAMIC_DRAW;
  t3_geometry_set_attribute(mesh, T3_ATTR_POSITION, (*positions));
  t3_geometry_set_named_attribute(mesh, "fold", (*normals));
  named(mesh, "pattern", print, points, 4);
  named(mesh, "inkBase", base, points, 3);
  named(mesh, "inkTrim", trim, points, 3);
  named(mesh, "inkPip", pip, points, 3);
  t3_mesh *silk = t3_mesh_new(mesh, meet.fabric);
  t3_object_add(group, silk);
  cast(silk);
  t3_release((*positions));
  t3_release((*normals));
  t3_release(mesh);
  t3_release(silk);
}
static void makeFlags(void) {
  for (int i = 0; i < FLAGS; i++) {
    float s = colours[i].s, x = colours[i].x;
    P a = meet.anchors[i] = PT(road(s) + x, height(s, x), -s);
    float h = colours[i].top;
    coating = IRON;
    rod(add(a, PT(0, -.32f, 0)), add(a, PT(0, .23f, 0)), .192f, .135f, 0x383540, 12);
    rod(a, add(a, PT(0, h + .045f, 0)), .044f, .023f, 0xcfc4b8, 8);
    for (int j = 0; j < 4; j++) {
      float y = .954f + j * (h - .98f) / 3;
      rod(add(a, PT(0, y, 0)), add(a, PT(0, y + .046f, 0)), .047f, .047f, 0x222539, 7);
    }
    rod(add(a, PT(0, h + .028f, 0)), add(a, PT(0, h + .096f, 0)), .059f, .025f, 0xd8994a, 8);
  }
  cast((t3_mesh *)flush());
  static uint32_t faces[FLAGS * DROP * STREAM * 6];
  static t3_vec4 print[FLAG_POINTS];
  static Tint base[FLAG_POINTS], trim[FLAG_POINTS], pip[FLAG_POINTS];
  int count = 0;
  for (int k = 0; k < FLAGS; k++)
    for (int i = 0; i <= DROP; i++)
      for (int j = 0; j <= STREAM; j++) {
        int a = k * CLOTH_POINTS + i * STITCH + j;
        print[a] = (t3_vec4){j / (float)STREAM, i / (float)DROP, k, k % 3};
        base[a] = t3_color_hex(colours[k].ink);
        trim[a] = t3_color_hex(colours[k].trim);
        pip[a] = t3_color_hex(colours[k].pip);
        if (i < DROP && j < STREAM) {
          uint32_t face[] = {a, a + 1, a + STITCH, a + 1, a + 1 + STITCH, a + STITCH};
          memcpy(&faces[count], face, sizeof face);
          count += 6;
        }
      }
  _Static_assert(FLAG_POINTS <= MAXV, "Raise the staging buffer for more flags");

  static const cw_surface_param params[] = {BEAM_PARAMS, {"grain", CW_SURFACE_TEXTURE}};
  meet.fabric = layer("fssilk", params, sizeof params / sizeof *params);
  beam("fssilk", meet.fabric);
  cw_surface_set_texture(meet.fabric, "fssilk", "grain", grain);
  hangCloth(meet.rig, &meet.points, &meet.folds, faces, count, FLAG_POINTS, print, base, trim, pip);
  flyFlags(0, false);
}
static P dial(float x, float y, float z) { return add(at(FINISH, 0, 6.107f), PT(x, y, z)); }
// Tapered ends leave the separation between neighbouring bars visible.
static void barLED(float x, float y, float w, float h, bool vertical) {
  P points[6];
  for (int i = 0; i < 6; i++) {
    float u = i == 0 || i == 3 ? w : w - h;
    if (i >= 2 && i <= 4)
      u = -u;
    float v = i == 0 || i == 3 ? 0 : i < 3 ? h : -h;
    points[i] = dial(x + (vertical ? v : u), y + (vertical ? u : v), .102f);
  }
  for (int i = 1; i < 5; i++)
    tri(points[0], points[i], points[i + 1], WHITE);
}
static void makeDial(void) {
  P p = dial(0, 0, 0);
  coating = SLATE;
  block(p.x, p.y, p.z, 1.523f, .475f, .092f, 0x111220);
  coating = IRON;
  block(p.x, p.y + .463f, p.z + .076f, 1.565f, .027f, .211f, 0x494042);
  block(p.x, p.y - .471f, p.z, 1.536f, .023f, .125f, 0x625654);
  for (int side = -1; side <= 1; side += 2) {
    rod(at(FINISH, side * 1.24f, 5.18f), dial(side * 1.24f, -.318f, 0), .048f, .048f, 0xada49b, 8);
    rod(at(FINISH, side * .816f, 5.431f), dial(side * 1.31f, -.21f, 0), .027f, .027f, 0x706765, 8);
    // Photoelectric heads clamp to the two upright trusses.
    P sensor = at(FINISH, side * 4.175f, .866f);
    block(sensor.x, sensor.y, sensor.z, .114f, .088f, .133f, 0x252735);
    rod(sensor, add(sensor, PT(-side * .15f, 0, 0)), .067f, .054f, 0x8c8276, 9);
    coating = WINDOW_LIGHT;
    rod(add(sensor, PT(-side * .15f, 0, 0)), add(sensor, PT(-side * .158f, 0, 0)), .039f, .039f, 0xe63118,
        10);
    coating = IRON;
  }
  cast((t3_mesh *)flush());
  coating = WINDOW_LIGHT;
  const float slot[] = {-1.15f, -.493f, .011f, .668f, 1.172f};
  for (int d = 0; d < 5; d++) {
    float x = slot[d];
    for (int k = 0; k < 7; k++) {
      bool upright = k == 1 || k == 2 || k == 4 || k == 5;
      float dx = !upright ? 0 : k <= 2 ? .169f : -.169f;
      float dy = k == 0 ? .326f : k == 3 ? -.326f : k == 6 ? 0 : k == 1 || k == 5 ? .163f : -.163f;
      barLED(x + dx, dy, .156f, .032f, upright);
    }
  }
  barLED(-.823f, .147f, .041f, .033f, false);
  barLED(-.823f, -.147f, .041f, .033f, false);
  barLED(.339f, -.311f, .045f, .034f, false);
  t3_mesh *lights = (t3_mesh *)flush();
  meet.display = t3_geometry_get_named_attribute(lights->geometry, "marine");
  meet.display->usage = T3_DYNAMIC_DRAW;
}
static void buildEvent(void) {
  meet.rig = parent = mount((t3_object *)world, 0, 0, 0);
  meet.rig->visible = false;
  waterlinePaint();
  meet.paint = portPaint;
  material(MARINE);
  makeFlags();
  makeDial();
  coating = 0;
  material(PLAIN);
}
static void eventView(const Race *r, float time) {
  meet.rig->visible = (cup.state || r->mode == KNOCKOUT) && r->s > 573;
  if (!meet.rig->visible) {
    meet.readout = 0;
    return;
  }
  flyFlags(time, r->mode == SQUALL);
  int ticks = r->mode == SLALOM ? r->trial.clock : r->ticks;
  if (cup.state && cup.entry.round == CUP_FINAL)
    ticks = !match.heat || !match.launch || ticks < match.launch ? 0 : ticks - match.launch;
  int cs = meet.readout = (ticks * 5 + 1) / 3;
  int digits[] = {cs / 6000 % 10, cs / 1000 % 6, cs / 100 % 10, cs / 10 % 10, cs % 10};
  const unsigned char masks[] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
  t3_vec4 *colour = meet.display->array;
  for (int i = 0; i < DIAL_PARTS; i++) {
    bool on = i >= 35 || (masks[digits[i / 7]] & (1 << (i % 7)));
    t3_vec4 lamp = !on               ? (t3_vec4){.003f, .002f, .001f, WINDOW_LIGHT}
                   : r->phase == WON ? (t3_vec4){.145f, .692f, .583f, WINDOW_LIGHT}
                                     : (t3_vec4){.9f, .296f, .036f, WINDOW_LIGHT};
    for (int j = 0; j < LIGHT_VERTICES; j++)
      colour[i * LIGHT_VERTICES + j] = lamp;
  }
  meet.display->version++;
}
