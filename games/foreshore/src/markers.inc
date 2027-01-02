// A numbered chevron sits on the outside of each bend, on a weighted
// foot just beyond the white line. The two much lower blue cones
// bracket the release window. Keep these out of the ordinary races.
static t3_object *judges[CORNERS][3];
static void rubberShoe(void) {
  rod(PT(0, -.008f, 0), PT(0, .024f, 0), .151f, .148f, 0x16141c, 8);
  rod(PT(0, .024f, 0), PT(0, .037f, 0), .148f, .123f, 0x3a3840, 8);
  for (int i = 0; i < 4; i++) {
    float angle = .57f + 1.570796f * i;
    float x = .104f * cosf(angle), z = .104f * sinf(angle);
    rod(PT(x, .036f, z), PT(x, .042f, z), .013f, .011f, 0x898988, 6);
  }
}
static void apexBoard(int i) {
  int turn = corners[i].side;
  rod(PT(0, .036f, 0), PT(0, .105f, 0), .088f, .039f, 0x4b4551, 12);
  rod(PT(0, .105f, 0), PT(0, 1.26f, 0), .032f, .025f, 0xb9b8ad, 12);
  rod(PT(0, .254f, 0), PT(0, .359f, 0), .033f, .033f, 0xff5006, 12);
  rod(PT(0, .366f, 0), PT(0, .422f, 0), .033f, .032f, 0xffead9, 12);
  block(0, 1.102f, .022f, .14f, .143f, .033f, 0xff5504);
  block(0, 1.105f, .056f, .122f, .116f, .007f, 0x1c1b25);
  digit((i + 1) / 10, -.055f);
  digit((i + 1) % 10, .055f);
  block(0, .741f, .017f, .226f, .211f, .026f, 0x302a2c);
  block(0, .741f, .043f, .219f, .204f, .004f, 0xff5603);
  for (int k = -1; k <= 1; k += 2) {
    P far = PT(-turn * .077f, k * .198f, 0);
    P tip = PT(turn * .01f, .741f, .048f);
    P base = PT(turn * .127f, .741f, .048f);
    panel(tip, base, add(base, far), add(tip, far), t3_color_hex(0x231d27));
    for (int j = -1; j <= 1; j += 2)
      rod(PT(j * .193f, .741f + k * .172f, .047f), PT(j * .193f, .741f + k * .172f, .053f), .008f, .008f,
          0xdad6b9, 6);
  }
}
static void releaseCone(float size) {
  const float y[] = {.038f, .071f, .157f, .212f, .267f, .311f, .384f, .402f};
  for (int k = 0; k < 7; k++) {
    float a = y[k], b = y[k + 1];
    unsigned colour = k == 2 || k == 4 ? 0xfff8dc : k == 0 ? 0x184e71 : 0x15d4eb;
    rod(PT(0, a * size, 0), PT(0, b * size, 0), .105f - .198f * a, .105f - .198f * b, colour, 16);
  }
  rod(PT(0, y[7] * size, 0), PT(0, y[7] * size + .005f, 0), .018f, .018f, 0x163d50, 14);
}
static void markSlides(const Race *r) {
  for (int i = 0; i < CORNERS; i++) {
    const Corner *z = &corners[i];
    float near = z->start - r->s;
    bool show = r->mode == SLIDE_JAM && near > -211 && near < 191;
    for (int j = 0; j < 3; j++) {
      if (!judges[i][j] && show) {
        float side = -z->side;
        float t = j == 0 ? z->start : j == 1 ? z->blue : z->end;
        parent = judges[i][j] = mount((t3_object *)world, 0, 0, 0);
        place(parent, t, side * 4.156f, -side * .207f + .057f * sinf(i * 5.14f + j));
        material(PLAIN);
        rubberShoe();
        if (j == 0)
          apexBoard(i);
        else
          releaseCone(.942f + .087f * sinf(i * 1.821f + j));
        flush();
      }
      if (judges[i][j])
        judges[i][j]->visible = show;
    }
  }
}
