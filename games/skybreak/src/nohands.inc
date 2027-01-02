// A glove, its brake finger, the hem of the sleeve and the elbow guard
// follow the same solved arm. Pose offsets let the legs keep spinning.
// Cockpit and bar meshes have no pedal cycle, so use absolute positions.
#include "handframes.inc"
typedef struct {
  const uint16_t *indices;
  const uint8_t *poses;
  unsigned count, stride;
  t3_attribute *points, *normals;
  bool absolute;
} HandPiece;
static HandPiece reachKit[HAND_PIECES];
static uint8_t *gloveFrames;
static float previousReach;

static void loadGloves(void) {
  cw_res resource = cw_res_load("nohands.bin", CW_RES_BINARY);
  const cw_blob *blob = cw_res_blob(resource);
  if (!blob || blob->len < 8 || memcmp(blob->data, "GRP1", 4) ||
      ((const uint32_t *)blob->data)[1] != HAND_STEPS)
    CW_FATAL("Missing Skybreak glove poses");
  gloveFrames = cw_alloc(blob->len, CW_MEM_GAME);
  if (!gloveFrames)
    CW_FATAL("Cannot allocate Skybreak arm animation");
  size_t offset = 8;
  for (int j = 0; j < HAND_PIECES; ++j) {
    HandPiece *h = &reachKit[j];
    if (blob->len - offset < 4)
      CW_FATAL("Incomplete Skybreak glove binding");
    h->count = *(const uint32_t *)(blob->data + offset);
    offset += 4;
    if (!h->count || h->count > 65535)
      CW_FATAL("Invalid Skybreak glove size");
    unsigned bytes = (2 * h->count + 3) & ~3u;
    h->stride = (9 * h->count + 3) & ~3u;
    if (bytes + (HAND_STEPS + 1) * h->stride > blob->len - offset)
      CW_FATAL("Short Skybreak arm animation");
    memcpy(gloveFrames + offset, blob->data + offset, bytes);
    h->indices = (const uint16_t *)(gloveFrames + offset);
    offset += bytes;
    handFrames(gloveFrames + offset, blob->data + offset, h->count, h->stride);
    h->poses = gloveFrames + offset;
    offset += (HAND_STEPS + 1) * h->stride;
  }
  if (offset != blob->len)
    CW_FATAL("Unexpected Skybreak arm data");
  cw_res_release(resource);
}
// The cockpit survives a change of course. Bind the new rider's meshes
// to the same decoded animation data and restore the grip at time zero.
static void bindGloves(void) {
  static const int pieces[HAND_PIECES] = {0, 1, 14, 3, -1};
  for (int j = 0; j < HAND_PIECES; ++j) {
    int part = pieces[j];
    t3_geometry *geo = part < 0 ? controlsGeometry : rigs[1].parts[part].mesh->geometry;
    HandPiece *h = &reachKit[j];
    h->absolute = part == 3 || part < 0;
    h->points = h->absolute ? geo->attributes[T3_ATTR_POSITION]
                            : t3_geometry_get_named_attribute(geo, "handDelta");
    h->normals = t3_geometry_get_named_attribute(geo, h->absolute ? "facet" : "handNormal");
    if (!h->points || !h->normals || h->points->count != h->normals->count ||
        h->count > (unsigned)h->points->count)
      CW_FATAL("Invalid Skybreak glove binding");
    for (unsigned k = 0; k < h->count; ++k)
      if (h->indices[k] >= h->points->count || (k && h->indices[k - 1] >= h->indices[k]))
        CW_FATAL("Invalid Skybreak glove vertex");
  }
  previousReach = -1;
}
static void animateGloves(float reach) {
  if (previousReach == reach)
    return;
  previousReach = reach;
  float at = fmaxf(0, fminf(HAND_STEPS, HAND_STEPS * reach));
  int key = at >= HAND_STEPS ? HAND_STEPS - 1 : (int)at;
  float t = at - key;
  for (int j = 0; j < HAND_PIECES; j++) {
    HandPiece *h = &reachKit[j];
    const int16_t *p = (const int16_t *)(h->poses + key * h->stride);
    const int16_t *q = (const int16_t *)(h->poses + (key + 1) * h->stride);
    const int8_t *u = (const int8_t *)(p + h->count * 3);
    const int8_t *v = (const int8_t *)(q + h->count * 3);
    float *xyzOut = h->points->array;
    float *normalOut = h->normals->array;
    float unitNormal = h->absolute ? 1.f / 127 : 1.f / 63;
    for (unsigned i = 0; i < h->count; ++i) {
      int offset = h->indices[i] * 3;
      for (int axis = 0; axis < 3; ++axis) {
        int k = 3 * i + axis;
        xyzOut[offset + axis] = .0001f * (p[k] + t * (q[k] - p[k]));
        normalOut[offset + axis] = unitNormal * (u[k] + t * (v[k] - u[k]));
      }
    }
    unsigned first = h->indices[0], n = h->indices[h->count - 1] + 1 - first;
    t3_attribute_add_update_range(h->points, first, n);
    t3_attribute_add_update_range(h->normals, first, n);
    h->points->version++;
    h->normals->version++;
  }
}
