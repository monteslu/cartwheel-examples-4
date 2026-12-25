typedef struct {
  t3_mesh *mesh, *shadow;
  const uint8_t *poses;
  unsigned stride;
} Motion;
typedef struct {
  Motion suit, jersey;
  t3_object *body;
} Rig;
static Rig rigs[2];
static cw_res kit;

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
// skate.bin stores indexed parts. Each header holds vertex, index and pose
// counts, followed by indices, UVs, and quantized positions and lighting.
static void partMesh(const uint8_t **cursor, int map, Motion *motion) {
  const cw_blob *asset = cw_res_blob(kit);
  size_t remaining = asset->len - (size_t)(*cursor - asset->data);
  if (remaining < 12)
    CW_FATAL("Missing Foreshore mesh header");
  const uint32_t *header = (const uint32_t *)*cursor;
  unsigned vertices = header[0], indices = header[1], frames = header[2];
  if (!vertices || vertices > MAXV || !indices || indices % 3 || indices > 300000 ||
      frames != 4u ||
      12 + indices * 4 + vertices * 8 + frames * ((vertices * 9 + 3) & ~3u) > remaining)
    CW_FATAL("Invalid Foreshore mesh size");
  const uint32_t *idx = header + 3;
  const uint8_t *coords = (const uint8_t *)(idx + indices);
  const uint8_t *data = coords + vertices * sizeof *uv;
  unsigned step = (vertices * 9 + 3) & ~3u;
  *cursor = data + frames * step;
  if (motion) {
    motion->poses = data;

    motion->stride = step;
  }
  material(map);
  samplePose(data, vertices, xyz, rgb);
  memcpy(uv, coords, vertices * sizeof *uv);
  n = vertices;
  t3_mesh *mesh = (t3_mesh *)flush();
  t3_attribute *index = t3_attribute_new(T3_UINT32, idx, indices, 1);
  t3_geometry_set_index(mesh->geometry, index);
  material(PLAIN);
  for (unsigned i = 0; i < vertices; i++)
    rgb[i] = t3_color_hex(0x372e38);
  n = vertices;
  motion->shadow = (t3_mesh *)flush();
  t3_geometry_set_index(motion->shadow->geometry, index);
  motion->shadow->geometry->attributes[T3_ATTR_POSITION]->usage = T3_DYNAMIC_DRAW;
  t3_release(index);
  if (motion) {
    motion->mesh = mesh;
    mesh->geometry->attributes[T3_ATTR_POSITION]->usage = T3_DYNAMIC_DRAW;
    mesh->geometry->attributes[T3_ATTR_COLOR]->usage = T3_DYNAMIC_DRAW;
  }
}
static void skater(Rig *r) {
  const uint8_t *data = cw_res_blob(kit)->data;
  parent = r->body = mount((t3_object *)world, 0, 0, 0);
  partMesh(&data, SUIT, &r->suit);
  partMesh(&data, PLAIN, &r->jersey);
  material(PLAIN);
  for (int i = -20; i < 20; i++) {
    float a = .025f * i, b = a + .025f;
    float x = .137f * sqrtf(fmaxf(0, 1 - powf(2 * a, 8))), y = .137f * sqrtf(fmaxf(0, 1 - powf(2 * b, 8)));
    panel(PT(-x, .108f, a), PT(x, .108f, a), PT(y, .108f, b), PT(-y, .108f, b), t3_color_hex(0x252128));
    for (int k = -1; k <= 1; k += 2)
      panel(PT(k * x, .108f, a), PT(k * x, .089f, a), PT(k * y, .089f, b), PT(k * y, .108f, b),
            t3_color_hex(0xfaca7c));
  }
  for (int k = -1; k <= 1; k += 2) {
    float z = k * .34f;
    shadow(-.035f, z + .036f, .22f, .09f);
    rod(PT(-.142f, .047f, z), PT(.142f, .047f, z), .02f, .02f, 0xcacccc, 10);
    rod(PT(0, .05f, z), PT(0, .095f, z), .036f, .047f, 0x999999, 10);
    for (int j = -1; j <= 1; j += 2)
      rod(PT(j * .096f, .047f, z), PT(j * .16f, .047f, z), .045f, .045f, 0xff5721, 16);
  }
  flush();
}
static void motion(Motion *m, float tuck, float slide, float steer, Tint tint, float angle) {
  t3_attribute *p = m->mesh->geometry->attributes[T3_ATTR_POSITION];
  t3_attribute *c = m->mesh->geometry->attributes[T3_ATTR_COLOR];
  P *v = p->array;
  Tint *color = c->array;
  samplePose(m->poses, p->count, v, color);
  float w[] = {0, tuck, slide * (.5f - .5f * steer), slide * (.5f + .5f * steer)};
  for (int j = 1; j < 4; j++) {
    if (w[j] < .001f)
      continue;
    samplePose(m->poses + j * m->stride, p->count, xyz, rgb);
    for (int i = 0; i < p->count; i++) {
      v[i] = add(mul(v[i], 1 - w[j]), mul(xyz[i], w[j]));
      color[i].r += (rgb[i].r - color[i].r) * w[j];
      color[i].g += (rgb[i].g - color[i].g) * w[j];
      color[i].b += (rgb[i].b - color[i].b) * w[j];
    }
  }
  for (int i = 0; i < p->count; i++) {
    v[i].x += fmaxf(0, v[i].y - .18f) * .18f * steer;
    color[i].r *= tint.r;
    color[i].g *= tint.g;
    color[i].b *= tint.b;
  }
  t3_attribute *shadow = m->shadow->geometry->attributes[T3_ATTR_POSITION];
  P *ground = shadow->array;
  float dx = -1.84f * sinf(.56f + angle), dz = 1.84f * cosf(.56f + angle);
  for (int i = 0; i < p->count; i++)
    ground[i] = PT(v[i].x + dx * v[i].y, .003f, v[i].z + dz * v[i].y);
  shadow->version++;
  p->version++;
  c->version++;
}
