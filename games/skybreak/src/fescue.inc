// The cut grass is much denser than the tall stems. A patch holds
// one root frame and one colour per crown. The two views share those
// buffers and apply identical wind and individual leaf variation.
static t3_instanced_mesh *fescue[PATCHES];
#include "rosette.inc"
enum { FESCUE_ROOTS = 10560 };
static t3_instanced_mesh *turfShadow[PATCHES];
static t3_vec2 tuftAt[PATCHES][FESCUE_ROOTS];

static t3_instanced_mesh *newTurf(int slot) {
  P blade[ROSETTE], normal[ROSETTE];
  t3_vec4 data[ROSETTE];
  crownLeaves(blade, normal, data);
  t3_geometry *geo = t3_geometry_new();
  t3_attribute *pos = t3_attribute_new(T3_FLOAT32, blade, ROSETTE, 3);
  t3_attribute *up = t3_attribute_new(T3_FLOAT32, normal, ROSETTE, 3);
  t3_attribute *shoots = t3_attribute_new(T3_FLOAT32, data, ROSETTE, 4);
  t3_attribute *roots = t3_instanced_buffer_attribute_new(T3_FLOAT32, NULL, FESCUE_ROOTS, 4);
  t3_attribute *sweep = t3_instanced_buffer_attribute_new(T3_FLOAT32, NULL, FESCUE_ROOTS, 4);
  roots->usage = sweep->usage = T3_DYNAMIC_DRAW;
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, pos);
  t3_geometry_set_attribute(geo, T3_ATTR_NORMAL, up);
  t3_geometry_set_named_attribute(geo, "leaf", shoots);
  t3_geometry_set_named_attribute(geo, "plant", roots);
  t3_geometry_set_named_attribute(geo, "sweep", sweep);
  t3_instanced_mesh *mesh = t3_instanced_mesh_new(geo, blades[FESCUE], FESCUE_ROOTS);
  turfShadow[slot] = (t3_instanced_mesh *)registerCaster(&mesh->mesh, canopyMaterial[FESCUE]);
  turfShadow[slot]->mesh.base.frustum_culled = true;
  t3_object_add((t3_object *)world, mesh);
  t3_release(mesh);
  t3_release(geo);
  t3_release(pos);
  t3_release(up);
  t3_release(shoots);
  t3_release(roots);
  t3_release(sweep);
  return mesh;
}
static void shortGrass(int id, int slot) {
  if (route != CROWNLINE)
    return;
  unsigned saved = seed;
  if (!fescue[slot]) {
    seed = 0xf3748ae9u ^ (unsigned)slot * 0x650553b3u;
    fescue[slot] = newTurf(slot);
  }
  t3_instanced_mesh *patch = fescue[slot];
  t3_attribute *roots = t3_geometry_get_named_attribute(patch->mesh.geometry, "plant");
  t3_attribute *sweep = t3_geometry_get_named_attribute(patch->mesh.geometry, "sweep");
  t3_vec4 *lie = sweep->array;
  P centre = footing(.5f * METRES, 0).base;
  float radius2 = 0;
  t3_mat4 *frame = patch->instance_matrix->array;
  t3_vec4 *tint = roots->array;
  int count = 0;
  seed = 0x6e274bd3u ^ (unsigned)id * 0x1932b149u;
  int samples = openSlope ? FESCUE_ROOTS : 8310;
  for (int i = 0; i < samples; ++i) {
    float at = METRES * rnd(), s = id * METRES + at;
    if (washout(s))
      continue;
    int side = rnd() < .5f ? -1 : 1;
    float rim = shoulder(s, side), edge = margin(s, side);
    // Prefer the wheel margin but do not plant a line of identical
    // length along either edge of the furrow.
    float r = rnd(), gap = (rim - edge + .098f) * r * (.58f + .42f * r) - .098f;
    float x = (edge + gap) * side;
    bool meadow = openSlope && ridgeMeadow(s) > 0;
    if (meadow) {
      x = side * rim * r;
      gap = meadowGap(meadowTrail(s), x);
    } else if (side < 0) {
      float split = wornLine(s);
      if (split < -.26f)
        gap = fminf(gap, fabsf(x - split) - branchWidth(s));
    }
    float cushion = tuftField(1.31f * s + x, 2.418f * x - .47f * s);
    float wind = tuftField(.54f * s - .29f * x, .95f * x + .31f * cushion);
    float cut = tuftField(s * 6.23f + .31f * cushion, 4.6f * x + s * 1.78f);
    float wear = turnProgress(.57f + gap * 4.57f + cut * .57f + cushion * .34f);
    if (wear < .05f || rnd() > .79f + cushion * .58f + .271f * cut + .14f * wear)
      continue;
    Footing f = footing(at, x);
    if (atFord(s) && wetStone(s, f.base) > .23f)
      continue;
    P up = unit(add(f.normal, PT(0, .48f, 0)));
    P root = add(f.base, mul(f.normal, -.0057f));
    float exposed = cloudCover(f.base);
    float dry = turnProgress(.28f - .69f * wind + .27f * cut - .23f * cushion);
    float h = (.033f + .055f * rnd()) * (.92f + .38f * cushion + .35f * cut) * (.37f + .63f * wear);
    P fall = add(mul(f.across, .75f * wind + .23f * cushion), mul(f.uphill, .31f * cut - .41f));
    float blade = 1;
    if (meadow) {
      // Long grass bends over shorter, greener shoots. The crosswind
      // changes with exposure and sweeps across the side of the bank.
      float shelter = tuftField(.173f * s - .27f * x, .31f * x + .064f * s + .21f * wind);
      float soft = turnProgress(.68f + .6f * shelter + .23f * wind);
      float inside = turnProgress((gap + .16f) / .43f);
      h *= 1 + wear * inside * (.45f + .63f * soft);
      blade += inside * (.49f + .29f * soft + .31f * cut);
      fall = add(fall, mul(f.across, .43f * shelter - .17f * dry));
      dry *= 1 - .37f * soft;
    }
    Tint paint = blendSun((Tint){.117f, .202f, .027f}, (Tint){.296f, .273f, .047f}, dry);
    P tilt = unit(add(up, mul(fall, -.47f)));
    Tint young = leafLight(lit(paint, .66f + .47f * rnd() + .28f * cushion), tilt, exposed);
    // Orient the crown in the tangent frame. Each clump grows up
    // against gravity, leaning across the bank in the prevailing wind.
    float a = 6.2831853f * rnd(), cs = cosf(a), sn = sinf(a);
    float size = (.025f + .59f * h) * (1 + .21f * (blade - 1));
    P u = mul(add(mul(f.across, cs), mul(f.uphill, sn)), size);
    P v = mul(add(up, mul(fall, .64f)), h);
    P w = mul(add(mul(f.across, -sn), mul(f.uphill, cs)), size * (.72f + .55f * rnd()));
    frame[count] =
        (t3_mat4){{u.x, u.y, u.z, 0, v.x, v.y, v.z, 0, w.x, w.y, w.z, 0, root.x, root.y, root.z, 1}};
    P stroke = tyreStroke(f.normal, mul(f.uphill, -1));
    lie[count] = (t3_vec4){stroke.x, stroke.y, stroke.z, 0};
    tuftAt[slot][count] = (t3_vec2){s, x};
    P offset = difference(root, centre);
    radius2 = fmaxf(radius2, dot(offset, offset));
    tint[count++] = (t3_vec4){young.r, young.g, young.b, h};
  }
  patch->mesh.base.visible = count > 0;
  patch->count = count;
  if (count) {
    t3_attribute_add_update_range(patch->instance_matrix, 0, count);
    t3_attribute_add_update_range(roots, 0, count);
    t3_attribute_add_update_range(sweep, 0, count);
    sweep->version++;
    // Expand the measured root cloud for leaf size, wind and pressure.
    t3_sphere bounds = {centre, sqrtf(radius2) + 2};
    t3_instanced_mesh_set_bounding_sphere(patch, &bounds);
    t3_instanced_mesh_set_bounding_sphere(turfShadow[slot], &bounds);
    patch->instance_matrix->version++;
    roots->version++;
  }
  seed = saved;
}
