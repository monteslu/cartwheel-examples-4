// Across a saddle the view may look through twenty metres of grass
// before it sees a single triangle of ground. Use actual tapered fans
// between the fine roadside blades and the distant hillside material.
enum { HAY_STEP = 9, HAY_TILES = 13, HAY_LIMIT = 123000 };
typedef struct {
  t3_mesh *mesh;
  int block;
} HayTile;
static HayTile hay[HAY_TILES];
static t3_material *sward;
static void makeSward(void) {
  static const cw_surface_param params[] = {{"sun", CW_SURFACE_VEC3},
                                            {"wind", CW_SURFACE_FLOAT},
                                            {"focus", CW_SURFACE_FLOAT},
                                            {"station", CW_SURFACE_FLOAT},
                                            {"moisture", CW_SURFACE_FLOAT}};
  if (!cw_surface_register(&(cw_surface_desc){.name = "sbsward",
                                              .params = params,
                                              .param_count = sizeof params / sizeof params[0],
                                              .moves_vertices = true}))
    CW_FATAL("Could not register hillside grass");
  sward = t3_mesh_lambert_material_new(0xffffff);
  sward->side = T3_DOUBLE_SIDE;
  sward->fog = false;
  if (!cw_surface_apply(sward, "sbsward"))
    CW_FATAL("Could not apply hillside grass");
}
static t3_mesh *hayMesh(void) {
  t3_geometry *geo = t3_geometry_new();
  const char *names[] = {NULL, "plume", "shoot"};
  int count[] = {3, 2, 2};
  for (int j = 0; j < 3; j++) {
    t3_attribute *a = t3_attribute_new(T3_FLOAT32, NULL, HAY_LIMIT, count[j]);
    a->usage = T3_DYNAMIC_DRAW;
    if (j)
      t3_geometry_set_named_attribute(geo, names[j], a);
    else
      t3_geometry_set_attribute(geo, T3_ATTR_POSITION, a);
    t3_release(a);
  }
  t3_mesh *mesh = t3_mesh_new(geo, sward);
  mesh->base.frustum_culled = false;
  t3_object_add((t3_object *)world, mesh);
  t3_release(geo);
  t3_release(mesh);
  return mesh;
}
static void seedSward(int id) {
  HayTile *tile = &hay[(id + HAY_TILES) % HAY_TILES];
  if (tile->mesh && tile->block == id)
    return;
  tile->block = id;
  if (!tile->mesh)
    tile->mesh = hayMesh();
  t3_geometry *geo = tile->mesh->geometry;
  t3_attribute *a[] = {geo->attributes[T3_ATTR_POSITION], t3_geometry_get_named_attribute(geo, "plume"),
                       t3_geometry_get_named_attribute(geo, "shoot")};
  P *pts = a[0]->array;
  t3_vec2 *shade = a[1]->array;
  t3_vec2 *stem = a[2]->array;
  int count = 0;
  // Mesh construction uses its own buffers. Do not disturb the next
  // strip of trail, which can be halfway through planting or rewinding.
  unsigned saved = seed;
  seed = 0xb744739du ^ (unsigned)id * 0xc440976bu;
  // Use the actual bank grid close to the rider. The outermost
  // column is the first column of the open hillside. Scatter
  // across that seam instead of cropping the grass at the join.
  P bank[4 * HAY_STEP + 1][7];
  int end = length(route) + 60;
  if (id * HAY_STEP < end && (id + 1) * HAY_STEP >= -5) {
    for (int q = 0; q <= 4 * HAY_STEP; q++) {
      float t = id * HAY_STEP + q * .25f;
      if (t >= -5 && t <= end)
        for (int j = 0; j < 7; j++)
          bank[q][j] = flank(t, 1, j);
    }
  }
  for (int k = 0; k < 7730 && count + 30 <= HAY_LIMIT; k++) {
    float t = (id + rnd()) * HAY_STEP;
    if (t <= -20 || t >= length(route) + 59)
      continue;
    float r = rnd();
    bool inner = k % 5 == 0;
    float d = inner ? 9 : 9.f + r * (22.4f + r * 23.7f);
    if (d > crownWidth(t, 1) - 1.4f)
      continue;
    int x = (int)(48 + t * 2), y = (int)(320 + d * 2);
    if (x < 0 || x >= WALK_W || y < 0 || y >= WALK_H)
      continue;
    const uint8_t *map = (const uint8_t *)walkways->pixels + 4 * (y * WALK_W + x);
    if (map[0] > 92 || map[2] > 139 || map[0] > rnd() * 201)
      continue;
    P p, across, run;
    float regrow = 1;
    if (inner) {
      if (t < -5 || washout(t))
        continue;
      float row = (t - id * HAY_STEP) * 4;
      int j = (int)fminf(4 * HAY_STEP - 1, row);
      float u = 6 * sqrtf(r);
      int col = (int)fminf(5, u);
      float v = row - j;
      regrow = turnProgress((u - .57f) * .30f);
      u -= col;
      // Interpolate within one triangle, including the slope on the
      // high side of its diagonal. Scatter roots tangent to this face.
      bool second = u + v > 1;
      int y = j + second, x = col + second, step = second ? -1 : 1;
      P corner = bank[y][x];
      P a = t3_vec3_sub(bank[y][x + step], corner);
      P b = t3_vec3_sub(bank[y + step][x], corner);
      p = add(corner, add(mul(a, second ? 1 - u : u), mul(b, second ? 1 - v : v)));
      across = unit(mul(a, step));
      run = unit(mul(b, step));
      r *= .18f;
    } else {
      p = parkPoint(t, d);
      across = unit(t3_vec3_sub(parkPoint(t, d + .13f), p));
      run = unit(t3_vec3_sub(parkPoint(t + .092f, d), p));
    }
    if (atFord(t) && wetStone(t, p) > .19f)
      continue;
    float lee = tuftField(.126f * p.x + .28f * p.z, .24f * p.y - .111f * p.z);
    float rain = tuftField(.44f * p.z - .184f * p.x, .24f * p.z + .171f * p.y);
    float tuft = tuftField(p.x * .841f + .52f * p.z, p.z * 1.61f + .54f * p.y);
    float growth = .7f * lee + .51f * rain + .68f * tuft;
    if (growth < -.29f && rnd() < .65f)
      continue;
    P normal = unit(cross(across, run));
    if (normal.y < .18f)
      continue;
    P up = unit(add(PT(0, 1, 0), mul(normal, .58f)));
    float light = cloudCover(p) * (1 - map[1] / 405.f);
    float dry = turnProgress(.17f + .51f * rain - .44f * lee + .33f * tuft);
    float lean = .37f * lee + .32f * rain + .16f * tuft;
    float size = (.147f + .244f * rnd()) * (1 + .44f * growth) * (1 - .85f * turnProgress((r - .75f) * 4));
    size *= (.59f + .41f * regrow) * (.85f + .29f * tuft + .28f * rnd());
    float width = .034f + .025f * rnd() + .013f * r;
    float span = .21f + .32f * r + .117f * rnd();
    Tint hue = blendSun((Tint){.071f, .169f, .023f}, (Tint){.266f, .229f, .047f}, dry);
    Tint sun = leafLight(lit(hue, .49f + .56f * rnd()), normal, light);
    int blades = 5 + (int)(6 * rnd());
    for (int i = 0; i < blades; i++) {
      float u = rnd() - .5f, v = rnd() - .5f;
      P base = add(p, add(mul(across, u * span), mul(run, v * span)));
      base = add(base, mul(up, -.043f));
      float height = size * (.79f + .54f * rnd());
      P axis = add(up, add(mul(across, lean + .79f * u), mul(run, .89f * v)));
      P edge = add(mul(across, (rnd() - .5f) * width), mul(run, (rnd() - .5f) * width));
      pts[count] = add(base, edge);
      pts[count + 1] = t3_vec3_sub(base, edge);
      pts[count + 2] = add(base, mul(axis, height));
      Tint c = lit(sun, .81f + .52f * rnd());
      shade[count] = shade[count + 1] = packSprig((Tint){c.r * .136f, c.g * .185f, c.b * .25f}, 0);
      shade[count + 2] = packSprig(c, height);
      stem[count] = stem[count + 1] = stem[count + 2] = (t3_vec2){t, light};
      count += 3;
    }
  }
  seed = saved;
  tile->mesh->base.visible = count > 0;
  geo->draw_count = count;
  if (count)
    for (int j = 0; j < 3; j++) {
      t3_attribute_add_update_range(a[j], 0, count);
      a[j]->version++;
    }
}
static void highGrass(void) {
  if (route != CROWNLINE)
    return;
  for (int i = -3; i < HAY_TILES - 3; i++)
    seedSward((int)(g.s / HAY_STEP) + i);
  cw_surface_set_float(sward, "sbsward", "station", g.s);
  cw_surface_set_float(sward, "sbsward", "wind", (g.tick + g.fallTicks + titleTicks) / 60.f);
}
