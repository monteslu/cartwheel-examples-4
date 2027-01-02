// The stored joints use signed differences first over time, then
// between neighbouring vertices. Contiguous byte planes group similar
// values for the cartridge's ZIP compressor. Integrate once at load.
enum { HAND_STEPS = 12, HAND_PIECES = 5 };
static unsigned handDelta(unsigned q) { return (q >> 1) ^ (0u - (q & 1)); }
static void handFrames(uint8_t *output, const uint8_t *packed, unsigned count, unsigned stride) {
  for (int i = 0; i <= HAND_STEPS; ++i) {
    int16_t *p = (int16_t *)(output + i * stride);
    int8_t *n = (int8_t *)(p + 3 * count);
    const int16_t *last = i ? (const int16_t *)(output + (i - 1) * stride) : NULL;
    const int8_t *normal = i ? (const int8_t *)(last + 3 * count) : NULL;
    for (unsigned axis = 0; axis < 3; ++axis) {
      const uint8_t *channel = packed + i * stride + axis * count;
      unsigned motion = 0, turn = 0;
      for (unsigned v = 0; v < count; v++) {
        unsigned k = 3 * v + axis;
        motion += handDelta(channel[v] | ((unsigned)channel[3 * count + v] << 8));
        turn += handDelta(channel[6 * count + v]);
        p[k] = (int16_t)(motion + (last ? last[k] : 0));
        n[k] = (int8_t)(turn + (normal ? normal[k] : 0));
      }
    }
    memset(output + i * stride + 9 * count, 0, stride - 9 * count);
  }
}
