// Angular stone fragments share a local fracture direction. The buried
// skirt seats the stones in the slope while the upper planes catch sun.
static void stoneFace(P a, P b, P c, Tint base, float beam, P outward) {
  P normal = t3_vec3_normalize(cross(t3_vec3_sub(b, a), t3_vec3_sub(c, a)));
  if (dot(normal, outward) < 0)
    normal = mul(normal, -1);
  Tint tint = daylight(base, normal, beam);
  P p[] = {a, b, c};
  float x = fabsf(normal.x), y = fabsf(normal.y), z = fabsf(normal.z);
  for (int i = 0; i < 3; i++) {
    float u = x > y && x > z ? p[i].z : p[i].x;
    float v = y > x && y > z ? p[i].z : p[i].y;
    vertex(p[i], tint, .47f * u + .13f * v, .52f * v - .11f * u);
  }
}
static void slab(P root, P normal, P across, float r, float angle) {
  P along = cross(normal, across);
  P u = add(mul(across, cosf(angle)), mul(along, sinf(angle)));
  P v = cross(normal, u);
  float width = .43f + .51f * rnd(), height = .32f + .64f * rnd();
  P lip = add(root, mul(normal, r * height));
  int count = 5 + (int)(rnd() * 4);
  P lower[8], upper[8];
  float beam = cloudCover(lip);
  intercept(add(root, mul(normal, .34f * r * height)), r, 0);
  Tint hue = t3_color_hex(route == ICEFALL ? 0xb2daee : route == CATHEDRAL ? 0xf89e6c : 0xc9c4b2);
  hue = lit(hue, .74f + .61f * rnd());
  for (int i = 0; i < count; i++) {
    float a = (i + .34f * rnd()) * 6.2831853f / count;
    P radial = add(mul(u, cosf(a)), mul(v, width * sinf(a)));
    lower[i] = add(add(root, mul(radial, r * (.88f + .38f * rnd()))), mul(normal, -.46f * r));
    upper[i] = add(add(lip, mul(radial, r * (.44f + .38f * rnd()))),
                   mul(normal, -r * height * (.13f + .48f * rnd())));
  }
  for (int i = 0; i < count; i++) {
    int j = (i + 1) % count;
    P radial = t3_vec3_sub(upper[i], lip);
    stoneFace(lower[i], lower[j], upper[i], lit(hue, .56f), beam, radial);
    stoneFace(upper[i], lower[j], upper[j], lit(hue, .81f), beam, radial);
    stoneFace(upper[i], upper[j], lip, hue, beam, normal);
  }
}
// Isolated outcrops become fans of finer fragments below the parent
// fracture. Keep larger blocks outside the line through every gate.
static void scree(int end) {
  material(ROCK);
  seed = 0xfa819bc1u + 539 * route;
  for (float s = 1.25f; s < end - 4; s += 1.1f + 4.1f * rnd()) {
    int side = rnd() < .72f ? mountainSide() : -mountainSide();
    float strike = .48f * sinf(s * .13f + side) + .4f * (rnd() - .5f);
    float r = .19f + .67f * rnd() * rnd();
    float offset = .18f + rnd() * .95f;
    int count = 3 + (int)(9 * rnd());
    for (int j = 0; j < count; j++) {
      float f = j / (float)count;
      float t = s + f * (1.1f + 2.7f * rnd());
      if (voidAt(route, t) || edge(route, t) < 1.67f)
        continue;
      float radius = r * (1 - .9f * f) * (.64f + .61f * rnd());
      float edgeX = edge(route, t);
      float x = side * (1.25f + radius + offset + .73f * f * (rnd() - .5f));
      if (fabsf(x) < 1.19f + radius)
        continue;
      P root;
      P tangent = lateral(bearing(t), 1);
      P normal = uphillNormal(t, incline(t));
      if (fabsf(x) > edgeX) {
        int row = 1 + (int)(2 * rnd());
        root = flank(t, side, row);
        P across = mul(t3_vec3_sub(flank(t, side, row + 1), flank(t, side, row - 1)), side);
        P alongRock = t3_vec3_sub(flank(t + .12f, side, row), flank(t - .12f, side, row));
        normal = unit(add(normal, unit(cross(across, alongRock))));
        tangent = unit(cross(alongRock, normal));
      } else {
        root = ground(t, x);
        P across = t3_vec3_sub(ground(t, x + .08f), ground(t, x - .08f));
        normal = unit(cross(across, t3_vec3_sub(ground(t + .12f, x), ground(t - .12f, x))));
        tangent = unit(across);
      }
      slab(root, normal, tangent, radius, strike + .37f * (rnd() - .5f));
    }
  }
}
