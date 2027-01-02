// A lateral shoot curves down under its own weight, then turns back up
// to the light. The needle fans turn across the stem instead of forming
// a flat wall. Keep their internal rib at the same point in both spans.
static P betweenTips(P a, P b, float f) { return add(a, mul(t3_vec3_sub(b, a), f)); }
static void needles(P base, P elbow, P end, P inward, P outward, float breadth, int type, float light,
                    float tint) {
  static const float inset = 1.5f / 2048;
  float u = (type % 4) * .25f, v = (type / 4) * .25f;
  float rib = type >= 3 && type <= 5 ? .332f : .5f;
  float cut[] = {u + inset, u + .139f, u + .25f - inset};
  float head = v + inset, tail = v + .25f - inset;
  P stem[] = {base, elbow, end};
  P span[] = {mul(inward, breadth * .519f), mul(betweenTips(inward, outward, .43f), breadth),
              mul(outward, breadth * (.41f + .26f * rnd()))};
  Tint shade[] = {{light * .276f, light * .114f, tint},
                  {light * .836f, light * .411f, tint},
                  {light * 1.262f, light * .733f, tint}};
  P top[3], foot[3];
  for (int i = 0; i < 3; i++) {
    top[i] = add(stem[i], mul(span[i], rib));
    foot[i] = add(stem[i], mul(span[i], rib - 1));
  }
  for (int i = 0; i < 2; i++) {
    vertex(top[i], shade[i], cut[i], head);
    vertex(foot[i], shade[i], cut[i], tail);
    vertex(foot[i + 1], shade[i + 1], cut[i + 1], tail);
    vertex(top[i], shade[i], cut[i], head);
    vertex(foot[i + 1], shade[i + 1], cut[i + 1], tail);
    vertex(top[i + 1], shade[i + 1], cut[i + 1], head);
  }
}

// A sun-facing spray, its darker undersides and the later hanging shoots
// have separate outlines. Low branches carry bare wood near the trunk.
static void leader(P start, P end, P transverse, float length, float spread, bool pine, float light,
                   float tint, bool near) {
  P stem = t3_vec3_sub(end, start);
  P normal = unit(cross(transverse, stem));
  if (normal.y < 0)
    normal = mul(normal, -1);
  P rise = PT(0, 1, 0);
  float bend = length * (pine ? .062f : .119f) * (.491f + 1.274f * rnd());
  P elbow = add(betweenTips(start, end, .437f + .122f * rnd()),
                add(mul(rise, -bend), mul(transverse, length * (rnd() - .5f) * .166f)));
  P fan = unit(add(transverse, mul(normal, (rnd() - .5f) * 1.16f)));
  P tip = unit(add(fan, mul(normal, 1.011f * rnd() - .769f)));
  int type = pine ? 6 + (int)(2 * rnd()) : (int)(3 * rnd());
  float width = spread * (.394f + .361f * rnd());
  needles(start, elbow, end, fan, tip, width, type, light, tint);
  P fold = unit(add(normal, mul(transverse, (rnd() - .5f) * 1.21f)));
  if (near || length > .586f) {
    P inside = add(elbow, mul(fold, .037f * length));
    P extension = add(end, add(mul(fold, .134f * length), mul(transverse, (rnd() - .5f) * .271f * length)));
    int under = pine && rnd() < .548f ? type : 3 + (int)(3 * rnd());
    if (length > .53f)
      needles(start, inside, extension, fold, unit(add(fold, mul(fan, 1.24f * rnd() - .44f))), width * .841f,
              under, light * .897f, tint);
    else
      bough(start, extension, fold, width * .763f, under, light * .807f, tint);
  }
  if (near && length > .823f)
    bole(start, elbow, fminf(.044f, length * .023f), length * .006f, 3, light * .483f);
  if (length < .348f)
    return;
  int forks = near ? 4 + (int)(3 * rnd()) : 2 + (int)(2 * rnd());
  if (length > .76f)
    forks += near ? 2 : 1;
  if (pine && near)
    forks++;
  int first = rnd() > .5f ? 1 : -1;
  for (int j = 0; j < forks; j++) {
    float s = (j % 2 ? -1 : 1) * first;
    float f = .17f + .677f * (j + .916f * rnd()) / forks;
    P orig = f < .51f ? betweenTips(start, elbow, f / .51f) : betweenTips(elbow, end, (f - .51f) / .49f);
    float angle = s * (.422f + 1.174f * rnd());
    float droop = (pine ? -.154f : -.589f) + .773f * rnd();
    P lateral = add(mul(stem, .414f * cosf(angle)), mul(transverse, length * .432f * sinf(angle)));
    float scale = (.62f + .623f * rnd()) * (1.14f - .44f * f);
    P destination = add(orig, mul(add(lateral, mul(normal, length * droop)), scale));
    P radial = unit(add(normal, mul(fan, 1.166f * (rnd() - .5f))));
    int slot = pine && rnd() < .482f ? 6 + (int)(2 * rnd()) : (int)(6 * rnd());
    float brightness = (.613f + .513f * rnd() + .327f * droop) * light;
    float size = length * (.164f + .226f * rnd()) * scale;
    float hue = tint * (.914f + .179f * rnd());
    if (near && length > .819f && scale > .884f) {
      P elbow = add(betweenTips(orig, destination, .58f), mul(normal, -.074f * length));
      P wrist = unit(add(radial, mul(fan, .713f * s)));
      needles(orig, elbow, destination, radial, wrist, size, slot, brightness, hue);
      P edge = add(elbow, mul(add(mul(transverse, s), mul(normal, -.727f)), size * .767f));
      bough(elbow, edge, wrist, size * .49f, (int)(3 * rnd()), brightness * .983f, hue);
    } else
      bough(orig, destination, radial, size, slot, brightness, hue);
  }
}
