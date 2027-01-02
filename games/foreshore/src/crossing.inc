// The road remains one continuous, cambered surface. In the gap only
// the steelwork supports the seal. The cliffs start on the exact last
// terrain row, including the chiselled top edge outside the parapets.
enum {
  UPHILL = -596,
  DOWNHILL = -444,
  PANELS = 24,
  WING = 12,
  CLIFF_SECTIONS = COLS * 2 + WING - 1,
  LAYERS = 58
};
#include "narrows.inc"
static P gorgeLip(int s, int j) {
  if (j < COLS)
    return bankVertex(s, -1, COLS - 1 - j);
  if (j >= COLS + WING - 1)
    return bankVertex(s, 1, j - COLS - WING + 1);
  return at(s, -4.3f + (j - COLS + 1) * 8.6f / WING, 0);
}
static void coastWall(int station, int side) {
  static P stone[LAYERS + 1][CLIFF_SECTIONS];
  for (int j = 0; j < CLIFF_SECTIONS; j++) {
    P p = gorgeLip(station, j);
    p.y = fmaxf(-138, p.y);
    float width = p.x - road(station);
    float mass = terrain(width * .043f, station * .167f);
    float split = terrain(width * .131f, station * .444f);
    float nose = 3.24f * terrain(width * .367f, station * .31f);
    for (int i = 0; i <= LAYERS; i++) {
      float t = i / (float)LAYERS;
      float y = p.y - (p.y + 140) * powf(t, 1.38f);
      float drop = p.y - y;
      float vein = width * .153f + y * .038f + 1.219f * mass;
      float seam = terrain(vein, y * .137f);
      float wrinkle = terrain(width * .441f, y * .327f) * .525f;
      float talus = ease((drop - 5) / 77);
      float jut = drop * .144f + talus * (9.72f * mass + 5.13f * split + nose - .72f * seam);
      float shelf = ease(drop / 5.1f) * (3.6f + 1.2f * mass + .87f * split) +
                    ease(drop / 2.4f) * (1.64f * seam + wrinkle);
      stone[i][j] = PT(p.x + talus * (1.7f * seam + wrinkle), y, p.z - side * (jut + shelf));
    }
  }
  material(GRASS);
  static const int tri[][2] = {{0, 0}, {0, 1}, {1, 0}, {0, 1}, {1, 1}, {1, 0}};
  for (int i = 0; i < LAYERS; ++i)
    for (int j = 0; j + 1 < CLIFF_SECTIONS; ++j) {
      if (stone[i][j].y <= -138 && stone[i][j + 1].y <= -138)
        continue;
      for (int k = 0; k < 6; k++) {
        int row = i + tri[k][0], column = j + tri[k][1];
        P a = stone[row][column];
        P across = t3_vec3_sub(stone[row][column + (column + 1 < CLIFF_SECTIONS)],
                               stone[row][column - (column > 0)]);
        P down = t3_vec3_sub(stone[row + (row < LAYERS)][column], stone[row - (row > 0)][column]);
        P norm = mul(unit(cross(across, down)), side);
        float wet = ease((a.y + 138) / 9);
        vertex(a, (Tint){norm.x, norm.y, norm.z}, 210 + row * .32f, .68f + .279f * wet);
      }
    }
  flush();
}
static void girder(P a, P b, P front, float w, float depth, unsigned col) {
  P axis = unit(t3_vec3_sub(b, a)), u = unit(cross(axis, front)), v = unit(cross(u, axis));
  Tint paint = t3_color_hex(col);
  P base[4], cap[4];
  for (int i = 0; i < 4; i++) {
    P edge = add(mul(u, (i == 0 || i == 3) ? -w : w), mul(v, i < 2 ? -depth : depth));
    base[i] = add(a, edge);
    cap[i] = add(b, edge);
  }
  for (int i = 0; i < 4; i++) {
    int j = (i + 1) % 4;
    panel(base[i], base[j], cap[j], cap[i], paint);
  }
  panel(base[0], base[1], base[2], base[3], paint);
  panel(cap[3], cap[2], cap[1], cap[0], paint);
}
static P trussAt(float s, float x, float y) { return PT(road(s) + x, grade(s) + y, -s); }
static P saddle(float s, int side) {
  float t = (s - UPHILL) / (DOWNHILL - UPHILL);
  // A uniformly loaded deck gives the main cable a parabolic profile.
  return trussAt(s, side * (5.36f - .71f * 4 * t * (1 - t)), 24.1f - 19.78f * 4 * t * (1 - t));
}
static void tower(float s, int approach) {
  const unsigned teal = 0x285058, lip = 0x598383, oxide = 0x9f4934;
  P face = PT(0, 0, 1);
  for (int side = -1; side <= 1; side += 2) {
    float x = 5.36f * side;
    P foot = trussAt(s, x, -.36f), head = trussAt(s, x, 24.64f);
    P pad = trussAt(s, x, -6.77f);
    coating = FOOTING;
    girder(pad, foot, face, .923f, 1.23f, 0x8d8577);
    girder(trussAt(s, x, -1.04f), trussAt(s, x, .55f), face, .782f, 1.112f, 0x9d978a);
    coating = POST;
    girder(foot, head, face, .433f, .702f, teal);
    for (int flange = -1; flange <= 1; flange += 2) {
      P a = add(foot, PT(0, 0, flange * .72f)), b = add(head, PT(0, 0, flange * .72f));
      girder(a, b, face, .541f, .046f, lip);
      girder(add(a, PT(side * .35f, 0, flange * .053f)), add(b, PT(side * .35f, 0, flange * .053f)), face,
             .04f, .088f, teal);
      for (int plate = 0; plate < 5; plate++) {
        float h = plate == 0 ? 1.04f : plate == 1 ? 4.71f : plate == 2 ? 10.33f : plate == 3 ? 17.4f : 23.29f;
        P mid = add(a, PT(0, h, flange * .065f));
        girder(add(mid, PT(0, -.242f, 0)), add(mid, PT(0, .242f, 0)), face, .548f, .034f, 0x365755);
        coating = CAP_SCREW;
        for (int i = -1; i <= 1; i += 2)
          for (int j = -1; j <= 1; j += 2) {
            P bolt = add(mid, PT(i * .319f, .136f * j, flange * .03f));
            rod(bolt, add(bolt, PT(0, 0, flange * .047f)), .041f, .036f, 0x81908a, 6);
          }
        coating = POST;
      }
    }
    girder(trussAt(s, x, 23.71f), trussAt(s, x, 24.33f), face, .768f, .94f, 0x354846);
    rod(trussAt(s, x, 24.11f), trussAt(s, x, 25.764f), .04f, .03f, 0x34333a, 7);
    coating = REFLECTOR;
    rod(trussAt(s, x, 25.554f), trussAt(s, x, 25.774f), .117f, .069f, 0xff4a21, 9);
    coating = POST;
    // A pair of stays meet a concrete anchorage in the approach cut.
    float at = s + approach * 21;
    P anchor = trussAt(at, side * 5.3f, .963f);
    P cable = unit(t3_vec3_sub(saddle(s, side), anchor));
    coating = FOOTING;
    girder(add(anchor, PT(0, -4.76f, 0)), add(anchor, PT(0, -.317f, 0)), face, .803f, 1.247f, 0x7f776d);
    girder(add(anchor, PT(0, -.32f, 0)), anchor, face, .748f, 1.093f, 0xa19689);
    coating = POST;
    girder(anchor, add(anchor, PT(0, .077f, 0)), face, .57f, .826f, 0x36514f);
    for (int u = -1; u <= 1; u += 2)
      for (int v = -1; v <= 1; v += 2) {
        P plate = add(anchor, PT(u * .445f, .077f, v * .658f));
        coating = CAP_SCREW;
        rod(plate, add(plate, PT(0, .096f, 0)), .069f, .064f, 0x99968c, 6);
      }
    P end = saddle(s, side);
    rod(anchor, end, .137f, .149f, 0x293132, 12);
    coating = POST;
    rod(add(anchor, mul(cable, -.38f)), add(anchor, mul(cable, 1.46f)), .332f, .19f, oxide, 18);
    for (int ring = 0; ring < 3; ring++) {
      float along = ring == 0 ? .386f : ring == 1 ? 1.189f : 1.414f;
      float outer = ring == 0 ? .348f : .246f;
      coating = CAP_SCREW;
      rod(add(anchor, mul(cable, along)), add(anchor, mul(cable, along + .087f)), outer, outer * .984f,
          0x737d77, 16);
    }
    coating = POST;
    girder(trussAt(s, x, 6.1f), trussAt(s, side * 2.272f, 9.99f), face, .19f, .331f, lip);
    girder(trussAt(s, x, 12.201f), trussAt(s, side * .235f, 18.78f), face, .141f, .284f, lip);
    girder(trussAt(s, x, 18.643f), trussAt(s, side * .093f, 10.03f), face, .184f, .191f, teal);
  }
  for (int j = 0; j < 3; j++) {
    float h = j == 0 ? 10.02f : j == 1 ? 18.722f : 23.13f;
    girder(trussAt(s, -5.39f, h), trussAt(s, 5.39f, h), face, .385f, .492f, teal);
    for (int k = -1; k <= 1; k += 2)
      girder(trussAt(s, -5.39f, h + k * .39f), trussAt(s, 5.39f, h + k * .39f), face, .039f, .583f, lip);
    for (int q = -5; q <= 5; q++)
      girder(trussAt(s, q, h - .394f), trussAt(s, q, h + .394f), face, .029f, .559f, 0x477471);
  }
  for (int k = 0; k < 8; k++)
    girder(trussAt(s, (k - 4) * 1.31f, 18.84f), trussAt(s, (k - 3) * 1.31f, 22.87f), face, .074f, .147f,
           0x407471);
}
static void hangers(int side) {
  const int n = PANELS * 4;
  P last = saddle(UPHILL, side);
  for (int i = 1; i <= n; i++) {
    float s = UPHILL + i * (DOWNHILL - UPHILL) / (float)n;
    P end = saddle(s, side);
    coating = CAP_SCREW;
    rod(last, end, .108f, .108f, 0x354142, 10);
    last = end;
    if (i % 4 || i == n)
      continue;
    float seat = side * 4.67f;
    P shoe = trussAt(s, seat, -.515f);
    for (int k = -1; k <= 1; k += 2) {
      P delta = PT(0, 0, k * .128f);
      rod(add(end, delta), add(shoe, delta), .026f, .029f, 0x495558, 8);
    }
    P along = PT(.072f, 0, -.239f);
    rod(t3_vec3_sub(end, along), add(end, along), .155f, .155f, 0x865239, 9);
    girder(add(shoe, PT(0, -.34f, 0)), add(shoe, PT(0, .381f, 0)), PT(1, 0, 0), .221f, .158f, 0x336166);
    rod(add(shoe, PT(-.22f, 0, 0)), add(shoe, PT(.22f, 0, 0)), .086f, .074f, 0x959587, 8);
  }
}
static void deckEdge(int side) {
  P face = PT(side, 0, 0);
  for (int section = NEAR_BANK; section < FAR_BANK; section += 4) {
    float s = section, x = side * 4.269f;
    coating = POST;
    P bottom = trussAt(s, x, -1.824f), other = trussAt(s + 4, x, -1.824f);
    girder(bottom, other, face, .144f, .269f, 0x21484e);
    girder(trussAt(s, x, -.497f), trussAt(s + 4, x, -.497f), face, .423f, .267f, 0x57665e);
    girder(bottom, trussAt(s + 2, x, -.742f), face, .112f, .104f, 0x365c5b);
    girder(other, trussAt(s + 2, x, -.742f), face, .112f, .104f, 0x478384);
    girder(trussAt(s, x, .016f), trussAt(s + 4, x, .016f), face, .119f, .164f, 0x9c9385);
    girder(trussAt(s, x, .678f), trussAt(s + 4, x, .678f), face, .066f, .061f, 0x4a706f);
    girder(trussAt(s, x, 1.022f), trussAt(s + 4, x, 1.022f), face, .046f, .07f, 0xbba97e);
    for (int j = 0; j < 2; j++) {
      float at = s + 2 * j;
      P a = trussAt(at, x, .061f), b = trussAt(at, x, 1.057f);
      girder(a, b, face, .065f, .071f, 0x385f61);
      P clamp = trussAt(at, x, .15f);
      girder(add(clamp, PT(0, -.029f, 0)), add(clamp, PT(0, .029f, 0)), face, .131f, .122f, 0x424849);
      for (int wire = 0; wire < 2; wire++) {
        float y = .297f + .179f * wire;
        rod(trussAt(at, x, y), trussAt(at + 2, x, y), .011f, .011f, 0x676768, 5);
      }
    }
    if (side < 0)
      girder(trussAt(s, -4.41f, -.718f), trussAt(s, 4.41f, -.718f), PT(0, 0, 1), .349f, .121f, 0x213b41);
  }
}
#include "windsocks.inc"
static void openPass(void) {
  unsigned previous = seed;
  seed = 0x9c90d16bu;
  courseSections(0, GULL);
  parent = passGate = mount((t3_object *)world, 0, 0, 0);
  material(PLAIN);
  finishLine(PASS_FINISH);
  flush();
  parent = spanGroup = mount((t3_object *)world, 0, 0, 0);
  coastWall(NEAR_BANK, 1);
  coastWall(FAR_BANK, -1);
  fjord();
  material(ZINC);
  tower(UPHILL, -1);
  tower(DOWNHILL, 1);
  for (int side = -1; side <= 1; side += 2) {
    hangers(side);
    deckEdge(side);
  }
  makeWindsocks();
  flush();
  coating = 0;
  seed = previous;
  builtFrom = 0;
}
