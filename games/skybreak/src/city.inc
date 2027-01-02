// The city stays on one level beneath the entire course. Streets and
// shadows share the same coordinate transform as the 3D architecture.
// Keep the shadow extents in sync with the district surveys in sbsky and sbmetro.
enum { TERRACE = 3072, DISTRICT = 4096, SHADOW_SPAN = TOWN_SPAN * 376 / 100 };
// Reserve a strip of undevelopable ground under the rock before
// placing the terraces. Rasterise the actual valley walls straight down,
// independent of the direction or length of the afternoon shadows.
// Cover the outermost residential lots at the original 8.125 m spacing.
enum { FOOTPRINT = 1920, VALLEY_SPAN = TOWN_SPAN * 4, BEDROCK = 4 };
static uint8_t escarpment[FOOTPRINT][FOOTPRINT];
static bool underCliff(P p, float radius) {
  const float k = FOOTPRINT / (float)VALLEY_SPAN;
  float x = (p.x - TOWN_X) * k + .5f * FOOTPRINT;
  float z = (p.z - TOWN_Z) * k + .5f * FOOTPRINT;
  int x0 = (int)fmaxf(0, x - radius * k), x1 = (int)fminf(FOOTPRINT - 1, x + radius * k);
  int z0 = (int)fmaxf(0, z - radius * k), z1 = (int)fminf(FOOTPRINT - 1, z + radius * k);
  for (int row = z0; row <= z1; row++)
    for (int col = x0; col <= x1; col++)
      if (escarpment[row][col])
        return true;
  return false;
}
static t3_material *citySky;
static t3_texture *cityShade, *rooftops, *valleyAir;
static cw_res addresses, outerPlan, streets, villagePlan;

#include "divide.inc"
#include "avenues.inc"
#include "streets.inc"
static void registerCity(void) {
  registerDivide();
  static const cw_surface_param skyParams[] = {
      {"estuary", CW_SURFACE_TEXTURE},    {"lowlands", CW_SURFACE_TEXTURE}, {"quays", CW_SURFACE_TEXTURE},
      {"county", CW_SURFACE_TEXTURE},     {"valley", CW_SURFACE_TEXTURE},   {"shadow", CW_SURFACE_TEXTURE},
      {"mapBox", CW_SURFACE_VEC4},        {"sun", CW_SURFACE_VEC3},         {"clouds", CW_SURFACE_TEXTURE},
      {"rooftops", CW_SURFACE_TEXTURE},   {"wind", CW_SURFACE_FLOAT},       {"air", CW_SURFACE_TEXTURE},
      {"boulevards", CW_SURFACE_TEXTURE}, {"aggregate", CW_SURFACE_TEXTURE}};
  static const cw_surface_param urban[] = {{"sun", CW_SURFACE_VEC3},         {"mapBox", CW_SURFACE_VEC4},
                                           {"shade", CW_SURFACE_TEXTURE},    {"plan", CW_SURFACE_TEXTURE},
                                           {"leaves", CW_SURFACE_TEXTURE},   {"grit", CW_SURFACE_TEXTURE},
                                           {"rooftops", CW_SURFACE_TEXTURE}, {"air", CW_SURFACE_TEXTURE}};
  if (!cw_surface_register(&(cw_surface_desc){
          .name = "sbsky", .params = skyParams, .param_count = sizeof skyParams / sizeof skyParams[0]}) ||
      !cw_surface_register(&(cw_surface_desc){
          .name = "sbmetro", .params = urban, .param_count = sizeof urban / sizeof urban[0]}))
    CW_FATAL("Could not register the city surfaces");
}
// The cover over the road is evaluated at each vertex. A second
// projection of the same field at the height of the quays lets light
// shafts fall between the city blocks. Use a second channel for the
// density of the air trapped between the two walls of the valley.
static void surveyAir(void) {
  enum { SIDE = 1024 };
  const float sunX = TOWN_X - TOWN_Y * day.direction.x / day.direction.y;
  const float sunZ = TOWN_Z - TOWN_Y * day.direction.z / day.direction.y;
  valleyAir = t3_data_texture_new(SIDE, SIDE, NULL);
  uint8_t *pixels = (uint8_t *)valleyAir->pixels;
  for (int row = 0; row < SIDE; row++) {
    float v = ((row + .5f) / SIDE - .5f) * SHADOW_SPAN;
    for (int col = 0; col < SIDE; col++) {
      float u = ((col + .5f) / SIDE - .5f) * SHADOW_SPAN;
      float moist = .68f * tuftField(u * .00112f, v * .0017f) + .32f * tuftField(v * .0037f, u * .00261f);
      pixels[0] = (uint8_t)(255 * sunBreak(sunX + u, sunZ + v) + .5f);
      pixels[1] = (uint8_t)(127.5f * (1 + moist));
      // The blue channel is the height of a bank of valley stratus.
      // Long rolls break apart at the top, leaving gaps above the river.
      float gulf = tuftField(.00063f * u + 9.2f, .00093f * v + .48f * moist);
      float curl = tuftField(.00132f * u + .62f * gulf, .00379f * v + .21f * moist);
      float mass = tuftField(.00284f * v - .34f * gulf, .00227f * u + .65f * curl);
      float lane = .0047f * u + .0031f * v + .63f * mass;
      float wave = tuftField(lane, .0069f * v + .48f * curl);
      float puffs = tuftField(.013f * v + .8f * mass, .0115f * u + .55f * wave);
      float billow = tuftField(.027f * v - .011f * u, .032f * u + .46f * puffs);
      float top = .435f + .396f * gulf + .28f * curl + .178f * mass - .152f * fabsf(wave)
                  + .105f * puffs + .048f * billow;
      pixels[2] = (uint8_t)(255 * fminf(1, fmaxf(0, top)) + .5f);
      // Adjacent levels of the 3D detail field use offset addresses.
      // Repeat the border sample for interpolation inside a clamped map.
      pixels[3] = (uint8_t)(127.5f * (1 + tuftValue(col % (SIDE - 1), row % (SIDE - 1))));
      pixels += 4;
    }
  }
  valleyAir->generate_mipmaps = true;
  valleyAir->min_filter = T3_LINEAR_MIPMAP_LINEAR;
  valleyAir->mag_filter = T3_LINEAR;
  valleyAir->wrap_s = valleyAir->wrap_t = T3_CLAMP_TO_EDGE;
  cw_surface_set_texture(citySky, "sbsky", "air", valleyAir);
  cw_surface_set_texture(metro, "sbmetro", "air", valleyAir);
}
static void makeDistrict(void) {
  if (citySky)
    return;
  // Defer the city textures, shadow map and both materials
  // until this route is actually selected.
  addresses = cw_res_load("roofs.bin", CW_RES_BINARY);
  streets = cw_res_load("blocks.bin", CW_RES_BINARY);
  outerPlan = cw_res_load("outskirts.bin", CW_RES_BINARY);
  villagePlan = cw_res_load("villages.bin", CW_RES_BINARY);
  citySky = t3_mesh_lambert_material_new(0xffffff);
  citySky->fog = false;
  citySky->depth_write = false;
  citySky->side = T3_DOUBLE_SIDE;
  metro = t3_mesh_lambert_material_new(0xffffff);
  metro->fog = false;
  metro->side = T3_DOUBLE_SIDE;
  if (!cw_surface_apply(citySky, "sbsky") || !cw_surface_apply(metro, "sbmetro"))
    CW_FATAL("Could not apply the city surfaces");
  const char *keys[] = {"estuary", "lowlands", "quays", "county", "valley", "clouds"};
  const char *paths[] = {"estuary.png", "lowlands.png", "quays.png",
                         "county.png",  "valley.png",   builtForSunset ? "sundown.png" : "cumulus.png"};
  for (int i = 0; i < 6; ++i) {
    cw_res_texture_set_srgb(paths[i], i != 5);
    townImages[i] = cw_res_load(paths[i], CW_RES_TEXTURE);
    // The short screen axis can see across a whole block, while
    // its neighbour still resolves windows across the same street.
    t3_texture *plan = cw_res_texture(townImages[i]);
    if (i == 5)
      plan->wrap_s = T3_REPEAT;
    else if (i >= 2)
      plan->anisotropy = 12;
    cw_surface_set_texture(citySky, "sbsky", keys[i], plan);
  }
  cw_surface_set_texture(trailMaterial, "sbtread", "deck", cw_res_texture(townImages[5]));
  // A second, vertical view gives the height and colour of the first
  // surface above each street. The dome and all the glass share it.
  // Fill the two engine textures directly. Keeping a separate staging
  // image would consume an extra 64 MiB of cartridge memory.
  rooftops = t3_data_texture_new(TERRACE, TERRACE, NULL);
  rooftops->generate_mipmaps = true;
  rooftops->min_filter = T3_LINEAR_MIPMAP_LINEAR;
  rooftops->mag_filter = T3_LINEAR;
  rooftops->wrap_s = rooftops->wrap_t = T3_CLAMP_TO_EDGE;
  cw_surface_set_texture(citySky, "sbsky", "aggregate", soilNoise);
  cw_surface_set_texture(citySky, "sbsky", "rooftops", rooftops);
  cw_surface_set_texture(metro, "sbmetro", "rooftops", rooftops);
  cityShade = t3_data_texture_new(DISTRICT, DISTRICT, NULL);
  cityShade->generate_mipmaps = true;
  cityShade->min_filter = T3_LINEAR_MIPMAP_LINEAR;
  cityShade->mag_filter = T3_LINEAR;
  cityShade->wrap_s = cityShade->wrap_t = T3_CLAMP_TO_EDGE;
  cw_surface_set_texture(citySky, "sbsky", "shadow", cityShade);
  cw_surface_set(citySky, "sbsky", "mapBox", (float[]){TOWN_X, TOWN_Z, TOWN_Y, TOWN_SPAN}, 4);
  cw_surface_set(citySky, "sbsky", "sun", (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
  paveStreets();
  surveyAir();
  cw_surface_set_texture(metro, "sbmetro", "shade", cityShade);
  cw_surface_set_texture(metro, "sbmetro", "plan", cw_res_texture(townImages[2]));
  cw_surface_set_texture(metro, "sbmetro", "leaves", soilNoise);
  cw_surface_set_texture(metro, "sbmetro", "grit", cw_res_texture(surface[SOIL]));
  cw_surface_set(metro, "sbmetro", "mapBox", (float[]){TOWN_X, TOWN_Z, TOWN_Y, TOWN_SPAN}, 4);
  cw_surface_set(metro, "sbmetro", "sun", (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
}
static void freeDistrict(void) {
  if (!citySky)
    return;
  if (parkMaterial) {
    cw_surface_set_texture(parkMaterial, "sbcrown", "shade", NULL);
    cw_surface_set_texture(parkMaterial, "sbcrown", "air", NULL);
  }
  cw_surface_set_texture(trailMaterial, "sbtread", "deck", soilNoise);
  freeDivide();
  cw_surface_remove(citySky, "sbsky");
  cw_surface_remove(metro, "sbmetro");
  t3_release(metro);
  t3_release(citySky);
  citySky = NULL;
  metro = NULL;
  t3_release(valleyAir);
  t3_release(cityShade);
  t3_release(rooftops);
  t3_release(boulevards);
  cw_res_release(addresses);
  cw_res_release(outerPlan);
  cw_res_release(streets);
  cw_res_release(villagePlan);
  for (int i = 0; i < 6; ++i)
    cw_res_release(townImages[i]);
}
static void skyline(void) {
  makeDistrict();
  t3_geometry *dome = t3_sphere_geometry_new(4900, 36, 20);
  t3_mesh *mesh = t3_mesh_new(dome, citySky);
  sky = &mesh->base;
  sky->frustum_culled = false;
  sky->render_order = DIVIDE_BEHIND;
  t3_object_add((t3_object *)world, sky);
  t3_release(dome);
  buildDivide();
  t3_release(mesh);
}
// Project every roof, tower wall and rock outcrop onto a common plane
// along the actual sunlight. Red stores the occluded fraction. Green stores
// the highest surface along that ray so a tower can shade its neighbours.
// The second pair of channels covers the inner 3.9 km with the same
// number of samples. Encode sqrt(height) to keep individual storeys.
static t3_vec2 mapPoint(P p, float span, int size, bool overhead) {
  float h = overhead ? 0 : (p.y - TOWN_Y) / day.direction.y;
  return (t3_vec2){size * (.5f + (p.x - day.direction.x * h - TOWN_X) / span),
                   size * (.5f + (p.z - day.direction.z * h - TOWN_Z) / span)};
}
static void townLayer(P a, P b, P c, int alpha, int layer, float span, const Tint *colour) {
  // The vertical survey reaches the old town west of the river.
  // Double width and resolution together to retain roof detail.
  if (colour)
    span *= 2;
  bool plan = colour || layer == BEDROCK;
  int size = layer == BEDROCK ? FOOTPRINT : colour ? TERRACE : DISTRICT;
  t3_vec2 p[3] = {mapPoint(a, span, size, plan), mapPoint(b, span, size, plan),
                  mapPoint(c, span, size, plan)};
  if ((p[0].x < 0 && p[1].x < 0 && p[2].x < 0) || (p[0].x >= size && p[1].x >= size && p[2].x >= size))
    return;
  float x1 = p[1].x - p[0].x, x2 = p[2].x - p[0].x, y1 = p[1].y - p[0].y, y2 = p[2].y - p[0].y;
  float det = x1 * y2 - x2 * y1;
  if (fabsf(det) < .0001f)
    return;
  float dx = ((b.y - a.y) * y2 - (c.y - a.y) * y1) / det;
  float dy = ((c.y - a.y) * x1 - (b.y - a.y) * x2) / det;
  float top = fminf(p[0].y, fminf(p[1].y, p[2].y)), bottom = fmaxf(p[0].y, fmaxf(p[1].y, p[2].y));
  for (int row = (int)fmaxf(0, top); row < size && row + .5f < bottom; ++row) {
    float start = size, stop = 0;
    for (int i = 0; i < 3; i++) {
      t3_vec2 u = p[i], v = p[(i + 1) % 3];
      if ((u.y <= row + .5f) == (v.y <= row + .5f))
        continue;
      float x = u.x + (v.x - u.x) * (row + .5f - u.y) / (v.y - u.y);
      start = fminf(start, x);
      stop = fmaxf(stop, x);
    }
    float level = a.y - TOWN_Y + dy * (row + .5f - p[0].y);
    for (int col = (int)fmaxf(0, start + .5f); col < size && col + .5f < stop; ++col) {
      float h = level + dx * (col + .5f - p[0].x);
      if (layer == BEDROCK) {
        if (h > .4f)
          escarpment[row][col] = 1;
        continue;
      }
      int height = (int)fminf(255, sqrtf(fmaxf(0, h) * 32.f) + .5f);
      if (colour) {
        uint8_t *pixel = (uint8_t *)rooftops->pixels + 4 * (row * TERRACE + col);
        if (height > pixel[0]) {
          pixel[0] = height;
          pixel[1] = (uint8_t)fminf(255, 255 * colour->r + .5f);
          pixel[2] = (uint8_t)fminf(255, 255 * colour->g + .5f);
          pixel[3] = (uint8_t)fminf(255, 255 * colour->b + .5f);
        }
        continue;
      }
      uint8_t *s = (uint8_t *)cityShade->pixels + (row * DISTRICT + col) * 4 + layer;
      if (height > s[1])
        s[1] = height;
      if (alpha > *s)
        *s = alpha;
    }
  }
}
static void townShade(P a, P b, P c, int alpha) {
  townLayer(a, b, c, alpha, 0, SHADOW_SPAN, NULL);
  townLayer(a, b, c, alpha, 2, TOWN_SPAN, NULL);
  if (alpha < 200) {
    if (alpha <= 155)
      townLayer(a, b, c, 0, BEDROCK, VALLEY_SPAN, NULL);
    Tint colour = alpha <= 155 ? (Tint){.123f, .146f, .104f} : (Tint){.04f, .088f, .021f};
    townLayer(a, b, c, 0, 0, TOWN_SPAN, &colour);
  }
}
static void townWall(P a, P b, P c, P d, Tint hue, float width, float height) {
  townShade(a, b, c, 236);
  townShade(a, c, d, 236);
  townLayer(a, b, c, 0, 0, TOWN_SPAN, &hue);
  townLayer(a, c, d, 0, 0, TOWN_SPAN, &hue);
  vertex(a, hue, 0, 0);
  vertex(b, hue, width, 0);
  vertex(c, hue, width, height);
  vertex(c, hue, width, height);
  vertex(d, hue, 0, height);
  vertex(a, hue, 0, 0);
}
static void building(P base, P u, P v, float h, Tint color, float bay, float floor, float pitch, Tint roof) {
  P bottom[4], top[4];
  for (int i = 0; i < 4; i++) {
    bottom[i] = add(base, add(mul(u, i == 1 || i == 2 ? 1 : -1), mul(v, i >= 2 ? 1 : -1)));
    top[i] = add(bottom[i], PT(0, h, 0));
  }
  for (int i = 0; i < 4; i++) {
    int j = (i + 1) % 4;
    P side = t3_vec3_sub(bottom[j], bottom[i]);
    float span = fmaxf(1, roundf(sqrtf(dot(side, side)) / bay));
    townWall(bottom[i], bottom[j], top[j], top[i], color, span, roundf(h / floor));
  }
  if (pitch <= 0) {
    townWall(top[0], top[1], top[2], top[3], roof, 1, -1);
    return;
  }
  P ridge = add(base, PT(0, h + pitch, 0));
  float hip = rnd() < .24f ? 1 : .41f + .37f * rnd();
  P a = add(ridge, mul(u, -hip)), b = add(ridge, mul(u, hip));
  townWall(top[0], top[1], b, a, roof, 1, -1);
  townWall(top[2], top[3], a, b, roof, 1, -1);
  townWall(top[1], top[2], b, b, hip == 1 ? color : roof, 1, -1);
  townWall(top[3], top[0], a, a, hip == 1 ? color : roof, 1, -1);
}
static void block(P base, P u, P v, float h, Tint color, float bay, float floor) {
  building(base, u, v, h, color, bay, floor, 0, lit(color, .56f + .36f * rnd()));
}
// Glazed drums, splayed setbacks, a pair of adjoining wings or a
// narrower upper terrace. Keep all their footprints inside the lot.
static void drum(P foot, P u, P v, float h, float taper, int sides, Tint glass, float bay, float floor) {
  P roof = add(foot, PT(0, h, 0));
  P a = add(foot, u), d = add(roof, mul(u, taper));
  for (int k = 1; k <= sides; k++) {
    float angle = k * 6.28318531f / sides;
    P dir = add(mul(u, cosf(angle)), mul(v, sinf(angle)));
    P b = add(foot, dir), c = add(roof, mul(dir, taper));
    P length = t3_vec3_sub(b, a);
    float bays = fmaxf(1, roundf(sqrtf(dot(length, length)) / bay));
    townWall(a, b, c, d, glass, bays, roundf(h / floor));
    townWall(d, c, roof, roof, lit(glass, 1.24f), 1, -1);
    a = b;
    d = c;
  }
}
static bool skylineTower(P base, P u, P v, float h, Tint stone, float bay, float floor) {
  float form = rnd();
  if (form > .72f)
    return false;
  Tint alloy = lit(t3_color_hex(0x98afad), .56f + .62f * rnd());
  Tint blue = lit(t3_color_hex(0x3d6474), .48f + 1.34f * rnd());
  float top = h * (.11f + .21f * rnd());
  if (form < .26f) {
    int facets = 6 + (int)(rnd() * 6);
    float taper = .69f + .26f * rnd();
    drum(base, u, v, h - top, taper, facets, blue, bay, floor);
    base.y += h - top;
    drum(base, mul(u, taper), mul(v, taper), top, taper * .82f, facets, stone, bay, floor);
    base.y += top;
    drum(base, mul(u, .34f), mul(v, .34f), 5, .68f, facets, alloy, 4, 6);
  } else if (form < .49f) {
    float low = h - top;
    P wing = add(base, mul(v, -.38f));
    block(wing, mul(u, .94f), mul(v, .62f), low, stone, bay, floor);
    wing = add(base, add(mul(u, .22f), mul(v, .59f)));
    block(wing, mul(u, .78f), mul(v, .38f), h, blue, bay, floor);
    wing.y += h;
    block(wing, mul(u, .81f), mul(v, .43f), 4, alloy, 6, 5);
    wing = add(base, mul(u, -.76f));
    block(wing, mul(u, .18f), mul(v, .96f), low * .85f, alloy, 3, 4);
  } else {
    float w = .86f + .11f * rnd();
    int levels = 2 + (int)(rnd() * 3);
    float trim = .13f + .12f * rnd();
    float step = top / (levels - 1);
    for (int i = 0; i < levels; i++) {
      float rise = i ? step : h - top;
      block(base, u, v, rise, stone, bay, floor);
      P strip = add(base, mul(v, -.95f));
      block(strip, mul(u, trim), mul(v, .14f), rise + 2, blue, bay, floor);
      base = add(base, mul(u, 1 - w));
      base.y += rise;
      u = mul(u, w);
      v = mul(v, .86f);
    }
    block(base, mul(u, .56f), mul(v, .42f), 9, alloy, 3.7f, 5);
  }
  return true;
}
#include "parcels.inc"
static void tower(P base, float size, float height, float angle, Tint hue) {
  if (underCliff(base, 9 + 1.62f * size) || inStreet(base, 1.27f * size + 1.5f))
    return;
  P u = lateral(angle, size), v = along(angle, size * (.58f + .73f * rnd()));
  if (!fitsSite(base, u, v, true)) {
    // Narrow the lot if the far end would occupy another address.
    // The core still has to leave room for lift shafts and stairs.
    if (size < 7 || height > size * 31)
      return;
    u = mul(u, .727f);
    v = mul(v, .727f);
    if (!fitsSite(base, u, v, true))
      return;
  }
  float bay = 1.7f + 2 * rnd(), floor = 3.1f + 1.5f * rnd();
  if (height < 43 && size > 3.1f) {
    // The survey samples roof tile colours. Separate warm clay and
    // weathered slate from the masonry or pale stucco below them.
    float chance = rnd(), pitch = chance < .2f ? 0 : fminf(.4f * height, size * (.21f + .42f * rnd()));
    Tint roof = lit(hue, .29f + .5f * rnd());
    if (chance > .83f)
      roof = lit(t3_color_hex(0x575452), .37f + .78f * rnd());
    Tint wall = chance < .23f   ? t3_color_hex(0xb9afa3)
                : chance > .81f ? t3_color_hex(0xe5dbc1)
                                : t3_color_hex(0xbda699);
    building(base, u, v, height - pitch, lit(wall, .4f + .43f * rnd()), bay, 3.2f, pitch, roof);
    if (rnd() < .33f) {
      P mid = add(base, mul(u, .53f * (rnd() > .5f ? 1 : -1)));
      mid.y += height - pitch * .7f;
      float flue = pitch > 0 ? .12f : .32f;
      block(mid, mul(u, flue), mul(v, flue * .78f), 1.2f + .46f * pitch, lit(wall, .51f), 4, 3);
    }
    return;
  }
  if (height > 82 && skylineTower(base, u, v, height, hue, bay, floor))
    return;
  float cap = height > 94 ? height * (.08f + .29f * rnd()) : 0;
  block(base, u, v, height - cap, hue, bay, floor);
  if (cap > 0) {
    float trim = .56f + .34f * rnd();
    base.y += height - cap;
    base = add(base, mul(u, (1 - trim) * (.6f * rnd() - .3f)));
    u = mul(u, trim);
    v = mul(v, .73f + .24f * rnd());
    block(base, u, v, cap, lit(hue, .92f + .26f * rnd()), bay, floor);
    base.y += cap;
    if (rnd() > .27f) {
      float hvac = 2 + 7 * rnd();
      P roof = add(base, mul(v, rnd() - .5f));
      block(roof, mul(u, .53f), mul(v, .36f), hvac, (Tint){.38f, .4f, .39f}, 2, 4);
      if (height > 310) {
        roof.y += hvac;
        block(roof, mul(u, .065f), mul(v, .053f), 12 + .19f * height, lit(hue, 1.25f), 5, 3);
      }
    }
  }
}
// Addresses on the west bank, the station road and the east
// embankment. Keep the plaza around each building clear of other roofs.
static const P landmarks[] = {{-392, TOWN_Y, -1650},  {1126, TOWN_Y, -1638}, {1652, TOWN_Y, -989},
                              {-1692, TOWN_Y, -2832}, {-1670, TOWN_Y, -850}, {-742, TOWN_Y, -1240},
                              {-612, TOWN_Y, -796},   {985, TOWN_Y, -1882}};
enum { SPIRES = sizeof landmarks / sizeof landmarks[0] };
static bool stationReserve(P p);
static void terminus(void);
static void surveyLine(void);
static bool inPlaza(P p) {
  if (stationReserve(p))
    return true;
  for (int i = 0; i < SPIRES; i++)
    if (hypotf(p.x - landmarks[i].x, p.z - landmarks[i].z) < (i == 1 ? 78 : 70))
      return true;
  return false;
}
// A many-sided roof with a different rake on each side of the summit.
// Solid metal faces have no floors or windows.
static void lantern(P foot, P u, P v, float rise, float trim, Tint stone) {
  P peak = add(foot, PT(0, rise, 0));
  P a = add(foot, u), b = add(peak, mul(u, trim));
  for (int i = 1; i <= 12; i++) {
    float angle = i * .52359878f;
    P step = add(mul(u, cosf(angle)), mul(v, sinf(angle)));
    P c = add(foot, step), d = add(peak, mul(step, trim));
    townWall(a, c, d, b, lit(stone, i % 3 == 0 ? 1.35f : .86f), 1, -1);
    a = c;
    b = d;
  }
}
#include "blocks.inc"
static void landmark(int index) {
  P base = landmarks[index];
  if (underCliff(base, 64))
    return;
  const float angle[] = {-.34f, .36f, -.41f, .17f, -.12f, -.58f, .27f, -.326f};
  P x = lateral(angle[index], 1), z = along(angle[index], 1);
  Tint limestone = t3_color_hex(0xdeb992), copper = t3_color_hex(0xb68045), slate = t3_color_hex(0x455267);
  Tint steel = t3_color_hex(0x939fa4), ink = t3_color_hex(0x294355);
  block(base, mul(x, 46), mul(z, 45), 35, steel, 2.2f, 5);
  base.y += 35;
  if (index == 7) {
    // The station tower stands in the saddle beyond the high park.
    // Three interlocking lobes change width at unequal setbacks.
    const int tiers[] = {122, 181, 164, 97, 83, 45};
    for (int j = 0; j < 6; j++) {
      float w = 46 - j * 5.8f;
      float h = tiers[j];
      drum(base, mul(x, w), mul(z, .84f * w), h, .86f, 9, lit(steel, .86f), 2.9f, 4.6f);
      for (int k = 0; k < 3; k++) {
        float a = angle[index] + k * 2.0943951f;
        P axis = lateral(a, w), out = along(a, w);
        P root = add(base, mul(axis, .72f));
        drum(root, mul(axis, .54f), mul(out, .43f), h + 7, .83f, 7, ink, 3.2f, 4);
        block(add(root, mul(axis, .46f)), mul(axis, .067f), mul(out, .144f), h + 14, limestone, 8, 19);
      }
      base.y += h;
      lantern(base, mul(x, w * .98f), mul(z, w * .94f), 9, .93f, copper);
      base.y += 8;
    }
    lantern(base, mul(x, 16), mul(z, 16), 79, .27f, limestone);
    base.y += 79;
    lantern(base, mul(x, 4.6f), mul(z, 4.6f), 103, .028f, steel);
  } else if (index == 5) {
    // Four long ribs frame the bronze shoulder of the west exchange.
    // Its narrower companion faces the other bend in the river.
    block(base, mul(x, 38), mul(z, 35), 74, slate, 3.7f, 5);
    base.y += 74;
    for (int k = 0; k < 4; k++) {
      P toe = add(base, add(mul(x, k & 1 ? 23 : -23), mul(z, k & 2 ? 21 : -21)));
      block(toe, mul(x, 6.5f), mul(z, 6.5f), 303, limestone, 8, 8);
      toe.y += 303;
      lantern(toe, mul(x, 7), mul(z, 7), 35, .21f, copper);
    }
    block(base, mul(x, 24), mul(z, 23), 277, ink, 2.7f, 3.7f);
    base.y += 277;
    block(base, mul(x, 25), mul(z, 24), 17, limestone, 3, 7);
    base.y += 17;
    drum(base, mul(x, 22), mul(z, 22), 66, .72f, 8, steel, 3, 4);
    base.y += 66;
    lantern(base, mul(x, 18), mul(z, 18), 34, .69f, copper);
    base.y += 34;
    lantern(base, mul(x, 12.4f), mul(z, 12.4f), 25, .3f, copper);
    base.y += 25;
    lantern(base, mul(x, 4), mul(z, 4), 64, .04f, steel);
  } else if (index == 6) {
    // An observatory on a narrow glass shaft with a split colonnade.
    drum(base, mul(x, 43), mul(z, 45), 71, .83f, 12, slate, 4, 4);
    base.y += 71;
    drum(base, mul(x, 31), mul(z, 31), 232, .81f, 12, ink, 3, 4);
    for (int k = 0; k < 8; k++) {
      float a = k * .78539816f + .17f;
      P toe = add(base, lateral(a, 29));
      block(toe, lateral(a, 4), along(a, 3), 241, limestone, 12, 14);
    }
    base.y += 232;
    drum(base, mul(x, 39), mul(z, 39), 18, .92f, 16, steel, 5, 6);
    base.y += 18;
    lantern(base, mul(x, 36), mul(z, 36), 24, .43f, slate);
    base.y += 24;
    lantern(base, mul(x, 16), mul(z, 16), 21, .31f, copper);
    base.y += 21;
    lantern(base, mul(x, 5), mul(z, 5), 42, .02f, copper);
  } else if (index == 3) {
    // A fluted bell tower on the north bank. Set the gold dome on
    // an open drum behind four corner turrets.
    block(base, mul(x, 42), mul(z, 37), 109, limestone, 3.5f, 5);
    base.y += 109;
    block(base, mul(x, 32), mul(z, 28), 202, slate, 2.2f, 4);
    for (int k = 0; k < 4; k++) {
      P corner = add(base, add(mul(x, k & 1 ? 31 : -31), mul(z, k & 2 ? 28 : -28)));
      block(corner, mul(x, 6), mul(z, 7), 213, limestone, 5, 9);
      corner.y += 213;
      lantern(corner, mul(x, 9), mul(z, 9), 25, .24f, copper);
    }
    base.y += 202;
    lantern(base, mul(x, 37), mul(z, 34), 29, .77f, limestone);
    base.y += 29;
    for (int k = 0; k < 12; k++) {
      P column = add(base, lateral(k * .52359878f, 23));
      block(column, mul(x, 3.7f), mul(z, 3.7f), 36, limestone, 4, 12);
    }
    base.y += 36;
    lantern(base, mul(x, 29), mul(z, 29), 12, .91f, slate);
    base.y += 12;
    lantern(base, mul(x, 26.4f), mul(z, 26.4f), 24, .22f, t3_color_hex(0x648079));
    base.y += 23;
    lantern(base, mul(x, 5.9f), mul(z, 5.9f), 29, .04f, steel);
  } else if (index == 4) {
    // The short tower steps down to an open roof terrace. The larger
    // shaft has a narrow plant room, cooling vents and an antenna.
    Tint trim = t3_color_hex(0x738689);
    for (int k = -1; k <= 1; k += 2) {
      P foot = add(base, mul(x, k * 26));
      float roof = k < 0 ? 323 : 282;
      float chiller = k < 0 ? 24 : 14;
      P u = mul(x, 17), v = mul(z, 26);
      float rise = 0;
      // Recess the two service floors behind a projecting canopy.
      const float level[3] = {k < 0 ? 103 : 87, 217, roof};
      for (int j = 0; j < 3; j++) {
        float band = j == 2 ? 0 : j ? 6 : 3;
        float height = level[j] - rise - band;
        Tint shade = blendSun(ink, trim, .035f + j * .09f + (k > 0 ? .162f : 0));
        block(foot, u, v, height, shade, k < 0 ? 2.6f : 3.48f, 4.14f);
        foot.y += height;
        if (band) {
          casing(foot, mul(u, 1.035f), mul(v, 1.033f), 1, trim, steel);
          block(foot, mul(u, .935f), mul(v, .94f), band, lit(slate, .46f), 2.1f, band);
          foot.y += band;
        }
        rise = level[j];
      }
      casing(foot, mul(x, 17.5f), mul(z, 26.5f), 1.35f, steel, trim);
      foot.y += 1.35f;
      P plant = add(foot, mul(z, k < 0 ? -5.2f : 8.4f));
      block(plant, mul(x, 12), mul(z, k < 0 ? 18 : 14), chiller, slate, 3, 5);
      P slab = add(plant, PT(0, chiller, 0));
      casing(slab, mul(x, 12.69f), mul(z, k < 0 ? 18.59f : 14.6f), 1.6f, lit(steel, .63f), steel);
      for (int i = 0; i < 2 - k; i++) {
        P fan = add(add(slab, mul(z, 9 * (i - 1))), mul(x, 4.66f));
        fan.y += 1.6f;
        drum(fan, mul(x, 3.1f), mul(z, 3.1f), 3.7f, .97f, 11, trim, 6, 6);
        fan.y += 3.7f;
        drum(fan, mul(x, 2.54f), mul(z, 2.54f), .28f, .91f, 11, lit(ink, .28f), 6, 6);
      }
      if (k < 0) {
        P radio = add(slab, add(mul(x, -6.3f), mul(z, -7)));
        radio.y += 1.6f;
        casing(radio, mul(x, 3.6f), mul(z, 6.8f), 7.42f, trim, slate);
        radio.y += 7.42f;
        lantern(radio, mul(x, 1.84f), mul(z, 1.84f), 29, .63f, steel);
        radio.y += 29;
        lantern(radio, x, z, 38, .31f, lit(limestone, 1.38f));
      } else {
        for (int i = 0; i < 6; i++) {
          P pot = add(foot, add(mul(x, (i % 3 - 1) * 10), mul(z, -12 - 9 * (i / 3))));
          casing(pot, mul(x, 4.28f), mul(z, 3.2f), 1.35f, slate, lit(ink, .29f));
          float top = 7.6f + 3.64f * rnd();
          estateTree(pot, 4.19f, angle[index], (Tint){.049f, .118f, .021f}, top);
        }
      }
    }
    // Two decks span the gap. Carry the front gallery past the
    // facades so the open garden and its two supports read from above.
    P bridge = add(add(base, mul(z, 16)), PT(0, 240, 0));
    casing(bridge, mul(x, 10), mul(z, 25), 2.75f, trim, slate);
    bridge.y += 2.75f;
    block(bridge, mul(x, 9), mul(z, 18), 7.86f, ink, 2.24f, 4);
    for (int k = -1; k <= 1; k += 2) {
      P pier = add(add(bridge, mul(x, k * 8.48f)), mul(z, 21.24f));
      casing(pier, mul(x, .863f), mul(z, 1.63f), 7.9f, limestone, steel);
    }
    bridge.y += 7.86f;
    casing(bridge, mul(x, 10), mul(z, 24), 1.52f, steel, slate);
    bridge.y += 1.52f;
    for (int i = 0; i < 4; i++) {
      P pot = add(add(bridge, mul(x, i % 2 ? 4.68f : -5.42f)), mul(z, i / 2 ? 18.5f : 6.47f));
      casing(pot, mul(x, 3.48f), mul(z, 4.41f), 1.12f, trim, ink);
      estateTree(pot, 3.47f, angle[index], (Tint){.084f, .149f, .047f}, 7.41f + rnd() * 4.7f);
    }
  } else if (index == 0) {
    // The riverfront rises in unequal steps from a 90 m podium.
    // Two stair towers terminate on terraces under the main crown.
    // Keep the office floors at human scale, including the setbacks.
    Tint granite = t3_color_hex(0x72685e), glass = t3_color_hex(0x395364);
    Tint trim = lit(limestone, .69f);
    for (int side = -1; side <= 1; side += 2) {
      P toe = add(base, add(mul(x, side * 34), mul(z, -17 * side)));
      float height = side > 0 ? 409 : 249;
      block(toe, mul(x, 11), mul(z, 21), height, granite, 3.45f, 4.25f);
      for (int j = -1; j <= 1; ++j) {
        P rib = add(toe, add(mul(x, 11 * side), mul(z, 17 * j)));
        casing(rib, mul(x, 1.6f), mul(z, j ? 3 : 1.32f), height + 3, trim, steel);
      }
      toe.y += height;
      casing(toe, mul(x, 12), mul(z, 22.5f), 1.8f, trim, slate);
      toe.y += 1.8f;
      block(toe, mul(x, 8), mul(z, 18), 26, glass, 2.7f, 4);
      toe.y += 26;
      casing(toe, mul(x, 8.4f), mul(z, 19), 3.7f, slate, steel);
      toe.y += 3.7f;
      block(add(toe, mul(z, -7)), mul(x, 5), mul(z, 8), 6, slate, 2, 4);
    }
    // A dark recessed plant floor separates the vertical piers at
    // each setback. Terminate in an open steel colonnade over glass.
    const float section[][3] = {{38, 35, 108}, {34, 31, 149}, {31, 29, 192},
                                {27, 25, 87}, {22, 20, 57}, {16, 15, 30}};
    for (unsigned i = 0; i < sizeof section / sizeof *section; i++) {
      float w = section[i][0], d = section[i][1], h = section[i][2];
      block(base, mul(x, w), mul(z, d), h, i < 2 ? granite : glass, i < 2 ? 3.6f : 2.7f, 3.95f);
      for (int side = -1; side <= 1; side += 2) {
        for (int k = -2; k <= 2; k++) {
          P foot = add(base, add(mul(x, side * w), mul(z, k * d * .445f)));
          float r = k == 0 ? 1.5f : k % 2 ? .69f : 2.16f;
          casing(foot, mul(x, r), mul(z, r), h + (k ? 2 : 6), trim, steel);
          foot = add(base, add(mul(x, k * w * .436f), mul(z, side * d)));
          casing(foot, mul(x, r), mul(z, 1.81f), h + 2, k ? trim : limestone, steel);
        }
      }
      base.y += h;
      casing(base, mul(x, w + .85f), mul(z, d + .85f), 1.67f, steel, slate);
      base.y += 1.67f;
      block(base, mul(x, w - 1), mul(z, d - 1), 5, ink, 3.2f, 5);
      base.y += 5;
    }
    drum(base, mul(x, 11), mul(z, 10), 39, .8f, 12, ink, 2.1f, 4.25f);
    for (int j = 0; j < 10; ++j) {
      P pier = add(base, lateral(angle[0] + .62831853f * j, 13));
      casing(pier, mul(x, 1.1f), mul(z, 1.1f), 42, steel, trim);
    }
    base.y += 39;
    lantern(base, mul(x, 15), mul(z, 15), 4, .93f, trim);
    base.y += 4;
    lantern(base, mul(x, 14), mul(z, 14), 23, .45f, lit(copper, .72f));
    base.y += 23;
    drum(base, mul(x, 5.8f), mul(z, 5.8f), 10, 1, 8, steel, 2.96f, 5);
    base.y += 10;
    lantern(base, mul(x, 3.67f), mul(z, 3.67f), 38, .074f, slate);
  } else if (index == 1) {
    // The three thin blue-glass wings end at different levels.
    for (int k = -1; k <= 1; k++) {
      P root = add(base, add(mul(x, 25 * k), mul(z, k * 7)));
      float rise = k == 0 ? 439 : (k < 0 ? 326 : 397);
      block(root, mul(x, 12.5f), mul(z, 26), rise, ink, 2.2f, 4.1f);
      for (int side = -1; side <= 1; side += 2) {
        P foot = add(root, add(mul(x, side * 10), mul(z, side * 25)));
        block(foot, mul(x, 2.5f), mul(z, 2.7f), rise + 8, steel, 4, 6);
      }
      root.y += rise;
      block(root, mul(x, 12), mul(z, 27), 5, slate, 3, 4);
      root.y += 5;
      block(root, mul(x, 8), mul(z, 19), 11, steel, 2, 5);
    }
  } else {
    block(base, mul(x, 31), mul(z, 36), 73, slate, 2.5f, 3.9f);
    base.y += 73;
    for (int k = 0; k < 8; k++) {
      float a = angle[2] + .7853982f * k;
      P root = add(base, lateral(a, 24));
      block(root, lateral(a, 6), along(a, 12), 201, steel, 2, 3);
      block(add(root, lateral(a, 5)), lateral(a, 3), along(a, 2), 226, slate, 5, 8);
    }
    base.y += 201;
    lantern(base, mul(x, 31), mul(z, 31), 60, .08f, slate);
    base.y += 57;
    lantern(base, mul(x, 3), mul(z, 3), 24, .02f, steel);
  }
}
// Setbacks on the far skyline must be broad enough to read at
// several kilometres. A few office blocks rise above each station.
// Convert the county survey coordinates to the wharf coordinate system.
static void beyondQuays(void) {
  const cw_blob *plan = cw_res_blob(outerPlan);
  if (!plan || !plan->len || plan->len % 8)
    CW_FATAL("Missing outer district plan");
  static const float centres[][5] = {
      {-1.70f, -2.94f, 457, 364, .22f}, {-.83f, -2.72f, 613, 485, -.17f},  {-.63f, -2.36f, 408, 327, .16f},
      {-2.3f, -2.12f, 382, 190, .52f},  {-1.49f, -2.22f, 390, 240, -.19f}, {-2.25f, -1.65f, 319, 235, .15f},
      {.23f, -3.02f, 481, 352, .38f},   {-.15f, -2.47f, 308, 266, .39f},   {.61f, -3.47f, 341, 152, .51f},
      {.784f, -2.68f, 410, 724, -.32f}, {1.189f, -2.72f, 363, 617, .23f},  {1.41f, -3.087f, 422, 479, -.07f},
      {1.96f, -2.83f, 532, 352, .62f},  {-1.67f, -.86f, 384, 256, .32f},   {3.15f, -1.65f, 358, 289, .55f},
      {3.1f, -.26f, 591, 340, -.46f},   {2.69f, 1.42f, 568, 229, .38f},    {2.05f, 2.83f, 518, 194, .12f},
      {.84f, 2.94f, 467, 209, -.33f},   {-.16f, 1.95f, 385, 287, -.04f}};
  seed = 0xa3b6502u;
  for (size_t i = 0; i < plan->len; i += 8) {
    const uint8_t *entry = plan->data + i;
    float a = (entry[0] + 256 * entry[1]) / 65535.f - .49413f;
    float b = (entry[2] + 256 * entry[3]) / 65535.f - .50314f;
    float det = .45074f * .44792f - .00084f * .00065f;
    float x = (a * .44792f - b * .00065f) / det;
    float y = (b * .45074f - a * .00084f) / det;
    P foot = PT(TOWN_X + TOWN_SPAN * x, TOWN_Y, TOWN_Z + TOWN_SPAN * y);
    float span = fmaxf(fabsf(a), fabsf(b));
    float taper = turnProgress((.449f - span) / .093f);
    float suburb = turnProgress((.388f - span) / .144f);
    float peak = 0, axis = 3.14159265f * (entry[7] / 255.f - .5f);
    for (unsigned j = 0; j < sizeof centres / sizeof centres[0]; j++) {
      const float *q = centres[j];
      float reach = hypotf(foot.x - q[0] * 1000, foot.z - q[1] * 1000);
      float rise = q[3] * turnProgress(1 - reach / q[2]);
      if (rise > peak) {
        peak = rise;
        axis = q[4];
      }
    }
    // Isolate each choice of architecture from the next address.
    seed = 0x81bd64 ^ (unsigned)(i + 7) * 0x79660c81;
    float tier = rnd();
    float grain = tuftField(foot.x * .0082f, foot.z * .0069f);
    float skyline =
        (8 + suburb * 10 + 36 * rnd() * rnd() + peak * (.066f + .93f * tier * tier) * (.88f + .35f * grain)) *
        taper;
    axis += .217f * grain + .19f * (rnd() - .5f);
    if (skyline < 18 - 6 * suburb || inPlaza(foot))
      continue;
    float extent = (7.8f + 11.2f * rnd()) * (1 - .26f * suburb) + turnProgress(skyline / 271) * 4.1f;
    const unsigned wall[] = {0x566c72, 0x947566, 0xd4b988, 0xbba494, 0x484f57, 0x78898e};
    Tint color = t3_color_hex(wall[(int)(rnd() * 6)]);
    if (skyline < 57 && peak < 40) {
      // Continue the low terraces and rooflines beyond the last station.
      // A narrow side street or a courtyard often separates the wings.
      float ht = skyline * (.57f + .34f * rnd());
      float w = extent * (.53f + .37f * rnd());
      tower(foot, w, ht, axis, color);
      if (extent > 10 && rnd() > .62f) {
        P adjacent = add(foot, lateral(axis, w * 1.78f));
        tower(adjacent, w * .73f, ht * (.57f + .67f * rnd()), axis + rnd() * .25f, color);
      }
    } else
      tower(foot, extent, skyline, axis, color);
  }
}

// Neighbourhoods follow the roads and villages in the outer survey.
// Several will be seen against the inside wall of the headland. Keep
// grazing land between them and reserve each actual street address.
static float centreHeight(P p) {
  static const struct { float x, z, u, v, tilt, top; } centres[] = {
      {439,-4248,468,726,.38f,482}, {1046,-4680,361,547,-.53f,347},
      {1314,-5308,499,662,-.3f,626}, {1057,-5718,391,338,.71f,393},
      {1706,-6635,766,480,.27f,348}, {2688,-4567,691,327,.12f,369},
      {3519,-3942,347,832,.46f,297}, {3943,-4586,626,531,-.43f,434},
      {-1703,-5187,539,716,.51f,395}, {-2148,-5690,568,357,.03f,269},
      {-2983,-5898,596,618,.27f,505}, {-3691,-4794,433,661,-.6f,284},
      {-4423,-3356,818,539,.92f,418}, {-3964,-1761,525,474,-.3f,319},
      {-4977,1224,774,648,.61f,319}, {4986,812,575,731,.41f,294},
  };
  float peak=0;
  for (unsigned j=0; j<sizeof centres/sizeof centres[0]; j++) {
    float dx=p.x-centres[j].x, dz=p.z-centres[j].z;
    if (fabsf(dx)>1400 || fabsf(dz)>1400)
      continue;
    float a=centres[j].tilt;
    float d=hypotf((dx+a*dz)/centres[j].u,(dz-a*dx)/centres[j].v);
    peak=fmaxf(peak,centres[j].top*turnProgress(1.1f-d));
  }
  return peak;
}

// The small river towns beyond the ring roads are visible as separate
// settlements. Project the address back through the valley and county
// registrations from sbsky. Stop well before the camera's far plane.
static void riverTowns(void) {
  const cw_blob *plan = cw_res_blob(villagePlan);
  if (!plan || !plan->len || plan->len % 8)
    CW_FATAL("Missing river town survey");
  unsigned keep = seed;
  for (size_t i = 0; i < plan->len; i += 8) {
    const uint8_t *lot = plan->data + i;
    float u = (lot[0] + 256 * lot[1]) / 65535.f - .50257f;
    float v = (lot[2] + 256 * lot[3]) / 65535.f - .50643f;
    float det = .47347f * .47123f - .00057f * .00026f;
    float a = (u * .47123f - v * .00057f) / det;
    float b = (v * .47347f - u * .00026f) / det;
    det = .45074f * .44792f - .00065f * .00084f;
    float x = (a * .44792f - b * .00065f) / det;
    float z = (b * .45074f - a * .00084f) / det;
    P base = PT(TOWN_X + x * TOWN_SPAN, TOWN_Y, TOWN_Z + z * TOWN_SPAN);
    if (underCliff(base, 21) || stationReserve(base) || inStreet(base, 13))
      continue;
    float reach = turnProgress((.408f - hypotf(u, v)) / .083f);
    seed = 0x42bccd47u ^ 0x917bf095u * (unsigned)(i + 41);
    float axis = 3.14159265f * (lot[7] / 255.f - .5f);
    float field = tuftField(.0014f * base.x, .0018f * base.z);
    float hill = turnProgress(.56f + field);
    float w = 10 + rnd() * 12, d = 7 + rnd() * 8;
    P alongLot = lateral(axis, w), acrossLot = along(axis, d);
    float height = (9 + 19 * rnd() + hill * (12 + 64 * rnd() * rnd())) * reach;
    float core = centreHeight(base) * reach;
    if (core > 18) {
      float bias = rnd();
      float rise = height + core * (.15f + .82f*bias*bias);
      float width = 10 + 5*rnd() + 10*turnProgress(rise/351);
      const unsigned finish[] = {0x5d7385,0x93afb0,0xbebbb0,0x546767,0xce997e,0x7e897d};
      tower(base,width,rise,axis,t3_color_hex(finish[(int)(rnd()*6)]));
      continue;
    }
    if (height < 8 || !fitsSite(base, alongLot, acrossLot, true))
      continue;
    Tint roof = t3_color_hex((lot[4] << 16) + (lot[5] << 8) + lot[6]);
    Tint wall = t3_color_hex(rnd() < .35f ? 0xd4c5ac : rnd() < .5f ? 0x91a9ae : 0xb19a89);
    building(base, alongLot, acrossLot, height, lit(wall, .46f + .52f * rnd()), 3.9f, 4.2f,
             height < 27 ? d * .45f : 0, roof);
    if (height > 49 && rnd() < .23f) {
      base.y += height;
      float top = 12 + 97 * rnd() * rnd();
      block(base, mul(alongLot, .62f), mul(acrossLot, .87f), top, wall, 3.9f, 4.4f);
    }
  }
  seed = keep;
}

// Locate clusters along different streets. The seed image supplies
// roof colours and keeps roads, the stadium and the river free of towers.
static void northRidge(void);
static void crossings(void);
static void metropolis(int end) {
  clearParcels();
  memset(cityShade->pixels, 0, DISTRICT * DISTRICT * 4);
  memset(escarpment, 0, sizeof escarpment);
  memset(rooftops->pixels, 0, TERRACE * TERRACE * 4);
  surveyLine();
  northRidge();
  crossings();
  for (int i = -19; i <= end; i++) {
    for (int side = -1; side <= 1; side += 2) {
      P *a = section(side, i - 1), *b = section(side, i);
      for (int j = 0; j < RANGE_COLS - 1; j += 4) {
        townShade(a[j], a[j + 4], b[j], 155);
        townShade(b[j], a[j + 4], b[j + 4], 155);
      }
    }
    P a = section(-1, i - 1)[0], b = section(-1, i)[0], c = section(1, i - 1)[0], d = section(1, i)[0];
    townShade(a, b, c, 155);
    townShade(c, b, d, 155);
  }
  static const float district[][5] = {{-.49f, -1.57f, 467, 709, -.34f}, {-.93f, -1.12f, 321, 359, .43f},
                                      {.87f, -1.938f, 441, 550, .36f},  {.74f, .16f, 355, 255, -.42f},
                                      {1.49f, -1.08f, 286, 349, .41f},  {2.03f, -.85f, 241, 183, -.36f},
                                      {2.08f, .49f, 201, 208, .18f},    {.81f, -.18f, 206, 175, .05f}};
  material(METRO);
  seed = 0x48e60au;
  const cw_blob *plan = cw_res_blob(addresses);
  if (!plan || !plan->len || plan->len % 8)
    CW_FATAL("Missing city plan");
  for (size_t i = 0; i < plan->len; i += 8) {
    const uint8_t *entry = plan->data + i;
    float u = (entry[0] + 256 * entry[1]) / 65535.f, v = (entry[2] + 256 * entry[3]) / 65535.f;
    const uint8_t *roof = entry + 4;
    P base = PT(TOWN_X + TOWN_SPAN * (u - .5f), TOWN_Y, TOWN_Z + TOWN_SPAN * (v - .5f));
    // Diminish the relief gradually where the survey ends rather than
    // ending the skyline on a single perfectly straight line.
    float relief = turnProgress((.461f - fmaxf(fabsf(u - .5f), fabsf(v - .5f))) * 17);
    if (relief < .11f)
      continue;
    seed = 0x73642a ^ (unsigned)(i + 17) * 0x8139717f;
    float height = 5 + 13 * rnd(), size = 4.1f + 6.6f * rnd(), angle = 3.14159265f * (entry[7] / 255.f - .5f);
    float rise = 0;
    for (unsigned k = 0; k < sizeof district / sizeof district[0]; k++) {
      const float *q = district[k];
      float d = hypotf(base.x - q[0] * 1000, base.z - q[1] * 1000);
      float cluster = q[3] * turnProgress(1 - d / q[2]);
      if (cluster > rise) {
        rise = cluster;
        angle = q[4];
      }
    }
    height = (height + rise * (.09f + .91f * rnd() * rnd())) * relief;
    size = (size + 5 * turnProgress(rise / 96)) * (.67f + .33f * relief);
    Tint hue = t3_color_hex((roof[0] << 16) + (roof[1] << 8) + roof[2]);
    if (height > 49)
      hue = t3_color_hex(rnd() < .43f ? 0x78929d : rnd() < .54f ? 0xd3c8ac : 0x88939e);
    // The fitted terraces on both sides of the river supply smaller
    // houses. Raise just the tall buildings from the skyline samples.
    if (height < 24)
      continue;
    if (!inPlaza(base))
      tower(base, size, height, angle, hue);
  }
  beyondQuays();
  riverTowns();
  neighbourhoods();
  courts();
  avenuesAndYards();
  driveways();
  streetTrees();
  streetSurface();
  terminus();
  for (int i = 0; i < SPIRES; i++)
    landmark(i);
  flush();
  cityShade->version++;
  rooftops->version++;
}
