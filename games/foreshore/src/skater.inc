// Each moving mesh and its caster share exactly the same positions.
// Normals and colours are separate, so a helmet turning into the sun
// catches that light on its shell, its visor and the edge of the glove.
enum { POSES = 13, PIVOTS = 13, SHELLS = 13, RIDERS = 1 + PACK_RIVALS };
enum { HEAD = 0, FRONT = 7, REAR, PALM_L, PALM_R, KNEE_L, KNEE_R };
typedef struct {
  uint32_t first, end, bone;
  t3_quat orientation[POSES];
} Shell;
typedef struct {
  P joint[PIVOTS];
  t3_quat turn[PIVOTS];
  t3_quat cuff[4][POSES], guard[2][POSES], shin[2];
} Pose;
typedef struct {
  P point, normal;
  int from, to;
} Palm;
typedef struct {
  t3_object *body, *axle[2], *roller[2][2];
  t3_material *finish;
  t3_mesh *suit;
  t3_material *paint;
  t3_attribute *positions, *normals, *maple, *veneer;
  float flex, push;
  P puck;
  int puckDown;
  Palm hand[2];
  const uint8_t *poses;
  const int8_t *hardNormals;
  const P *joint, *anchor;
  const Shell *shell;
  const uint8_t *skin;
  int count, stride;
} Rig;
static Rig rigs[RIDERS];
static void armAngles(const P *joints);
static const struct {
  unsigned suit, wheels;
  Tint crown;
  int number;
  bool goofy;
} kits[RIDERS] = {{0x059eca, 0x29c1c4, {.027f, .113f, .194f}, 0, true},
                  {0xe6431f, 0xf85d2b, {1, 1, 1}, 0, false},
                  {0xffb30e, 0xffcc22, {.77f, .315f, .036f}, 1, false},
                  {0xb45cfa, 0xc68df5, {.228f, .047f, .36f}, 2, true},
                  {0x1dbb73, 0x64d889, {.021f, .292f, .128f}, 3, false}};
static cw_res kit, attachments;

static t3_object *mount(t3_object *root, float x, float y, float z) {
  t3_object *part = t3_object_new();
  t3_object_add(root, part);
  t3_object_set_position(part, x, y, z);
  t3_release(part);
  return part;
}

static void named(t3_geometry *g, const char *key, const void *data, int count, int size) {
  t3_attribute *a = t3_attribute_new(T3_FLOAT32, data, count, size);
  t3_geometry_set_named_attribute(g, key, a);
  t3_release(a);
}
static void gear(Rig *r, int rider) {
  const cw_blob *asset = cw_res_blob(kit);
  if (!asset || asset->len < 20 || memcmp(asset->data, "FS05", 4))
    CW_FATAL("Missing Foreshore race suit");
  const uint32_t *header = (const uint32_t *)asset->data;
  uint32_t vertices = header[1], indices = header[2], frames = header[3], soft = header[4];
  if (!vertices || vertices > MAXV || !indices || indices % 3 || indices > 300000 || frames != POSES ||
      !soft || soft >= vertices ||
      20 + indices * 4 + vertices * 16 + (vertices - soft) * 4 +
              frames * (48 + ((soft * 9 + vertices + 3) & ~3u)) !=
          asset->len)
    CW_FATAL("Invalid Foreshore race suit size");
  const uint32_t *idx = header + 5;
  const P *anchor = (const P *)(idx + indices);
  r->anchor = anchor;
  const uint8_t *swatch = (const uint8_t *)(anchor + vertices);
  // Helmet, guards, soles and gloves move about joints. They
  // only need one set of normals and a visibility byte per pose.
  r->hardNormals = (const int8_t *)(swatch + 4 * vertices);
  r->poses = (const uint8_t *)(r->hardNormals + 4 * (vertices - soft));
  r->stride = 48 + ((soft * 9 + vertices + 3) & ~3u);
  const cw_blob *bones = cw_res_blob(attachments);
  if (!bones || bones->len != 20 + frames * PIVOTS * sizeof(P) + SHELLS * sizeof(Shell) + 3 * vertices ||
      memcmp(bones->data, "FSJ2", 4))
    CW_FATAL("Invalid Foreshore rider joints");
  const uint32_t *meta = (const uint32_t *)bones->data;
  if (meta[1] != vertices || meta[2] != PIVOTS || meta[3] != frames || meta[4] != SHELLS)
    CW_FATAL("Foreshore joints do not match the suit");
  r->joint = (const P *)(meta + 5);
  if (!rider)
    armAngles(r->joint);
  r->shell = (const Shell *)(r->joint + frames * PIVOTS);
  const uint32_t order[SHELLS] = {HEAD,  KNEE_R, REAR,   REAR,   REAR,   KNEE_L, FRONT,
                                  FRONT, FRONT,  PALM_L, PALM_L, PALM_R, PALM_R};
  for (int i = 0; i < SHELLS; i++) {
    const Shell *s = &r->shell[i];
    if (s->bone != order[i] || s->first >= s->end || s->end > vertices || s->end - s->first < 58 ||
        (i ? s->first != r->shell[i - 1].end : s->first != soft))
      CW_FATAL("Invalid Foreshore equipment attachment");
  }
  r->skin = (const uint8_t *)(r->shell + SHELLS);
  r->count = vertices;
  static t3_vec4 dye[MAXV];
  for (unsigned i = 0; i < vertices; i++) {
    const uint8_t *v = swatch + i * 4;
    dye[i] = (t3_vec4){v[0] * v[0] / 65025.f, v[1] * v[1] / 65025.f, v[2] * v[2] / 65025.f, v[3]};
  }
  static const cw_surface_param params[] = {BEAM_PARAMS,
                                            LAMP_PARAMS,
                                            {"motion", CW_SURFACE_FLOAT},
                                            {"grain", CW_SURFACE_TEXTURE},
                                            {"panorama", CW_SURFACE_TEXTURE},
                                            {"courseView", CW_SURFACE_TEXTURE},
                                            {"helmetEye", CW_SURFACE_VEC4},
                                            {"helmetAxis", CW_SURFACE_VEC3},
                                            {"team", CW_SURFACE_VEC4},
                                            {"enamel", CW_SURFACE_VEC4},
                                            {"edge", CW_SURFACE_VEC4},
                                            {"crown", CW_SURFACE_VEC4},
                                            {"echo", CW_SURFACE_FLOAT}};
  t3_material *m = r->paint = layer("fsleathers", params, sizeof params / sizeof *params);
  beam("fsleathers", m);
  cw_surface_set_texture(m, "fsleathers", "grain", grain);
  cw_surface_set_texture(m, "fsleathers", "panorama", cw_res_texture(surface[VISTA]));
  cw_surface_set_float(m, "fsleathers", "echo", 0);
  Tint team = t3_color_hex(kits[rider].suit), shell = kits[rider].crown;
  cw_surface_set(m, "fsleathers", "team", (float[]){team.r, team.g, team.b, kits[rider].goofy}, 4);
  cw_surface_set(m, "fsleathers", "enamel", (float[]){shell.r, shell.g, shell.b, kits[rider].number}, 4);
  t3_geometry *geom = t3_geometry_new();
  t3_attribute *index = t3_attribute_new(T3_UINT32, idx, indices, 1);
  t3_geometry_set_index(geom, index);
  t3_release(index);
  r->positions = t3_attribute_new(T3_FLOAT32, anchor, vertices, 3);
  t3_geometry_set_attribute(geom, T3_ATTR_POSITION, r->positions);
  t3_release(r->positions);
  // The first eighty samples follow the helmet's bottom lip. Build
  // the decal frame from its four principal points, outside the
  // animated loop. The visor and shell turn through it as one unit.
  t3_attribute *pattern = t3_attribute_new(T3_FLOAT32, anchor, vertices, 3);
  const Shell *lid = r->shell;
  if (lid->end - lid->first < 81)
    CW_FATAL("Missing Foreshore helmet rim");
  const P *ring = anchor + lid->first;
  P centre = mul(add(ring[0], ring[40]), .5f);
  P across = unit(t3_vec3_sub(ring[20], ring[60]));
  P up = unit(cross(t3_vec3_sub(ring[0], ring[40]), across));
  P forward = cross(across, up);
  for (unsigned i = lid->first; i < lid->end; i++) {
    P d = t3_vec3_sub(anchor[i], centre);
    ((P *)pattern->array)[i] = PT(dot(d, across), dot(d, up) - .137f, dot(d, forward));
  }
  t3_geometry_set_named_attribute(geom, "cut", pattern);
  t3_release(pattern);
  named(geom, "dye", dye, vertices, 4);
  named(geom, "facet", dye, vertices, 4);
  r->normals = t3_geometry_get_named_attribute(geom, "facet");
  r->positions->usage = r->normals->usage = T3_DYNAMIC_DRAW;
  r->suit = t3_mesh_new(geom, m);
  r->suit->base.frustum_culled = false;
  t3_object_add(parent, r->suit);
  cast(r->suit);
  t3_release(r->suit);
  t3_release(geom);
  t3_release(m);
}

#include "deck.inc"
static void skater(Rig *r) {
  int rider = (int)(r - rigs);
  parent = r->body = mount((t3_object *)world, 0, 0, 0);
  gear(r, rider);
  board(r, kits[rider].wheels);
}
// Carry a high chin, a deep chin tuck or an open shoulder through a
// run. Blue rides low, Gold sails one arm, Violet raises the outside
// elbow, Mint drops the leading shoulder and lets the inside arm hang.
typedef struct {
  float pitch, twist, lean, chin, sight;
  float lift[2], open[2];
} Stance;
static const Stance form[RIDERS] = {
    {-.109f, .148f, .032f, .057f, .946f, {-.088f, .037f}, {-.061f, -.077f}},
    {0, 0, 0, 0, 1, {0, 0}, {0, 0}},
    {.157f, -.232f, -.119f, -.078f, .76f, {.517f, .026f}, {.73f, .073f}},
    {.053f, .119f, .146f, -.065f, 1.19f, {-.119f, -.309f}, {.123f, .513f}},
    {.214f, .231f, -.137f, -.115f, 1.128f, {.095f, .622f}, {.203f, .391f}},
};
// Blend the pivots with exactly the same weights as the skinned body.
// Steering an elbow at the shoulder moves the whole glove. Moving the
// knee around the hip-to-ankle line keeps the shoe planted on the deck.
static void balance(Rig *r, Pose *pose, float stance, float look, float crowd, float steer, float hand,
                    float slide, float tuck, float phase, float effort, float brake, float glance,
                    const Carve *load) {
  P *pivot = pose->joint;
  P origin[6] = {{0}, pivot[0], pivot[1], pivot[2], pivot[5], pivot[6]};
  t3_quat turn[6], elbow[2];
  // Slalom reuses Blue's mesh for the translucent player recording.
  int rider = r->paint->transparent ? 1 : (int)(r - rigs);
  // Different builds and ways of counterbalancing. Gold opens the
  // outside elbow on a slide. Green keeps it low, close to the chest.
  static const struct {
    float height, breadth, reach, fold, sweep;
  } style[RIDERS] = {{.018f, -.023f, -.128f, .084f, .134f},
                     {0, 0, 0, 0, 0},
                     {.058f, .092f, .401f, -.319f, -.207f},
                     {-.068f, -.058f, .175f, .291f, .267f},
                     {-.024f, .046f, -.346f, .381f, -.351f}};
  // Follow the bend with the eyes before the deck commits, then
  // check a closing rider without sending the shoulders with the head.
  // Riders can keep the tuck button held during a slide. Ease
  // the upper body out of its aerodynamic position as the board
  // rotates. The loaded glove always stays anchored on the road.
  tuck *= 1 - slide;
  const Stance *f = form + rider;
  float low = tuck * (1 - brake) * effort;
  float bendAtWaist = low * (1 - .137f * crowd);
  // The chin drops behind the leading shoulder in still air. Look
  // through the gap as the inside knee extends and the arm opens.
  float compact = load ? load->fold * low : 0;
  float reach = load ? load->reach * low : 0;
  float turnIn = .166f * reach + bendAtWaist * stance * (f->twist + .081f * look);
  float angle = bendAtWaist * (f->pitch + .019f * sinf(phase * .293f));
  angle -= .176f * compact - .082f * fabsf(reach);
  float dip = .112f * reach + bendAtWaist * (f->lean * stance + .07f * steer);
  t3_quat shoulder = t3_quat_multiply(t3_quat_from_axis_angle(PT(0, 1, 0), turnIn),
                                      t3_quat_multiply(t3_quat_from_axis_angle(PT(1, 0, 0), angle),
                                                       t3_quat_from_axis_angle(PT(0, 0, 1), dip)));
  P seat = mul(add(pivot[5], pivot[6]), .5f);
  P spine = unit(t3_vec3_sub(mul(add(pivot[1], pivot[2]), .5f), seat));
  float shake = (.008f + .018f * crowd) * sinf(phase * .67f);
  float yaw = (-.83f * f->sight * look + shake) * (1 - .64f * slide) * effort - .659f * turnIn;
  yaw -= .124f * reach;
  yaw += (1.315f * stance - yaw) * glance * (1 - .77f * slide);
  turn[1] = t3_quat_multiply(
      t3_quat_from_axis_angle(PT(0, 1, 0), yaw),
      t3_quat_from_axis_angle(PT(0, 0, 1), (.071f * look + .046f * steer) * effort - .45f * dip));
  turn[1] = t3_quat_multiply(turn[1], t3_quat_from_axis_angle(PT(1, 0, 0), f->chin * low + .11f * compact));
  for (int j = 0; j < 2; j++) {
    float side = j ? -stance : stance;
    float balance = look - .31f * steer;
    float floatArm = (1 - tuck) * (.097f * side * sinf(phase + .71f * j) - .214f * balance);
    float fold = side * (.088f * crowd + .06f * tuck);
    float lower = (1 - slide * (hand * side > 0)) * effort;
    float extension = style[rider].reach * (.264f + .736f * slide) * (1 - tuck);
    float roll = (floatArm - fold + side * extension) * lower;
    roll += side * brake * (.076f + .177f * side + .097f * sinf(phase * .477f));
    float sway = (.095f * balance + .047f * side * sinf(phase * 1.17f)) * (1 - .48f * tuck) * lower;
    sway += glance * stance * .213f * lower + brake * (.173f * side + .056f);
    sway += side * slide * lower * style[rider].sweep;
    // Pull a trailing hand in when another board takes the lane.
    float room = low * (1 - .845f * crowd);
    sway += side * (f->open[j] * room + .42f * fmaxf(0, reach * side) - .064f * compact);
    roll += .076f * compact + .213f * reach * side;
    turn[2 + j] = t3_quat_multiply(t3_quat_from_axis_angle(PT(0, 0, 1), roll),
                                   t3_quat_from_axis_angle(PT(0, 1, 0), sway));
    turn[2 + j] = t3_quat_multiply(turn[2 + j], t3_quat_from_axis_angle(PT(1, 0, 0), room * f->lift[j]));
    P upper = t3_vec3_sub(pivot[3 + j], pivot[1 + j]);
    P forearm = t3_vec3_sub(pivot[9 + j], pivot[3 + j]);
    P hinge = cross(upper, forearm);
    if (dot(hinge, hinge) < .000001f)
      hinge = PT(1, 0, 0);
    float bend =
        style[rider].fold * (.22f + .78f * slide) + .234f * crowd + .082f * sinf(phase * .64f + side);
    bend += (.089f + .176f * side) * brake;
    elbow[j] = t3_quat_from_axis_angle(unit(hinge), bend * lower * (1 - .84f * tuck));
    P axis = unit(t3_vec3_sub(pivot[7 + j], pivot[5 + j]));
    float kneeTurn = (j ? .167f : .126f) * steer - .052f * balance + .019f * sinf(phase + j * .817f);
    kneeTurn += brake * (j ? -.149f : .076f) * stance;
    kneeTurn += style[rider].sweep * .257f * stance * (j ? 1 : -1);
    turn[4 + j] = t3_quat_from_axis_angle(axis, kneeTurn * (1 - .83f * slide) * effort);
  }
  P *v = r->positions->array;
  t3_vec4 *n = r->normals->array;
  for (unsigned i = 0; i < r->shell[0].first; i++) {
    int part = r->skin[i * 3], alpha = r->skin[i * 3 + 1];
    P normal = PT(n[i].x, n[i].y, n[i].z);
    if (part == 2 || part == 3) {
      int arm = part - 2;
      float flex = r->skin[i * 3 + 2] / 255.f;
      P d = t3_vec3_sub(v[i], pivot[3 + arm]);
      v[i] = add(v[i], mul(t3_vec3_sub(t3_vec3_apply_quat(d, elbow[arm]), d), flex));
      normal = add(normal, mul(t3_vec3_sub(t3_vec3_apply_quat(normal, elbow[arm]), normal), flex));
    }
    if (alpha && part && part < 6) {
      P offset = t3_vec3_sub(v[i], origin[part]);
      P moved = t3_vec3_apply_quat(offset, turn[part]);
      float w = alpha / 255.f;
      v[i] = add(v[i], mul(t3_vec3_sub(moved, offset), w));
      P spun = t3_vec3_apply_quat(normal, turn[part]);
      normal = add(normal, mul(t3_vec3_sub(spun, normal), w));
    }
    // A bend at the waist carries the head and both arms together.
    // Blend trunk vertices along the spine. Knees and boots remain in
    // deck space. The turn relaxes before a glove supports the load.
    if (bendAtWaist > 0 && part < 4) {
      P delta = t3_vec3_sub(v[i], seat);
      float weight = part ? 1 : ease(dot(delta, spine) / .38f);
      P rotated = t3_vec3_apply_quat(delta, shoulder);
      v[i] = add(v[i], mul(t3_vec3_sub(rotated, delta), weight));
      P spun = t3_vec3_apply_quat(normal, shoulder);
      normal = add(normal, mul(t3_vec3_sub(spun, normal), weight));
    }
    // Keep both soles, the cuff and the loaded puck in world units.
    // Grow from the ankle up and keep the helmet rigid.
    float mask = ease((v[i].y - .224f) / .213f);
    float height = mask * style[rider].height * effort;
    float width = mask * style[rider].breadth * effort;
    v[i].x += width * (part == 1 ? pivot[0].x : v[i].x);
    v[i].y += height * ((part == 1 ? pivot[0].y : v[i].y) - .224f);
    if (part != 1) {
      normal.x /= 1 + width;
      normal.y /= 1 + height;
    }
    n[i].x = normal.x;
    n[i].y = normal.y;
    n[i].z = normal.z;
  }
  // Carry the rigid mounts around the same joints as the sleeve
  // and trouser cloth. The moulded parts keep their size on every build.
  pose->turn[HEAD] = turn[1];
  for (int arm = 0; arm < 2; arm++) {
    int palm = PALM_L + arm, knee = KNEE_L + arm;
    P u = add(pivot[3 + arm], t3_vec3_apply_quat(t3_vec3_sub(pivot[palm], pivot[3 + arm]), elbow[arm]));
    pivot[palm] = add(origin[2 + arm], t3_vec3_apply_quat(t3_vec3_sub(u, origin[2 + arm]), turn[2 + arm]));
    pose->turn[palm] = t3_quat_multiply(turn[2 + arm], elbow[arm]);
    pivot[knee] =
        add(origin[4 + arm], t3_vec3_apply_quat(t3_vec3_sub(pivot[knee], origin[4 + arm]), turn[4 + arm]));
    pose->turn[knee] = pose->shin[arm] = turn[4 + arm];
  }
  for (int j = 0; j < PIVOTS; j++) {
    if (j < 5 || j == PALM_L || j == PALM_R) {
      pivot[j] = add(seat, t3_vec3_apply_quat(t3_vec3_sub(pivot[j], seat), shoulder));
      pose->turn[j] = t3_quat_multiply(shoulder, pose->turn[j]);
    }
    float mask = ease((pivot[j].y - .224f) / .213f) * effort;
    pivot[j].x *= 1 + mask * style[rider].breadth;
    pivot[j].y += mask * style[rider].height * (pivot[j].y - .224f);
  }
}

#include "equipment.inc"
#include "articulation.inc"

static void motion(Rig *r, float tuck, float slide, float steer, float hand, int tick, float salute,
                   bool blue, float look, float crowd, float effort, float phase, float brake, float glance,
                   const Carve *load) {
  // Rider 46 leads with the other foot. Swap the two carving keys and
  // the support hands before reflecting the skeleton. The board still
  // steers into the same turn and the puck stays on the inside.
  float stance = blue ? -1 : 1;
  if (tick >= 0)
    tuck *= ease((tick - 23) / 21.f);
  float weights[POSES] = {0};
  float carve = fminf(1, fabsf(steer));
  float lean = carve * (1 - .52f * tuck) * (1 - slide);
  weights[steer * stance < 0 ? 2 : 3] = lean;
  weights[hand * stance < 0 ? 4 : 5] = slide;
  weights[1] = (1 - lean - slide) * tuck;
  weights[0] = 1 - lean - slide - weights[1];
  if (load && load->standing > 0) {
    // Cross through neutral before exchanging the leading arm.
    float standing = load->standing * ease(slide / .235f);
    for (int i = 0; i < POSES; i++)
      weights[i] *= 1 - standing;
    weights[hand < 0 ? 11 : 12] = standing;
  }
  if (tick >= 0 && tick < 36) {
    int poses[] = {0, 6, 7, 8, 9, 0};
    float at = tick * 5 / 36.f;
    int k = (int)at;
    // Steering through the launch must not cancel a foot halfway to the ground.
    float fade = ease((36 - tick) / 9.f) * ease(tick / 6.f);
    fade *= 1 - ease(slide / .722f);
    for (int i = 0; i < POSES; i++)
      weights[i] *= 1 - fade;
    weights[poses[k]] += (1 - at + k) * fade;
    weights[poses[k + 1]] += (at - k) * fade;
  }
  if (brake > 0) {
    // Recover height through the front knee, then open the shoulders
    // in the wind. Give the planted hand full priority in a slide.
    brake *= 1 - slide;
    float reach = brake * (1 - .34f * carve);
    for (int i = 0; i < POSES; i++)
      weights[i] *= 1 - reach;
    weights[0] += reach * .748f;
    weights[10] += reach * .252f;
  }
  if (salute > 0) {
    // Open the arms before lifting the hands over the helmet.
    float open = ease(salute / .61f), raised = ease((salute - .31f) / .69f);
    for (int i = 0; i < POSES; i++)
      weights[i] *= 1 - open;
    weights[0] += open - raised;
    weights[10] = raised;
  }
  P *position = r->positions->array;
  t3_vec4 *normal = r->normals->array;
  memset(position, 0, sizeof(P) * r->count);
  memset(normal, 0, sizeof *normal * r->count);
  float contact[12] = {0};
  Pose pose = {0};
  for (int j = 0; j < PIVOTS; j++)
    pose.turn[j] = t3_quat_identity();
  pose.shin[0] = pose.shin[1] = t3_quat_identity();
  r->push = weights[7] + weights[8];
  bendDeck(r, load, tuck, slide, brake);
  P move = articulate(r, &pose, weights, stance, load);
  for (int frame = 0; frame < POSES; frame++) {
    float weight = weights[frame];
    if (weight <= .00001f)
      continue;
    const float *sole = (const float *)(r->poses + frame * r->stride);
    Fit fit[4][2];
    fitPose(fit, &pose, r->joint + frame * PIVOTS, frame, stance);
    const int16_t *p = (const int16_t *)(sole + 12);
    unsigned first = r->shell[0].first;
    const int8_t *v = (const int8_t *)(p + 3 * first);
    for (unsigned i = 0; i < first; i++, p += 3, v += 4) {
      P point = mul(PT(p[0] * stance, p[1], p[2]), .0001f);
      P face = PT(v[0] * stance, v[1], v[2]);
      fitCloth(fit, r->skin + 3 * i, move, &point, &face);
      position[i] = add(position[i], mul(point, weight));
      normal[i].x += face.x * (weight / 127);
      normal[i].y += face.y * (weight / 127);
      normal[i].z += face.z * (weight / 127);
      normal[i].w += (uint8_t)v[3] * (weight / 255);
    }
    for (int i = (int)first; i < r->count; i++, v++)
      normal[i].w += (uint8_t)*v * (weight / 255);
  }
  if (effort > .0001f)
    balance(r, &pose, stance, look, crowd, steer, hand, slide, tuck, phase, effort, brake, glance, load);
  mountEquipment(r, &pose, weights, stance, contact);
  r->positions->version++;
  r->normals->version++;
  cw_surface_set(r->finish, "fsboard", "front", contact, 4);
  cw_surface_set(r->finish, "fsboard", "rear", contact + 4, 4);
  cw_surface_set(r->finish, "fsboard", "pressure", contact + 8, 4);
}
