// Soft normals on a stack of elliptical cross sections keep faces and
// wool from looking faceted through the longest lens. Share the rings
// between panels. Use the same local axes along an entire sleeve.
enum { SEAMS = 65535 };
static uint16_t stitches[6 * SEAMS];
static int sewn;
static t3_mesh *finishSewing(void) {
  t3_mesh *m = (t3_mesh *)batchMesh(stitches, sewn);
  sewn = 0;
  return m;
}
typedef struct {
  P at;
  float a, b, light;
} Hoop;
static void tailor(P x, P z, int sides, unsigned colour, const Hoop *r, int count) {
  if (n + count * sides > SEAMS)
    CW_FATAL("Skybreak hiker mesh exceeded index range");
  P y = unit(cross(x, z));
  if (dot(y, t3_vec3_sub(r[count - 1].at, r[0].at)) < 0)
    y = mul(y, -1);
  float scale = sqrtf(dot(x, x));
  Tint wool = t3_color_hex(colour);
  float sun = cloudCover(r[count / 2].at);
  for (int j = 0; j < count; j++) {
    const Hoop *h = r + j, *lower = j ? h - 1 : h, *upper = j + 1 < count ? h + 1 : h;
    float dz = fmaxf(.003f, dot(t3_vec3_sub(upper->at, lower->at), y));
    float slope = .5f * scale * (lower->a - upper->a + lower->b - upper->b) / dz;
    int base = n;
    for (int i = 0; i < sides; i++) {
      float t = 6.2831853f * i / sides, a = cosf(t), b = sinf(t);
      P point = add(add(h->at, mul(x, a * h->a)), mul(z, b * h->b));
      P radial = add(mul(x, a * (h->b + .006f)), mul(z, b * (h->a + .006f)));
      P normal = unit(add(unit(radial), mul(y, slope)));
      Tint shade = daylight(wool, normal, sun);
      // Wrap the skylight into the shadows and darken the folds where
      // a cuff, collar, strap or sole rests against the next panel.
      Tint soft = lit(wool, .078f + .045f * normal.y);
      vertex(point, lit((Tint){shade.r + soft.r, shade.g + soft.g, shade.b + soft.b}, h->light), 0, 0);
      if (j) {
        int a = base + i, b = base + (i + 1) % sides;
        stitches[sewn++] = a - sides;
        stitches[sewn++] = b - sides;
        stitches[sewn++] = a;
        stitches[sewn++] = a;
        stitches[sewn++] = b - sides;
        stitches[sewn++] = b;
      }
    }
  }
}
#define SEW(x, z, k, paint, ...)                                                                             \
  do {                                                                                                       \
    const Hoop hoops_[] = {__VA_ARGS__};                                                                     \
    tailor((x), (z), (k), (paint), hoops_, (int)(sizeof hoops_ / sizeof *hoops_));                           \
  } while (0)
static P sewAxis(P axis, P hint, float scale) {
  if (fabsf(dot(axis, hint)) > .97f * sqrtf(dot(hint, hint)))
    hint = fabsf(axis.z) < .92f ? PT(0, 0, 1) : PT(0, 1, 0);
  return mul(unit(cross(hint, axis)), scale);
}
static P betweenPoints(P a, P b, float t) { return add(a, mul(t3_vec3_sub(b, a), t)); }
