// Integrate sunlight through drifting water vapour in front of the camera.
// The depth test stops each ray at the bike, terrain and canopy. Concentrate
// samples near the viewer where tree shadows change fastest.
enum { AIR_SLICES = 8, AIR_W = 32, AIR_H = 20 };
static t3_mesh *airLayer[AIR_SLICES];
static const float rangeM[AIR_SLICES] = {2.5f, 4.5f, 7, 10.5f, 15, 22, 33, 51};
static void makeAir(void) {
  static uint8_t clear[AIR_H][AIR_W][4];
  for (int i = 0; i < AIR_SLICES; i++) {
    float d = rangeM[i];
    t3_geometry *geom = t3_plane_geometry_new(2.46f * d, 1.39f * d, 1, 1);
    t3_material *mat = t3_mesh_basic_material_new(0xffffff);
    t3_texture *map = t3_data_texture_new(AIR_W, AIR_H, &clear[0][0][0]);
    map->min_filter = map->mag_filter = T3_LINEAR;
    t3_material_set_map(mat, map);
    mat->transparent = true;
    mat->depth_write = false;
    mat->opacity = .16f;
    mat->fog = false;
    t3_mesh *mesh = t3_mesh_new(geom, mat);
    mesh->base.frustum_culled = false;
    mesh->base.render_order = AIR_SLICES - i;
    t3_object_add((t3_object *)world, (t3_object *)mesh);
    airLayer[i] = mesh;
    t3_release(mesh);
    t3_release(map);
    t3_release(mat);
    t3_release(geom);
  }
}
static void lightAir(P origin, P forward, P right, P up) {
  float t = (g.tick + g.fallTicks) * .01666667f;
  for (int i = 0; i < AIR_SLICES; i++) {
    float d = rangeM[i];
    float step = d - (i ? rangeM[i - 1] : 1);
    t3_mesh *layer = airLayer[i];
    P center = add(origin, mul(forward, d));
    t3_object_set_position(&layer->base, center.x, center.y, center.z);
    t3_object_set_quaternion(&layer->base, eye->base.quaternion);
    t3_texture *map = layer->materials[0]->map;
    uint8_t *pixel = map->pixels;
    for (int y = 0; y < AIR_H; y++) {
      P row = add(center, mul(up, d * 1.39f * (.5f - (y + .5f) / AIR_H)));
      for (int x = 0; x < AIR_W; x++, pixel += 4) {
        P p = add(row, mul(right, d * 2.46f * ((x + .5f) / AIR_W - .5f)));
        // World noise is advected across the ridge, not stuck on the lens.
        float a = 512 + (p.x - t * 1.17f) * .073f, b = 1024 + p.y * .14f, c = 512 + (p.z + t * .5f) * .066f;
        float vapour = noise3(a, b, c) + .46f * noise3(2.1f * a, 2.6f * b, 2.1f * c);
        float bank = smoothMist(.45f + .48f * sinf(.097f * p.y - .035f * p.z) + 1.9f * vapour);
        float beam = cloudCover(p);
        float sun = fmaxf(0, dot(day.direction, unit(t3_vec3_sub(p, origin))));
        float haze = (.00031f + .0021f * bank) * step * (.48f + .67f * beam + .7f * sun * sun);
        // Dry high ground is clear out to the headlands. Keep the
        // forward-scattering glow when looking into the low sun.
        if (route == CROWNLINE) {
          float lobe = sun * sun * sun;
          haze *= .079f + .41f * lobe * lobe;
        }
        float direct = beam * (.61f + .6f * sun * sun);
        pixel[0] = 255 * fminf(1, day.sky.r + day.beam.r * direct);
        pixel[1] = 255 * fminf(1, day.sky.g + day.beam.g * direct);
        pixel[2] = 255 * fminf(1, day.sky.b + day.beam.b * direct);
        pixel[3] = 255 * fminf(1, haze / .16f);
      }
    }
    map->version++;
  }
}
