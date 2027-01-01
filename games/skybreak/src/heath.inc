// Freeze-thaw debris accumulates below exposed beds, leaving bare
// patches and narrow runs of angular chips. Don't plant the run on
// an existing track. The ledges here are outside the playable bank.
static void heathStone(int end) {
  unsigned keep = seed;
  material(ROCK);
  for (int side = -1; side <= 1; side += 2) {
    seed = side > 0 ? 0x5ba47df9 : 0x6d231c43;
    for (float s = 1; s < end - 10; s += .48f + 1.51f * rnd()) {
      float width = crownWidth(s, side) - 4;
      if (width < 12)
        continue;
      float q = rnd();
      float d = side * (11 + (width - 11) * q * (.27f + .73f * q));
      P top = parkPoint(s, d);
      P run = unit(t3_vec3_sub(parkPoint(s + .31f, d), top));
      P edge = unit(t3_vec3_sub(parkPoint(s, d + .33f), top));
      P normal = unit(cross(edge, run));
      float split = tuftField(.076f * top.x + .028f * top.z, .082f * top.y + .064f * top.z);
      float area = tuftField(.019f * top.x - .017f * top.z, .024f * top.z);
      float score = .82f * split + .66f * area + (1 - normal.y) * 1.36f;
      if (score < .59f || normal.y < .32f || onPath(s, d))
        continue;
      float erosion = turnProgress((score - .38f) * 1.44f);
      float radius = (.32f + 1.56f * rnd() * rnd()) * (.67f + erosion);
      float strike = .28f + area * .37f + split * .33f;
      float span = radius * (1.61f + 3.58f * rnd());
      float downslope = atan2f(run.y, edge.y) + .54f * (rnd() - .5f);
      int blocks = 3 + (int)(13 * erosion * rnd());
      parkMark(s, d, span * .83f, 2, .82f);
      for (int j = 0; j < blocks; j++) {
        float fall = j ? (.081f + .92f * rnd()) : 0;
        float fan = downslope + (.41f + .998f * fall) * (rnd() - .5f);
        float x = d - span * fall * cosf(fan);
        float y = s - .52f * span * fall * sinf(fan);
        float r = radius * (1 - .87f * fall) * (j ? .19f + .67f * rnd() : 1);
        if (fabsf(x) < 9.7f || fabsf(x) > crownWidth(y, side) - 1.5f || onPath(y, x))
          continue;
        P p = parkPoint(y, x);
        P tangent = unit(t3_vec3_sub(parkPoint(y, x + .15f), p));
        P nrm = unit(cross(tangent, t3_vec3_sub(parkPoint(y + .12f, x), p)));
        if (nrm.y < .21f)
          continue;
        // Sink the top of each large slab a little way into the turf.
        // Use the same coordinates in the colour and contact atlas.
        float root = r * (.088f + .183f * rnd());
        slab(add(p, mul(nrm, -root)), nrm, tangent, r, strike + .52f * (rnd() - .5f));
        parkShade(y, x, .51f * r, r * 1.53f + .26f);
        parkMark(y, x, r * 2.17f + .63f, 2, .95f);
      }
    }
  }
  seed = keep;
}
