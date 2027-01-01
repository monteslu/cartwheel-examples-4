// The two riders share bind data. Each gets a separate set of moving
// joints, with the pedal, crank and leg samples driven by one phase.
enum { PEDAL_SAMPLES = 24 };
typedef struct {
  t3_mesh *mesh;
  const uint8_t *poses, *base, *head;
  unsigned poseCount, stride;
} Motion;
typedef struct {
  Motion parts[15];
  int count;
  t3_object *body;
  t3_mesh *shadow, *ambient;
  t3_object *front, *rear, *crank, *left, *right;
} Rig;
static Rig rigs[2];
static t3_object *helmetWheel;
static cw_res kit;

static t3_object *mount(t3_object *root, float x, float y, float z) {
  t3_object *part = t3_object_new();
  t3_object_add(root, part);
  t3_object_set_position(part, x, y, z);
  t3_release(part);
  return part;
}
// Each part has a shared albedo followed by positions and normals per pose.
static void partMesh(Rig *rig, const uint8_t **cursor, int map) {
  Motion *motion = &rig->parts[rig->count++];
  const cw_blob *asset = cw_res_blob(kit);
  size_t remaining = asset->len - (size_t)(*cursor - asset->data);
  if (remaining < 12)
    CW_FATAL("Missing Skybreak mesh header");
  const uint32_t *header = (const uint32_t *)*cursor;
  unsigned vertices = header[0], indices = header[1], frames = header[2];
  if (!vertices || vertices > MAXV || !indices || indices % 3 || indices > 300000 ||
      frames != (rig->count <= 2 || rig->count >= 14 ? 3u * PEDAL_SAMPLES : 1u) ||
      12 + indices * 4 + vertices * 8 + ((vertices * 3 + 3) & ~3u) + frames * ((vertices * 9 + 3) & ~3u) >
          remaining)
    CW_FATAL("Invalid Skybreak mesh size");
  const uint32_t *idx = header + 3;
  const uint8_t *coords = (const uint8_t *)(idx + indices);
  motion->base = coords + vertices * sizeof *uv;
  motion->poses = motion->base + ((vertices * 3 + 3) & ~3u);
  motion->stride = (vertices * 9 + 3) & ~3u;
  motion->poseCount = frames;
  *cursor = motion->poses + frames * motion->stride;
  material(map);
  const int16_t *p = (const int16_t *)motion->poses;
  for (unsigned i = 0; i < vertices; i++, p += 3) {
    xyz[i] = PT(p[0] * .0001f, p[1] * .0001f, p[2] * .0001f);
    rgb[i] = WHITE;
  }
  memcpy(uv, coords, vertices * sizeof *uv);
  n = vertices;
  t3_mesh *mesh = (t3_mesh *)flush();
  t3_attribute *index = t3_attribute_new(T3_UINT32, idx, indices, 1);
  t3_geometry_set_index(mesh->geometry, index);
  t3_release(index);
  motion->mesh = mesh;
  if (frames > 1)
    mesh->geometry->attributes[T3_ATTR_POSITION]->usage = T3_DYNAMIC_DRAW;
  mesh->geometry->attributes[T3_ATTR_COLOR]->usage = T3_DYNAMIC_DRAW;
}
static void fittings(Rig *rig, const uint8_t **cursor, t3_object *node) {
  parent = node;
  partMesh(rig, cursor, BIKE);
  partMesh(rig, cursor, PLAIN);
}
// The close lens resolves grit on individual lugs. Unwrap the tyre around
// its axle and split triangles at the seam. The hub keeps its original finish.
static t3_mesh *tread;
static unsigned treadSource[MAXV];
static float dustWear[MAXV];
static void closeTyre(t3_geometry *geo) {
  if (geo->index->count > MAXV)
    CW_FATAL("Skybreak front tyre exceeds foreground vertex capacity");
  P *v = geo->attributes[T3_ATTR_POSITION]->array;
  const uint32_t *idx = geo->index->array;
  material(SOIL);
  for (int i = 0; i < geo->index->count; i += 3) {
    float start = atan2f(v[idx[i]].z, v[idx[i]].y);
    for (int k = 0; k < 3; k++) {
      P p = v[idx[i + k]];
      float angle = atan2f(p.z, p.y);
      if (angle - start > 3.14159f)
        angle -= 6.2831853f;
      if (angle - start < -3.14159f)
        angle += 6.2831853f;
      float radius = hypotf(p.z, p.y);
      float deposit = .74f + .18f * sinf(19 * angle + 92 * p.x) + .08f * cosf(73 * angle - 171 * p.x);
      treadSource[n] = idx[i + k];
      dustWear[n] = deposit * (radius > .372f ? .72f : radius > .347f ? 1.08f : .38f);
      vertex(p, WHITE, .51f + p.x * 2.65f, angle * .318309886f + .81f * (radius - .37f));
    }
  }
  tread = (t3_mesh *)flush();
  tread->geometry->attributes[T3_ATTR_COLOR]->usage = T3_DYNAMIC_DRAW;
}
static void wheelLight(const Tint *source) {
  t3_attribute *colors = tread->geometry->attributes[T3_ATTR_COLOR];
  Tint *c = colors->array;
  for (int i = 0; i < colors->count; i++) {
    Tint value = source[treadSource[i]];
    float w = dustWear[i];
    c[i] = (Tint){(.055f + .42f * value.r) * w, (.104f + .69f * value.g) * w, (.16f + 1.02f * value.b) * w};
  }
  colors->version++;
}
static t3_object *bike(bool local) {
  Rig *rig = &rigs[local];
  if (!cw_res_blob(kit))
    CW_FATAL("Missing Skybreak rider data");
  const uint8_t *cursor = cw_res_blob(kit)->data;
  t3_object *body = mount((t3_object *)world, 0, 0, 0);
  rig->count = 0;
  parent = rig->body = body;
  partMesh(rig, &cursor, SUIT);
  partMesh(rig, &cursor, local ? JERSEY : RIVAL_KIT);
  fittings(rig, &cursor, body);
  rig->front = mount(body, 0, .372f, -.799f);
  fittings(rig, &cursor, rig->front);
  // Both views share the actual front tyre, rotor and spokes. Keep a second
  // transform for the wide-angle helmet lens and its foreground artwork.
  if (local) {
    helmetWheel = mount((t3_object *)world, 0, 0, 0);
    parent = helmetWheel;
    closeTyre(rig->parts[4].mesh->geometry);
    t3_mesh *m = rig->parts[5].mesh;
    t3_mesh *copy = t3_mesh_new(m->geometry, m->materials[0]);
    t3_object_add(helmetWheel, copy);
    t3_release(copy);
    t3_object_set_scale(helmetWheel, .77f, .59f, .59f);
  }
  rig->rear = mount(body, 0, .372f, .433f);
  fittings(rig, &cursor, rig->rear);
  rig->crank = mount(body, 0, .342f, 0);
  parent = rig->crank;
  partMesh(rig, &cursor, PLAIN);
  rig->left = mount(rig->crank, .105f, 0, .17f);
  rig->right = mount(rig->crank, -.105f, 0, -.17f);
  fittings(rig, &cursor, rig->left);
  fittings(rig, &cursor, rig->right);
  parent = body;
  partMesh(rig, &cursor, PLAIN);
  partMesh(rig, &cursor, PLAIN); // Knee and elbow guards, socks
  const cw_blob *blob = cw_res_blob(kit);
  for (int i = 0; i < 2; ++i) {
    Motion *part = &rig->parts[i];
    size_t count = part->mesh->geometry->attributes[T3_ATTR_POSITION]->count;
    if (count > blob->len - (size_t)(cursor - blob->data))
      CW_FATAL("Missing head weights");
    part->head = cursor;
    cursor += count;
  }
  parent = (t3_object *)world;
  rig->ambient = ambientShadow();
  rig->shadow = newShadow(RES, &pixels[0][0][0]);
  return body;
}
static void pedal(Rig *rig, float phase, float distance) {
  t3_object_set_rotation(rig->front, -distance / .372f, 0, 0);
  t3_object_set_rotation(rig->rear, -distance / .372f, 0, 0);
  t3_object_set_rotation(rig->crank, -phase, 0, 0);
  t3_object_set_rotation(rig->left, phase, 0, 0);
  t3_object_set_rotation(rig->right, phase, 0, 0);
}
// Keep the per-vertex arithmetic in registers in the wasm build. Passing
// whole vectors to the external math library spills them to linear memory.
static inline P difference(P a, P b) { return PT(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline P yawDelta(P v, t3_quat q, float weight) {
  if (weight == 0)
    return PT(0, 0, 0);
  float x = q.w * v.x + q.y * v.z, z = q.w * v.z - q.y * v.x;
  P rotated = PT(x * q.w + z * q.y, (q.w * v.y) * q.w + (q.y * v.y) * q.y, z * q.w - x * q.y);
  return mul(difference(rotated, v), weight);
}
static inline P rollDelta(P v, t3_quat q, float weight) {
  if (weight == 0)
    return PT(0, 0, 0);
  float x = q.w * v.x - q.z * v.y, y = q.w * v.y + q.z * v.x;
  P rotated = PT(x * q.w - y * q.z, y * q.w + x * q.z, (q.w * v.z) * q.w + (q.z * v.z) * q.z);
  return mul(difference(rotated, v), weight);
}
// Interpolate the same crank angle in the seated and braced cycles. Both
// cycles constrain the wrists to the grips and ankles to the pedal axles.
static P poseBlend(P a, P b, P c, P d, float w, float weight) {
  P low = add(a, mul(difference(b, a), w));
  P high = add(c, mul(difference(d, c), w));
  return add(low, mul(difference(high, low), weight));
}
static P packedPoint(const int16_t *a) { return PT(a[0], a[1], a[2]); }
static P packedNormal(const int8_t *a) { return PT(a[0], a[1], a[2]); }
static void relight(Rig *rig, float phase, float s, P eyePos, bool visible) {
  P origin = rig->body->position;
  rig->shadow->base.visible = rig->ambient->base.visible = false;
  if (fabsf(s - g.s) > 100)
    return;
  float transmission = cloudCover(origin);
  if (visible && rig->body->visible && fabsf(s - g.s) < 28) {
    float air = rig == rigs ? fmaxf(0, 1 - fabsf(rivalAir(route, s))) : g.height;
    tyreShadow(rig->ambient, origin, s, air, rig == rigs ? 0 : g.frontLift,
               rig == rigs ? 0 : g.slide + 7.625f * g.drift);
  }
  float gradient = fmaxf(0, incline(s));
  float brace = .72f * gradient;
  if (rig == &rigs[1])
    brace += .85f * g.tuck + 4.6f * g.compression + .35f * g.height + .13f * fabsf(g.lean);
  else {
    float air = rivalAir(route, s);
    float load = fmaxf(0, rig->front->position.y - .372f);
    brace += 7.6f * load + .78f * fmaxf(0, 1 - air * air);
  }
  brace = fmaxf(0, fminf(1, brace));
  bool cast = visible && fabsf(s - g.s) < 28 && transmission > .15f;
  if (cast)
    beginShadow();
  // Spot the exit before the frame turns. Counterlean above the
  // handlebar plane so the hands and pedal contacts stay fixed.
  float turn = tanhf(1.45f * (bearing(s + 9) - bearing(s)));
  float roll = rig == rigs ? -1.6f * bankAngle(s) : -.25f * g.lean - bankAngle(s);
  if (rig == &rigs[1]) {
    turn += 1.32f * g.kick - .95f * g.drift;
    roll -= .68f * g.kick * turnProgress(g.height / .51f);
  }
  t3_quat balance = t3_quat_from_axis_angle(PT(0, 0, 1), -.46f * roll);
  t3_quat look = t3_quat_from_axis_angle(PT(0, 1, 0), -.43f * turn);
  P chest = PT(0, 1.10f, 0);
  float tuck = rig == &rigs[1] ? turnProgress(g.frontLift / .83f) : 0;
  float stance = brace + (2 - brace) * tuck;
  float low = fminf(1, stance), rear = fmaxf(0, stance - 1);
  P neck = PT(.012f * sinf(phase), 1.589f - .110f * low - .148f * rear + .008f * cosf(2 * phase),
              -.348f + .085f * low + .110f * rear);
  brace = stance >= 1 ? rear : low;
  P viewDir = unit(t3_vec3_sub(eyePos, origin));
  P halfDir = unit(add(day.direction, viewDir));
  for (int part = 0; part < rig->count; part++) {
    bool drawPart = rig->body->visible || part == 4 || part == 5;
    if (!cast && !drawPart)
      continue;
    Motion *m = &rig->parts[part];
    t3_geometry *geo = m->mesh->geometry;
    t3_attribute *pos = geo->attributes[T3_ATTR_POSITION], *col = geo->attributes[T3_ATTR_COLOR];
    P *v = pos->array;
    Tint *colors = col->array;
    unsigned cycle = m->poseCount > 1 ? PEDAL_SAMPLES : 1;
    int stride = cycle > 1 ? cycle * m->stride : 0;
    float t = phase * (cycle / 6.2831853f);
    unsigned frame = (unsigned)t % cycle;
    unsigned start = stride && stance >= 1 ? cycle : 0;
    float w = t - floorf(t);
    const int16_t *a = (const int16_t *)(m->poses + (start + frame) * m->stride);
    const int16_t *b = (const int16_t *)(m->poses + (start + (frame + 1) % cycle) * m->stride);
    const int8_t *na = (const int8_t *)(a + 3 * pos->count);
    const int8_t *nb = (const int8_t *)(b + 3 * pos->count);
    t3_quat rotation = rig->body->quaternion;
    P offset = PT(0, 0, 0);
    t3_quat local = t3_quat_identity();
    for (t3_object *node = m->mesh->base.parent; node != rig->body; node = node->parent) {
      offset = add(node->position, t3_vec3_apply_quat(offset, node->quaternion));
      local = t3_quat_multiply(node->quaternion, local);
    }
    offset = t3_vec3_apply_quat(offset, rotation);
    rotation = t3_quat_multiply(rotation, local);
    // Transform the lighting and projection axes once per rigid part.
    t3_quat inv = {-rotation.x, -rotation.y, -rotation.z, rotation.w};
    P lightDir = t3_vec3_apply_quat(day.direction, inv);
    P highlight = t3_vec3_apply_quat(halfDir, inv);
    P view = t3_vec3_apply_quat(viewDir, inv);
    P up = t3_vec3_apply_quat(PT(0, 1, 0), inv);
    P sx = mul(t3_vec3_apply_quat(shadowX, inv), .22f);
    P sy = mul(t3_vec3_apply_quat(shadowY, inv), .22f);
    t3_vec2 center = shadowUV(offset);
    for (int i = 0; i < pos->count; ++i, a += 3, b += 3, na += 3, nb += 3) {
      if (stride) {
        int step = stride / sizeof *a;
        v[i] = mul(
            poseBlend(packedPoint(a), packedPoint(b), packedPoint(a + step), packedPoint(b + step), w, brace),
            .0001f);
      }
      float torso = 0, head = 0;
      if (stride) {
        head = part == 13 ? 1 : m->head ? m->head[i] / 255.f : 0;
        torso = fmaxf(head, turnProgress((v[i].y - 1.13f) / .27f));
        if (head > 0) {
          P localHead = difference(v[i], neck);
          v[i] = add(v[i], yawDelta(localHead, look, head));
        }
        if (torso > 0) {
          P localBody = difference(v[i], chest);
          v[i] = add(v[i], rollDelta(localBody, balance, torso));
        }
      }
      if (cast)
        uv[i] = (t3_vec2){center.x + dot(v[i], sx), center.y + dot(v[i], sy)};
      if (!drawPart)
        continue;
      P normal = stride ? poseBlend(packedNormal(na), packedNormal(nb), packedNormal(na + stride),
                                    packedNormal(nb + stride), w, brace)
                        : packedNormal(na);
      if (stride) {
        normal = add(normal, yawDelta(normal, look, head));
        normal = add(normal, rollDelta(normal, balance, torso));
      }
      normal = mul(normal, 1 / 127.f);
      const uint8_t *base = m->base + i * 3;
      Tint c = {base[0] / 156.f, base[1] / 156.f, base[2] / 156.f};
      if (part == 1 && rig == rigs)
        c = lit(c, .77f);
      c = irradiance(c, transmission * fmaxf(0, dot(normal, lightDir)), dot(normal, up));
      float spec = fmaxf(0, dot(normal, highlight));
      spec *= spec;
      spec *= spec;
      spec *= spec;
      spec *= spec;
      spec *= part == 14 ? .12f : part > 1 ? spec * .72f : .075f;
      // Brushed metal on the hubs and spokes scatters the reflection.
      if (part == 5 || part == 7) {
        c = lit(c, .32f);
        spec *= .51f;
      }
      // The helmet and frame reflect cool open sky at grazing angles.
      // Cloth gets a broader, much fainter sheen along the fibres.
      if (part <= 2 || part >= 13) {
        float edge = 1 - fminf(1, fabsf(dot(view, normal)));
        float sky = fmaxf(0, .35f + .65f * dot(up, normal));
        float rim = edge * edge * sky * ((part == 2 || part == 13) ? .23f * edge : .058f);
        c.r += rim * day.sky.r;
        c.g += rim * day.sky.g;
        c.b += rim * day.sky.b;
      }
      spec *= transmission;
      colors[i] = (Tint){c.r + spec, c.g + spec * .94f, c.b + spec * .86f};
    }
    if (part == 4 && rig == &rigs[1] && !rig->body->visible)
      wheelLight(colors);
    if (cast)
      castPart(geo->index);
    if (m->poseCount > 1)
      pos->version++;
    col->version++;
  }
  if (cast)
    receiveShadow(rig->shadow, origin, s, transmission);
}
