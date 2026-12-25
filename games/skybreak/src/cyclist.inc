// The two riders share bind data. Each gets a separate set of moving
// joints, with the pedal, crank and leg samples driven by one phase.
typedef struct {
  t3_mesh *mesh;
  const uint8_t *poses;
  unsigned poseCount, stride;
} Motion;
typedef struct {
  Motion suit, jersey;
  t3_object *front, *rear, *crank, *left, *right;
} Rig;
static Rig rigs[2];
static cw_res kit;

static t3_object *playerShadow, *rivalShadow;
static t3_object *mount(t3_object *root, float x, float y, float z) {
  t3_object *part = t3_object_new();
  t3_object_add(root, part);
  t3_object_set_position(part, x, y, z);
  t3_release(part);
  return part;
}
static void samplePose(const uint8_t *data, int count, P *points, Tint *colors) {
  const int16_t *p = (const int16_t *)data;
  const uint8_t *c = data + 6 * count;
  for (int i = 0; i < count; i++, p += 3, c += 3) {
    points[i] = PT(p[0] * .0001f, p[1] * .0001f, p[2] * .0001f);
    colors[i] = (Tint){c[0] / 156.f, c[1] / 156.f, c[2] / 156.f};
  }
}
// ride.bin stores indexed parts. Each header holds vertex, index and pose
// counts, followed by indices, UVs, and quantized positions and lighting.
static void partMesh(const uint8_t **cursor, int map, Motion *motion) {
  const cw_blob *asset = cw_res_blob(kit);
  size_t remaining = asset->len - (size_t)(*cursor - asset->data);
  if (remaining < 12)
    CW_FATAL("Missing Skybreak mesh header");
  const uint32_t *header = (const uint32_t *)*cursor;
  unsigned vertices = header[0], indices = header[1], frames = header[2];
  if (!vertices || vertices > MAXV || !indices || indices % 3 || indices > 300000 ||
      frames != (motion ? 24u : 1u) ||
      12 + indices * 4 + vertices * 8 + frames * ((vertices * 9 + 3) & ~3u) > remaining)
    CW_FATAL("Invalid Skybreak mesh size");
  const uint32_t *idx = header + 3;
  const uint8_t *coords = (const uint8_t *)(idx + indices);
  const uint8_t *data = coords + vertices * sizeof *uv;
  unsigned step = (vertices * 9 + 3) & ~3u;
  *cursor = data + frames * step;
  if (motion) {
    motion->poses = data;
    motion->poseCount = frames;
    motion->stride = step;
  }
  material(map);
  samplePose(data, vertices, xyz, rgb);
  memcpy(uv, coords, vertices * sizeof *uv);
  n = vertices;
  t3_mesh *mesh = (t3_mesh *)flush();
  t3_attribute *index = t3_attribute_new(T3_UINT32, idx, indices, 1);
  t3_geometry_set_index(mesh->geometry, index);
  t3_release(index);
  if (motion) {
    motion->mesh = mesh;
    mesh->geometry->attributes[T3_ATTR_POSITION]->usage = T3_DYNAMIC_DRAW;
    mesh->geometry->attributes[T3_ATTR_COLOR]->usage = T3_DYNAMIC_DRAW;
  }
}
static void fittings(const uint8_t **cursor, t3_object *node) {
  parent = node;
  partMesh(cursor, BIKE, NULL);
  partMesh(cursor, PLAIN, NULL);
}
static t3_object *bike(bool local) {
  Rig *rig = &rigs[local];
  if (!cw_res_blob(kit))
    CW_FATAL("Missing Skybreak rider data");
  const uint8_t *cursor = cw_res_blob(kit)->data;
  t3_object *body = mount((t3_object *)world, 0, 0, 0);
  parent = body;
  partMesh(&cursor, SUIT, &rig->suit);
  partMesh(&cursor, local ? JERSEY : PLAIN, &rig->jersey);
  fittings(&cursor, body);
  rig->front = mount(body, 0, .372f, -.799f);
  rig->rear = mount(body, 0, .372f, .433f);
  fittings(&cursor, rig->front);
  fittings(&cursor, rig->rear);
  rig->crank = mount(body, 0, .342f, 0);
  parent = rig->crank;
  partMesh(&cursor, PLAIN, NULL);
  rig->left = mount(rig->crank, .105f, 0, .17f);
  rig->right = mount(rig->crank, -.105f, 0, -.17f);
  fittings(&cursor, rig->left);
  fittings(&cursor, rig->right);
  parent = body;
  material(PLAIN);
  opacity = .39f;
  for (int j = 0; j < 24; j++) {
    float a = j * .2617994f, b = a + .2617994f;
    tri(PT(0, .044f, 0), PT(.30f * cosf(a), .044f, 1.02f * sinf(a)),
        PT(.30f * cosf(b), .044f, 1.02f * sinf(b)), t3_color_hex(0x241620));
  }
  t3_object *shadow = flush();
  if (local)
    playerShadow = shadow;
  else
    rivalShadow = shadow;
  parent = (t3_object *)world;
  opacity = 1;
  return body;
}
static void animate(Motion *motion, float phase, bool red);
static void pedal(Rig *rig, float phase, float distance) {
  t3_object_set_rotation(rig->front, -distance / .372f, 0, 0);
  t3_object_set_rotation(rig->rear, -distance / .372f, 0, 0);
  t3_object_set_rotation(rig->crank, -phase, 0, 0);
  t3_object_set_rotation(rig->left, phase, 0, 0);
  t3_object_set_rotation(rig->right, phase, 0, 0);
  animate(&rig->suit, phase, false);
  animate(&rig->jersey, phase, rig == &rigs[0]);
}
static void animate(Motion *motion, float phase, bool red) {
  const uint8_t *poses = motion->poses;
  unsigned poseCount = motion->poseCount, stride = motion->stride;
  t3_attribute *pos = motion->mesh->geometry->attributes[T3_ATTR_POSITION];
  t3_attribute *col = motion->mesh->geometry->attributes[T3_ATTR_COLOR];
  float t = phase * (poseCount / 6.2831853f);
  unsigned frame = (unsigned)t % poseCount;
  samplePose(poses + frame * stride, pos->count, xyz, rgb);
  samplePose(poses + (frame + 1) % poseCount * stride, pos->count, pos->array, col->array);
  float w = t - floorf(t);
  for (int i = 0; i < pos->count; i++) {
    P *v = (P *)pos->array + i;
    Tint *c = (Tint *)col->array + i;
    *v = add(mul(xyz[i], 1 - w), mul(*v, w));
    c->r = rgb[i].r + w * (c->r - rgb[i].r);
    c->g = rgb[i].g + w * (c->g - rgb[i].g);
    c->b = rgb[i].b + w * (c->b - rgb[i].b);
    if (red) {
      c->g *= .024f;
      c->b *= .013f;
    }
  }
  pos->version++;
  col->version++;
}
