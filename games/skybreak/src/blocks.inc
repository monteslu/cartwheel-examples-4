// Replace the broad city blocks with individual houses along the river.
// In the final bend the drop to the rooftops shrinks to 260 metres.
// The facade shader also carries the crowns of street trees. In the
// range -5..-3, the two attributes give the XZ component of the leaf
// normal. Keep the same tangent around each lobe as the sun turns.
static void treeTip(P corner, P heart, Tint tint) {
  P ray = t3_vec3_sub(corner, heart);
  float length = fmaxf(.003f, sqrtf(ray.x * ray.x + ray.z * ray.z));
  vertex(corner, tint, .963f * ray.x / length, -4 + .963f * ray.z / length);
}
static void foliageBall(P root, float w, float d, float angle, float level, float radius, Tint leaf) {
  P heart = add(root, PT(0, level, 0));
  P top = add(heart, add(lateral(angle, w * (rnd() - .5f) * .74f), PT(0, radius, 0)));
  P bottom = add(heart, PT(0, -radius * .83f, 0));
  int knots = 5 + (int)(3 * rnd());
  P crown[7];
  for (int j = 0; j < knots; j++) {
    float a = 6.28318531f * (j + .348f * rnd()) / knots;
    P offset = add(lateral(angle, w * cosf(a)), along(angle, d * sinf(a)));
    crown[j] = add(add(heart, mul(offset, .79f + .38f * rnd())), PT(0, radius * .48f * (rnd() - .5f), 0));
  }
  for (int j = 0; j < knots; j++) {
    P a = crown[j], b = crown[(j + 1) % knots];
    townShade(a, b, top, 168);
    townShade(a, b, bottom, 177);
    treeTip(a, heart, leaf);
    treeTip(b, heart, leaf);
    vertex(top, lit(leaf, 1.27f), 0, -4);
    treeTip(b, heart, leaf);
    treeTip(a, heart, leaf);
    vertex(bottom, lit(leaf, .147f), 0, -4);
  }
}
static void estateTree(P root, float size, float angle, Tint leaf, float height) {
  // The next planting site is independent of this crown's complexity.
  rnd();
  unsigned next = seed;
  seed ^= 0x57a9c1e7u;
  float aspect = .62f + .46f * rnd();
  float axis = 6.28318531f * rnd();
  float spread = .74f + .28f * rnd();
  float trunk = .31f + .15f * rnd();
  foliageBall(root, spread * size, aspect * size, angle, height * (1 + trunk) * .5f,
              height * (1 - trunk) * .5f, leaf);
  int clusters = (int)(.73f + 1.96f * rnd());
  for (int i = 0; i < clusters; i++) {
    float az = axis + i * 2.67f + .48f * rnd();
    float scale = size * (.376f + .271f * rnd());
    P offset = add(lateral(angle, cosf(az)), along(angle, sinf(az) * aspect));
    P centre = add(root, mul(offset, size * (.49f + .37f * rnd())));
    float altitude = height * (.46f + .253f * rnd());
    float depth = scale * (.65f + .34f * rnd());
    float rise = height * (.17f + .113f * rnd());
    foliageBall(centre, scale, depth, az, altitude, rise, lit(leaf, .81f + .42f * rnd()));
  }
  seed = next;
}
// The kerb is light, the base of the wall is in the shade. Keep some
// patches of scrub along garden walls, always clear of the road.
static void apronVertex(P p, P axis, P origin, Tint stone) {
  vertex(p, stone, dot(t3_vec3_sub(p, origin), axis), -6);
}
static void pavedApron(const Parcel *site, float margin, Tint stone) {
  P p = site->centre;
  p.y += .17f + .23f * rnd();
  P across = unit(site->east), alongLot = unit(site->north);
  float sun = fmaxf(.2f, day.direction.y);
  float x = dot(site->east, across), z = dot(site->north, alongLot);
  float widthX = margin * (.67f + .33f * rnd()), widthZ = margin * (.74f + .26f * rnd());
  P rim[4], foot[4];
  for (int i = 0; i < 4; i++) {
    float u = i == 1 || i == 2 ? 1 : -1, v = i >= 2 ? 1 : -1;
    rim[i] = add(add(p, mul(across, u * (x + widthX))), mul(alongLot, v * (z + widthZ)));
    foot[i] = add(add(p, mul(across, u * (x * .88f))), mul(alongLot, v * (z * .88f)));
  }
  for (int i = 0; i < 4; i++) {
    int j = (i + 1) % 4;
    P axis = unit(t3_vec3_sub(rim[i], rim[j]));
    Tint inner = lit(stone, .14f + .11f * sun);
    apronVertex(rim[i], axis, p, stone);
    apronVertex(rim[j], axis, p, stone);
    apronVertex(foot[j], axis, p, inner);
    apronVertex(foot[j], axis, p, inner);
    apronVertex(foot[i], axis, p, inner);
    apronVertex(rim[i], axis, p, stone);
  }
}
static void avenuesAndYards(void) {
  unsigned saved = seed;
  for (unsigned id = 1; id <= parcelCount; id++) {
    const Parcel *site = &parcel[id];
    P lot = site->centre;
    float d2 = lot.x * lot.x + lot.z * lot.z;
    if (d2 > 4200 * 4200)
      continue;
    seed = (unsigned)(lot.x + 7000) * 0x43c782abu ^ (unsigned)(lot.z + 7000) * 0x42738f11u;
    float zone = tuftField(lot.x * .00213f, lot.z * .00346f);
    float green = turnProgress(.53f + 1.13f * zone);
    float extra = 3.16f + 5.67f * rnd();
    if (!inStreet(lot, site->radius + extra)) {
      Tint walk = lit((Tint){.169f, .164f, .142f}, .52f + .74f * rnd());
      pavedApron(site, extra, blendSun(walk, (Tint){.049f, .071f, .024f}, green * .89f));
    }
    float scale = 1 - turnProgress((sqrtf(d2) - 2950) / 1190);
    int plant = (int)(scale * (1.14f + green * 3.99f) + rnd());
    for (int i = 0; i < plant; i++) {
      float w = 3.73f + 5.22f * rnd();
      float shift = (rnd() - .5f) * 2.86f;
      bool side = rnd() < .5f;
      P edge = side ? site->north : site->east;
      P path = side ? site->east : site->north;
      if (rnd() < .5f)
        edge = mul(edge, -1);
      P root =
          add(add(lot, mul(path, shift)), add(edge, mul(unit(edge), extra + w * (.68f + 1.43f * rnd()))));
      if (inStreet(root, .74f * w) || underCliff(root, w) || inPlaza(root) ||
          !fitsSite(root, PT(.4f * w, 0, 0), PT(0, 0, .4f * w), false))
        continue;
      float fresh = rnd() * .91f;
      Tint leaf = blendSun((Tint){.029f, .073f, .017f}, (Tint){.081f, .136f, .038f}, fresh);
      float height = w * (1.21f + 1.51f * rnd());
      estateTree(root, w, 6.283185f * rnd(), leaf, height);
    }
  }
  seed = saved;
  flush();
}
// Utility rooms and chimney stacks break up roofs viewed
// steeply from the trail. Use solid walls for flues and machinery.
static void casing(P p, P u, P v, float h, Tint wall, Tint top) {
  P ground[4] = {add(add(p, u), v), add(t3_vec3_sub(p, u), v), t3_vec3_sub(t3_vec3_sub(p, u), v),
                 t3_vec3_sub(add(p, u), v)};
  P roof[4];
  for (int i = 0; i < 4; i++)
    roof[i] = add(ground[i], PT(0, h, 0));
  for (int i = 0; i < 4; i++) {
    int j = (i + 1) % 4;
    townWall(ground[i], ground[j], roof[j], roof[i], wall, 1, -1);
  }
  townWall(roof[0], roof[1], roof[2], roof[3], top, 1, -1);
}
// From an elevated view the space between houses is as important as
// the blocks themselves. Join a driveway to a real kerb, testing the
// oriented plot against the neighbours before adding parked vehicles.
static void entrance(const Parcel *lot) {
  float offset = 0;
  const Street *road = frontage(lot->centre, &offset);
  if (!road || fabsf(offset) < road->width + 2)
    return;
  float sign = offset > 0 ? -1 : 1;
  P normal = PT(-sign * road->tangent.z, 0, sign * road->tangent.x);
  P u = unit(lot->east), v = unit(lot->north);
  float x = dot(u, lot->east), z = dot(v, lot->north);
  float radius = fminf(x / fmaxf(.001f, fabsf(dot(u, normal))), z / fmaxf(.001f, fabsf(dot(v, normal))));
  float gap = fabsf(offset) - road->width - radius;
  if (gap < 2 || gap > 31)
    return;
  float shift = (rnd() - .5f) * .74f * fminf(x, z);
  float width = .86f + rnd() * 1.18f;
  P side = mul(road->tangent, width);
  P foot = add(add(lot->centre, mul(normal, radius - 1.6f)), mul(road->tangent, shift));
  P kerb = add(foot, mul(normal, gap + 1.48f));
  P mid = add(foot, mul(normal, gap * .5f + 1.6f));
  if (gap > 7 && !fitsSite(mid, mul(side, .81f), mul(normal, gap * .25f), false))
    return;
  foot.y += .296f;
  kerb.y += .053f;
  Tint colour = lit((Tint){.152f, .146f, .128f}, .57f + .94f * rnd());
  Tint base = lit(colour, .31f);
  apronVertex(add(foot, side), normal, foot, base);
  apronVertex(add(kerb, side), normal, foot, colour);
  apronVertex(t3_vec3_sub(kerb, side), normal, foot, colour);
  apronVertex(t3_vec3_sub(kerb, side), normal, foot, colour);
  apronVertex(t3_vec3_sub(foot, side), normal, foot, base);
  apronVertex(add(foot, side), normal, foot, base);
  if (gap < 8 || rnd() > .26f || width < 1.12f || !fitsSite(mid, road->tangent, mul(normal, 2.4f), false))
    return;
  unsigned hues[] = {0x405570, 0xb4b4ad, 0xddd9cf, 0x38454c, 0x9e3129,
                     0x576777, 0xc2c8c7, 0x222427, 0xb1b6bb};
  Tint paint = t3_color_hex(hues[(int)(rnd() * 9)]);
  P longitudinal = mul(normal, 1.97f + .46f * rnd()), lateral = mul(road->tangent, .89f + .11f * rnd());
  mid.y += .19f;
  casing(mid, lateral, longitudinal, .926f, lit(paint, .59f), paint);
  mid.y += .92f;
  casing(add(mid, mul(normal, .14f)), mul(lateral, .89f), mul(longitudinal, .62f), .56f,
         t3_color_hex(0x233141), lit(paint, .95f));
}
static void driveways(void) {
  unsigned saved = seed;
  seed = 0x9f437dce;
  for (unsigned id = 1; id <= parcelCount; id++)
    entrance(&parcel[id]);
  seed = saved;
  flush();
}

static void roofLine(P p, P d, P l, float top, float pitch, Tint wall) {
  p.y += top;
  P offset = mul(d, (rnd() - .5f) * 1.11f);
  if (pitch > .3f) {
    // Extend down through the roof so stacks in a hip are seated.
    float size = .35f + .57f * rnd();
    P u = mul(unit(d), size), v = mul(unit(l), size * .71f);
    P stack = add(p, add(offset, mul(l, .18f)));
    stack.y -= .19f;
    float h = 1.14f + pitch * (.81f + .34f * rnd());
    casing(stack, u, v, h, lit(wall, .52f), lit(wall, 1.19f));
    if (rnd() > .46f) {
      stack.y += h;
      casing(stack, mul(u, 1.27f), mul(v, 1.32f), .38f, lit(wall, .78f), lit(wall, .42f));
    }
    return;
  }
  float extent = .15f + .19f * rnd();
  P lid = add(add(p, offset), mul(l, (rnd() - .5f) * .77f));
  Tint metal = blendSun(wall, (Tint){.23f, .261f, .259f}, .41f);
  float height = .71f + 2.12f * rnd();
  casing(lid, mul(d, extent), mul(l, .373f), height, lit(metal, .56f), lit(metal, .93f));
  if (rnd() > .53f) {
    lid.y += height;
    casing(lid, mul(d, extent * .88f), mul(l, .26f), .48f, lit(metal, .27f), lit(metal, 1.12f));
  }
}
// Shape long parcels into attached houses and stagger the back wall
// and cornice. Face the neighbouring roofs with the same local stone.
static void townHouse(P p, P d, P l, float height, float pitch, Tint wall, Tint roof) {
  float bay = 2.42f + .79f * rnd();
  building(p, d, l, height, wall, bay, 3.29f, pitch, roof);
  if (rnd() < .62f)
    roofLine(p, d, l, height, pitch, wall);
}
static void neighbourhoods(void) {
  const cw_blob *plan = cw_res_blob(streets);
  if (!plan || !plan->len || plan->len % 12)
    CW_FATAL("Missing riverfront plan");
  int last = -1;
  for (size_t i = 0; i < plan->len; i += 12) {
    const uint8_t *e = plan->data + i;
    int cell = (e[1] >> 5) + 8 * (e[3] >> 5);
    if (cell != last) {
      flush();
      last = cell;
    }
    float u = (e[0] + e[1] * 256) / 65535.f - .5f, v = (e[2] + e[3] * 256) / 65535.f - .5f;
    P root = PT(TOWN_X + u * TOWN_SPAN, TOWN_Y, TOWN_Z + v * TOWN_SPAN);
    if (inPlaza(root) || underCliff(root, 16))
      continue;
    float a = e[4] / 255.f * 3.14159265f;
    seed = 0x75d019ad ^ (unsigned)(i + e[11]) * 0xc7101u;
    float x = e[5] * .1f, z = e[6] * .1f;
    if (e[10] && inStreet(root, fmaxf(1.6f, .817f * x)))
      continue;
    if (e[10]) {
      if (!fitsSite(root, PT(.29f * x, 0, 0), PT(0, 0, .29f * x), false))
        continue;
      float sun = .61f + .51f * rnd();
      Tint base = {sun * (.024f + .045f * rnd()), sun * (.054f + .083f * rnd()),
                   sun * (.013f + .018f * rnd())};
      estateTree(root, x * 1.26f, a, base, 2.71f + z * (.94f + 1.86f * rnd()));
      continue;
    }
    float offset = 0;
    const Street *road = frontage(root, &offset);
    if (road && fabsf(offset) > 1.03f) {
      // The near and far ends of a terrace share the survey direction.
      // Keep a small variation in setbacks along each side of a block.
      float side = offset > 0 ? 1 : -1;
      a = atan2f(road->tangent.z, road->tangent.x);
      float set = road->width + z + 2.06f + .018f * e[11];
      float shift = side * fminf(set + 6.1f, fmaxf(set, fabsf(offset))) - offset;
      root = add(root, mul(PT(-road->tangent.z, 0, road->tangent.x), shift));
      if (inPlaza(root) || underCliff(root, 13) || inStreet(root, z + .52f))
        continue;
      P u = lateral(a, x), v = along(a, z);
      bool blocked = false;
      for (int j = 0; j < 4; j++) {
        P corner = add(root, add(mul(u, j & 1 ? 1 : -1), mul(v, j & 2 ? 1 : -1)));
        if (inStreet(corner, .83f))
          blocked = true;
      }
      if (blocked)
        continue;
    } else if (inStreet(root, sqrtf(x * x + z * z) + .62f))
      continue;
    // Clay and lead roofs carry separate pitches. The underlying image
    // supplies a local palette for a block of adjoined masonry houses.
    float zone = tuftField(root.x * .0082f, root.z * .0064f);
    float floors = fmaxf(1, roundf(2.62f + 1.38f * zone + 3.2f * rnd()));
    Tint roof = t3_color_hex((e[7] << 16) + (e[8] << 8) + e[9]);
    bool tile = e[7] > e[8] + 22;
    float pitch = tile ? z * (.39f + .48f * rnd()) : rnd() > .76f ? .32f * z : 0;
    float height = .78f + floors * 3.24f;
    float warm = .7f + .3f * rnd();
    unsigned colour = rnd() < .28f ? 0xa7907a : rnd() < .47f ? 0xc3b69f : 0xe3dfca;
    Tint wall = lit(t3_color_hex(colour), .38f + .36f * rnd());
    roof = lit(roof, (tile ? .8f : .55f) * warm);
    P d = lateral(a, x), l = along(a, z);
    if (!fitsSite(root, d, l, true))
      continue;
    float terrace = .46f + .31f * zone;
    if (x > 10.2f && rnd() < terrace) {
      float split = .33f + .31f * rnd();
      P first = add(root, mul(d, split - 1));
      P second = add(root, mul(d, split));
      float cut = .19f + .34f * rnd();
      float step = rnd() < .4f ? 3.24f : -3.24f;
      float setback = .98f - .29f * rnd();
      townHouse(first, mul(d, split - .004f), l, height, pitch, wall, roof);
      float slope = rnd() < .28f ? 0 : pitch * (.69f + .65f * rnd());
      Tint tint = lit(wall, .582f + .72f * rnd());
      townHouse(add(second, mul(l, (1 - setback) * .93f)), mul(d, .996f - split), mul(l, setback),
                fmaxf(4, height + step), slope, tint, blendSun(roof, (Tint){.071f, .065f, .074f}, cut));
    } else {
      townHouse(root, d, l, height, pitch, wall, roof);
    }
  }
  flush();
}
// Avenues planted at different dates. Short runs of plane trees line
// broad pavements. Leave space at side streets, on the quays, and on
// both sides of the bridge ramps.
static void streetTrees(void) {
  seed = 0xc36a7d1u;
  for (int row = 0; row < AVENUES; ++row) {
    const Avenue *ave = &avenues[row];
    float height = (10 + 8 * rnd()) * (ave->width / 16 + .5f);
    float planted = .32f + .55f * rnd();
    for (int j = 0; j < turns(ave); ++j) {
      if (j == ave->deck || rnd() > planted)
        continue;
      P a = junction(ave, j), ab = t3_vec3_sub(junction(ave, j + 1), a);
      float len = sqrtf(dot(ab, ab));
      P f = mul(ab, 1 / len), side = PT(-f.z, 0, f.x);
      for (int e = -1; e <= 1; e += 2) {
        float h = height * (.78f + .27f * rnd());
        for (float s = 17 + 8 * rnd(); s < len - 16; s += h * (.72f + .76f * rnd())) {
          if (rnd() < .14f)
            continue;
          float w = .33f * h * (.86f + .42f * rnd());
          P p = add(a, add(mul(f, s), mul(side, e * (ave->width + 3.82f + rnd()))));
          float u = ((p.x - TOWN_X) / TOWN_SPAN + .5f) * 660;
          float v = ((p.z - TOWN_Z) / TOWN_SPAN + .5f) * 660;
          if (u < 33 || u > 628 || v < 32 || v > 625 || fabsf(u - riverX(v)) < 38 || inPlaza(p) ||
              underCliff(p, w) || inStreet(p, 2.55f) ||
              !fitsSite(p, PT(.3f * w, 0, 0), PT(0, 0, .3f * w), false))
            continue;
          float t = rnd();
          Tint foliage = {.029f + .037f * t, .067f + .071f * t, .014f + .019f * t};
          estateTree(p, w, 3.14f * rnd(), foliage, h * (.78f + .45f * rnd()));
        }
      }
    }
  }
  flush();
}

// Work down the new streets in short groups. Fit homes into the gaps
// between older buildings. Change the roof pitch and the storey count
// together along a row but let each frontage have its own materials.
static void courts(void) {
  unsigned saved = seed;
  for (int id = mainStreets; id < streetsTotal; ++id) {
    const Street *road = addressBook + id;
    P u = road->tangent, north = PT(-u.z, 0, u.x);
    seed = 0x8e773f6du * (id + 1);
    int sides = rnd() < .69f ? 2 : 1;
    int side = rnd() < .5f ? -1 : 1;
    for (int row = 0; row < sides; row++, side = -side) {
      float span = road->span - road->start - road->end;
      float s = road->start + 11 + fmaxf(0, span - 67) * rnd();
      int count = 3 + (int)(5 * rnd());
      float floors = 2 + floorf(5 * rnd());
      float depth = 4.12f + 3.77f * rnd();
      float pitch = rnd() < .28f ? 0 : .25f + .49f * rnd();
      Tint brick = t3_color_hex(rnd() < .27f ? 0xb88066 : rnd() < .61f ? 0xe4daca : 0xbac5cd);
      Tint tile = t3_color_hex(rnd() < .32f ? 0x485665 : rnd() < .62f ? 0x904f3c : 0x6d6866);
      if (rnd() < .09f)
        continue;
      for (int k = 0; k < count; k++) {
        float w = 3.56f + 4.42f * rnd();
        float d = depth * (.86f + .29f * rnd());
        float setback = 2.98f + 1.84f * rnd();
        float at = s + w;
        s += 2 * w + .42f + 1.87f * rnd();
        if (s >= road->span - road->end - 8)
          break;
        P p = add(add(road->origin, mul(u, at)), mul(north, side * (road->width + setback + d)));
        if (dot(p, p) > 3430 * 3430 || inPlaza(p) || underCliff(p, 12) || inStreet(p, d + .67f))
          continue;
        P width = mul(u, w), length = mul(north, d);
        bool blocked = false;
        for (int j = 0; j < 4; j++) {
          P corner = add(p, add(mul(width, j & 1 ? 1 : -1), mul(length, j & 2 ? 1 : -1)));
          if (inStreet(corner, 1))
            blocked = true;
        }
        if (blocked || !fitsSite(p, width, length, true))
          continue;
        float h = 3.12f * (floors + roundf(rnd() * 1.41f - .65f)) + .81f;
        Tint coat = lit(brick, .36f + .38f * rnd());
        Tint lid = lit(tile, .63f + .52f * rnd());
        townHouse(p, width, length, h, pitch * d * (.73f + .48f * rnd()), coat, lid);
      }
    }
  }
  seed = saved;
}
