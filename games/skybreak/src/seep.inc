// Water lies in the grooves of the compacted soil. The first two
// channels of the map carry local relief, the others carry the amount
// of moisture. A different reflection reaches each eye ray.
enum { FILM_N = 192, WET_VERTICES = STRIP_ROWS * 8 * 6 };
static t3_mesh *seep[PATCHES];
static t3_texture *poolMap[PATCHES];
static uint8_t damp[FILM_N][FILM_N][4];

static void prepareSeep(void) {
  static const cw_surface_param params[] = {{"sun", CW_SURFACE_VEC3},
                                            {"sky", CW_SURFACE_VEC3},
                                            {"hill", CW_SURFACE_FLOAT},
                                            {"rill", CW_SURFACE_TEXTURE},
                                            {"field", CW_SURFACE_TEXTURE}};
  if (!cw_surface_register(&(cw_surface_desc){.name = "sbseep", .params = params, .param_count = 5}))
    CW_FATAL("Cannot register wet soil");
}

static t3_mesh *makeSeep(int slot) {
  t3_material *m = t3_mesh_lambert_material_new(0xffffff);
  m->side = T3_DOUBLE_SIDE;
  m->transparent = true;
  coatGround(m);
  m->depth_write = m->fog = false;
  if (!cw_surface_apply(m, "sbseep"))
    CW_FATAL("Cannot apply wet soil");
  t3_texture *water = poolMap[slot] = t3_data_texture_new(FILM_N, FILM_N, &damp[0][0][0]);
  water->flip_y = false;
  water->min_filter = T3_LINEAR_MIPMAP_LINEAR;
  water->mag_filter = T3_LINEAR;
  water->generate_mipmaps = true;
  water->wrap_s = water->wrap_t = T3_CLAMP_TO_EDGE;
  cw_surface_set_texture(m, "sbseep", "rill", water);
  cw_surface_set_texture(m, "sbseep", "field", soilNoise);
  cw_surface_set_float(m, "sbseep", "hill", mountainSide());
  cw_surface_set(m, "sbseep", "sun", (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
  cw_surface_set(m, "sbseep", "sky", (float[]){day.sky.r, day.sky.g, day.sky.b}, 3);
  t3_geometry *geo = t3_geometry_new();
  const char *names[] = {NULL, "channel", "grade", "crossTrail"};
  for (int i = 0; i < 4; i++) {
    t3_attribute *a = t3_attribute_new(T3_FLOAT32, NULL, WET_VERTICES, i == 1 || i == 2 ? 4 : 3);
    a->usage = T3_DYNAMIC_DRAW;
    if (i)
      t3_geometry_set_named_attribute(geo, names[i], a);
    else
      t3_geometry_set_attribute(geo, T3_ATTR_POSITION, a);
    t3_release(a);
  }
  t3_mesh *mesh = t3_mesh_new(geo, m);
  mesh->base.frustum_culled = false;
  t3_object_add((t3_object *)world, mesh);
  t3_release(geo);
  t3_release(m);
  t3_release(mesh);
  return mesh;
}

static void releaseSeep(void) {
  for (int i = 0; i < PATCHES; i++) {
    if (!seep[i])
      continue;
    cw_surface_remove(seep[i]->materials[0], "sbseep");
    t3_release(poolMap[i]);
    seep[i] = NULL;
    poolMap[i] = NULL;
  }
}

static void seepStrip(int id, int slot) {
  if (route == CATHEDRAL)
    return;
  if (!seep[slot])
    seep[slot] = makeSeep(slot);
  t3_texture *map = poolMap[slot];
  memcpy(map->pixels, damp, sizeof damp);
  map->version++;
  t3_geometry *geo = seep[slot]->geometry;
  t3_attribute *pos = geo->attributes[T3_ATTR_POSITION];
  t3_attribute *wet = t3_geometry_get_named_attribute(geo, "channel");
  t3_attribute *light = t3_geometry_get_named_attribute(geo, "grade");
  t3_attribute *lateralAttr = t3_geometry_get_named_attribute(geo, "crossTrail");
  P *v = pos->array, *horizontal = lateralAttr->array;
  t3_vec4 *wetCoord = wet->array, *sunlight = light->array;
  // Evaluate each shared corner once. Use the smoothed grade beneath
  // the gravel rather than a constant normal over a whole triangle.
  P across[STRIP_ROWS + 1];
  t3_vec4 surface[STRIP_ROWS + 1][9];
  float alongTrail[STRIP_ROWS + 1];
  int first = contactCentre() - 4;
  for (int j = 0; j <= STRIP_ROWS; j++) {
    float s = id * METRES + .25f * j, slope = incline(s);
    P normal = uphillNormal(s, slope);
    across[j] = lateral(bearing(s), 1);
    alongTrail[j] = wheelDistance(s);
    for (int i = 0; i <= 8; i++) {
      Anchor q = bed[j][first + i];
      Anchor a = bed[j][first + i - (i != 0)], b = bed[j][first + i + (i != 8)];
      float gradient = (b.p.y - a.p.y) / fmaxf(.01f, b.x - a.x);
      P n = unit(add(normal, mul(across[j], -gradient * cosf(slope))));
      surface[j][i] = (t3_vec4){n.x, n.y, n.z, cloudCover(q.p)};
    }
  }
  int count = 0;
  for (int j = 0; j < STRIP_ROWS; j++) {
    if (washout(id * METRES + .25f * j + .125f))
      continue;
    for (int i = 0; i < 8; i++)
      for (int k = 0; k < 6; k++) {
        int row = j + (k == 2 || k == 3 || k == 5);
        int col = i + (k == 1 || k == 4 || k == 5);
        Anchor a = bed[row][first + col];
        v[count] = add(a.p, PT(0, .006f, 0));
        wetCoord[count] = (t3_vec4){.5f + a.x / 3.5f, (float)row / STRIP_ROWS, a.x, alongTrail[row]};
        sunlight[count] = surface[row][col];
        horizontal[count++] = across[row];
      }
  }
  geo->draw_count = count;
  pos->version++;
  wet->version++;
  light->version++;
  lateralAttr->version++;
}
static void skyReflection(int slot, float distance) {
  t3_mesh *m = seep[slot];
  if (m)
    m->base.visible = distance < 26 && m->geometry->draw_count > 0;
}
