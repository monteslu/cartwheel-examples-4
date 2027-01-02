// Each tuft starts with one ribbon that can carry a flower or a seed head.
// The rest are shorter ribbons and straight, single-triangle shoots.
enum Blossom { NONE_OPEN, DAISY, BUTTERCUP, GENTIAN };
typedef struct {
  int first;
  float s, x, h;
  P normal, down;
  float pressure, stalk;
  uint8_t headVertices, longLeaves, shoots, blossom;
} GrassStem;

// Move every copy of a shared point together. The flowering stem is often
// three times taller than its neighbours, so flatten it from its own height.
// Calculate from the unladen position at this tick. Integrating offsets
// into world-space floats would leave a different crease in each replay.
static int bendTuft(GrassStem *stem, P *v, const P *rest, float stroke) {
  stem->pressure = stroke;
  P move = mul(add(mul(stem->down, .78f), mul(stem->normal, -.86f)), stroke * stem->h);
  P stalk = stem->headVertices
                ? mul(add(mul(stem->down, .89f), mul(stem->normal, -.94f)), stroke * stem->stalk)
                : move;
  P *p = v + stem->first;
  const P *q = rest + stem->first;
  for (int j = 0; j < stem->longLeaves; j++, p += 9, q += 9) {
    P tip = j ? move : stalk;
    P mid = mul(tip, !j && stem->headVertices ? .61f : .42f);
    p[2] = add(q[2], mid);
    p[3] = p[7] = p[2];
    p[5] = add(q[5], mid);
    p[6] = p[5];
    p[8] = add(q[8], tip);
  }
  for (int j = 0; j < stem->shoots; j++, p += 3, q += 3)
    p[2] = add(q[2], move);
  for (int j = 0; j < stem->headVertices; ++j)
    p[j] = add(q[j], stalk);
  return (int)(p - v) + stem->headVertices;
}

// A crossing, not an arbitrary sample of the terrain colour, sheds petals.
// Use the deepest contact when several stems touch the same wheel in a tick.
typedef struct {
  float force, height;
  enum Blossom kind;
} Petals;
static void clipFlower(Petals *clip, const GrassStem *stem, float miss, float weight) {
  float pressure = turnProgress(1 - miss / .118f) * weight;
  if (stem->blossom && pressure > .245f && pressure > clip->force)
    *clip = (Petals){pressure, stem->stalk, (enum Blossom)stem->blossom};
}
