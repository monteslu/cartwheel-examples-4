// A washout cuts through turf, scree and rock. Keep the corners of both
// lips where the tyres last touched, and the outside edge exactly on
// the two flanks. Only the exposed stone inside the cut can move.
static P cutPoint(float s, int col) {
  int side = col < 0 ? -1 : 1, k = abs(col), last = 4 + cuts(side);
  if (k > last)
    return flank(s, side, k - last);
  float width = margin(s, side);
  float x = k <= 4 ? col * width * .25f : shoulderX(s, side, k - 4, width);
  return ground(s, x);
}
static Hillside rockLip(float s, float col, float t, P p) {
  int side = col < 0 ? -1 : 1;
  float k = fabsf(col), last = 4 + cuts(side);
  float w = turnProgress((last + 6 - k) / 6);
  float drop = 1 - t * t;
  // Bedding and flutes vary across the width of the scar. Remove
  // material down the face, leaving the covered rim on either side.
  float joint = .68f * tuftField(.82f * p.x, .78f * p.z) + .32f * tuftField(2.72f * p.x, 1.82f * p.z);
  float ledge = tuftField(.28f * p.x, .41f * p.z);
  float bare = drop * (1 + (.37f * ledge + .21f * joint) * (1 - drop));
  float fall = bare * bare * (.62f + .38f * bare);
  float depth = 20 * fall * w * (.88f + .12f * w) * (1 + .125f * joint + .21f * ledge);
  // Broken ledges run across the wall, while the edge rolls gently
  // over the lip. Limit the displacement in the direction of travel
  // to keep the upper rim from folding over itself on the inside bend.
  float lip = turnProgress(depth / .98f);
  float bed = tuftField(.89f * p.x + .53f * p.z, 1.58f * (p.y - depth));
  float seam = sinf(4.48f * (p.y - depth) + p.x * .91f + 2.26f * ledge);
  float offset = w * lip * (.102f * joint + .11f * bed + .036f * seam);
  p = add(p, along(bearing(s), offset));
  p.y -= depth;
  float soil = turnProgress((k - 3.5f) * .82f) * turnProgress((.93f - .19f * joint - depth) * 1.68f);
  if (k > last + 4)
    soil += (pasture(s, side) - soil) * turnProgress((k - last - 4) * .5f);
  float mineral = 1 + .15f * bed + .13f * joint + .13f * ledge + .055f * seam;
  float wear = mineral / (1 + .13f * depth);
  Tint stone = {1.48f, 1.38f, 1.32f};
  Tint turf = {.98f, 1.034f, .97f};
  Tint hue = lit(blendSun(stone, turf, soil), wear);
  // Dark earth directly under the root mat.
  return (Hillside){p, lit(hue, 1 - .3f * lip * turnProgress(2.1f - depth)), soil};
}
static void brokenLip(int gateNo, float half) {
  enum { ROWS = 128, WIDE = 92 };
  static Hillside row[ROWS + 1][WIDE + 1];
  int left = 2 * (10 + cuts(-1)), wide = left + 2 * (10 + cuts(1));
  for (int j = 0; j <= ROWS; j++) {
    float t = 2.f * j / ROWS - 1, s = gateNo + half * t;
    P a = cutPoint(s, -left / 2);
    row[j][0] = rockLip(s, -left * .5f, t, a);
    for (int i = 2; i <= wide; i += 2) {
      int col = (i - left) / 2;
      P b = cutPoint(s, col);
      row[j][i - 1] = rockLip(s, col - .5f, t, mul(add(a, b), .5f));
      row[j][i] = rockLip(s, col, t, b);
      a = b;
    }
  }
  for (int j = 0; j <= ROWS; j++) {
    float s = gateNo + half * (2.f * j / ROWS - 1);
    P up = uphillNormal(s, incline(s));
    int high = j - (j > 0), low = j + (j < ROWS);
    for (int i = 0; i <= wide; i++) {
      Hillside *h = &row[j][i];
      int l = i - (i > 0), r = i + (i < wide);
      P normal =
          bankNormal(row[j][l].p, row[j][r].p, row[high][i].p, row[low][i].p, up, .94f - .24f * h->cover);
      h->light = daylight(h->light, normal, cloudCover(h->p));
      if (i == 0 || i == wide) {
        int k = (int)floorf(s);
        Hillside *edge = shoulderSeam[i > 0] + k + LEAD_IN;
        h->light = blendSun(edge[0].light, edge[1].light, s - k);
        h->cover = edge[0].cover + (edge[1].cover - edge[0].cover) * (s - k);
      }
    }
  }
  for (int j = 0; j < ROWS; j++)
    for (int i = 0; i < wide; i++) {
      Hillside *a = &row[j][i], *b = &row[j + 1][i];
      bankVertex(a[0]);
      bankVertex(a[1]);
      bankVertex(b[0]);
      bankVertex(b[0]);
      bankVertex(a[1]);
      bankVertex(b[1]);
    }
}
