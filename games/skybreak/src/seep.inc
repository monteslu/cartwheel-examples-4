// A thin film follows mud in the wheel grooves. The texture stores how
// much water is present. The colour comes from the reflected view ray.
enum { FILM_N = 192 };
static t3_mesh *seep[PATCHES];
static uint8_t damp[FILM_N][FILM_N][4];
static P filmNormal[PATCHES][STRIP_ROWS * 8 * 2];
static float filmLight[PATCHES][STRIP_ROWS * 8 * 2];
static void seepStrip(int id, int slot) {
  if (route == CATHEDRAL)
    return;
  if (!seep[slot]) {
    seep[slot] = newShadow(FILM_N, &damp[0][0][0]);
    seep[slot]->geometry->attributes[T3_ATTR_COLOR]->usage = T3_DYNAMIC_DRAW;
  }
  t3_mesh *m = seep[slot];
  t3_texture *map = m->materials[0]->map;
  memcpy(map->pixels, damp, sizeof damp);
  map->version++;
  t3_geometry *geo = m->geometry;
  P *v = geo->attributes[T3_ATTR_POSITION]->array;
  t3_vec2 *st = geo->attributes[T3_ATTR_UV]->array;
  int count = 0;
  for (int j = 0; j < STRIP_ROWS; ++j) {
    if (voidAt(route, id * METRES + .25f * j + .125f))
      continue;
    for (int i = contactCentre() - 4; i < contactCentre() + 4; ++i) {
      for (int k = 0; k < 6; ++k) {
        int row = j + (k == 2 || k == 3 || k == 5);
        Anchor a = bed[row][i + (k == 1 || k == 4 || k == 5)];
        v[count] = add(a.p, PT(0, .006f, 0));
        st[count++] = (t3_vec2){fminf(.999f, fmaxf(.001f, .5f + a.x / 3.5f)), (float)row / STRIP_ROWS};
        if (k % 3 == 2) {
          P n = unit(cross(t3_vec3_sub(v[count - 2], v[count - 3]), t3_vec3_sub(v[count - 1], v[count - 3])));
          filmNormal[slot][count / 3 - 1] = n;
          filmLight[slot][count / 3 - 1] = cloudCover(a.p);
        }
      }
    }
  }
  geo->draw_count = count;
  geo->attributes[T3_ATTR_POSITION]->version++;
  geo->attributes[T3_ATTR_UV]->version++;
}
static void skyReflection(int slot, float distance, P eyePos) {
  t3_mesh *m = seep[slot];
  if (!m)
    return;
  m->base.visible = distance < 20 && m->geometry->draw_count > 0;
  if (!m->base.visible)
    return;
  m->materials[0]->opacity = .92f * turnProgress((20 - distance) / 6);
  t3_geometry *geo = m->geometry;
  P *v = geo->attributes[T3_ATTR_POSITION]->array;
  Tint *c = geo->attributes[T3_ATTR_COLOR]->array;
  for (int i = 0; i < geo->draw_count; i += 3) {
    P normal = filmNormal[slot][i / 3];
    P ray = unit(t3_vec3_sub(eyePos, mul(add(add(v[i], v[i + 1]), v[i + 2]), 1.f / 3)));
    float mu = fminf(1, fmaxf(0, dot(ray, normal)));
    P mirror = t3_vec3_sub(mul(normal, 2 * mu), ray);
    float glint = fmaxf(0, dot(mirror, day.direction));
    glint *= glint;
    glint *= glint;
    glint *= glint;
    float solar = glint * glint * glint * glint * filmLight[slot][i / 3];
    float a = 1 - mu;
    float sky = (.21f + 1.65f * a * a * a * a * a) * turnProgress(.65f + mirror.y);
    c[i] = c[i + 1] = c[i + 2] =
        (Tint){.046f + sky * .54f + solar * 1.7f, .028f + sky * .74f + solar * 1.39f, .015f + sky + solar};
  }
  geo->attributes[T3_ATTR_COLOR]->version++;
}
