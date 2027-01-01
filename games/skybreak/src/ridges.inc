// Distances refer to course stations. Each shelf has its own climb,
// ridge and runoff. The underlying grade and all endpoints are fixed.
typedef struct {
  float start, lip, end, rise;
} Knoll;
static const Knoll shelves[] = {
    {114.5f, 118.5f, 128.5f, 2.70f},    {139.0f, 143.5f, 153.0f, 2.00f},
    {173.5f, 179.0f, 183.5f, 2.40f},    {224.5f, 229.0f, 237.5f, 3.95f},
    {257.0f, 262.5f, 275.5f, 4.10f},    {296.0f, 300.5f, 311.0f, 3.20f},
    {353.0f, 358.5f, 371.5f, 4.60f},    {389.0f, 393.5f, 402.5f, 2.80f},
    {444.5f, 449.0f, 453.5f, 2.95f},    {459.5f, 464.0f, 475.0f, 2.95f},
    {516.5f, 525.0f, 530.0f, 3.20f},    {589.0f, 593.0f, 601.5f, 3.25f},
    {627.5f, 635.5f, 639.5f, 2.35f},    {640.5f, 644.5f, 649.0f, 3.35f},
    {718.0f, 724.5f, 738.0f, 3.05f},    {752.0f, 760.0f, 765.5f, 2.70f},
    {838.0f, 842.0f, 855.0f, 3.25f},    {882.0f, 886.0f, 897.0f, 2.95f},
    {940.0f, 944.5f, 951.5f, 2.60f},    {971.0f, 975.5f, 980.5f, 2.90f},
    {1043.0f, 1047.0f, 1060.0f, 2.30f}, {1131.0f, 1135.5f, 1146.5f, 3.00f},
    {1156.5f, 1163.0f, 1167.5f, 2.15f}, {1200.0f, 1206.5f, 1220.0f, 4.70f},
    {1256.0f, 1260.5f, 1272.5f, 3.05f}, {1314.0f, 1320.5f, 1326.0f, 3.15f},
    {1387.0f, 1391.5f, 1395.5f, 2.00f},
};
static float crownShelves(float s) {
  int lo = 0, hi = sizeof shelves / sizeof shelves[0];
  while (lo < hi) {
    int i = (lo + hi) / 2;
    const Knoll *k = &shelves[i];
    if (s <= k->start)
      hi = i;
    else if (s >= k->end)
      lo = i + 1;
    else
      return k->rise * spurTurn(s, k->lip, s < k->lip ? k->lip - k->start : k->end - k->lip);
  }
  return 0;
}
