// A headland bends around a city. The exposed shoulder narrows to
// a ledge on the two dives, while the inside opens into high meadows.
enum { TOWN_X = 730, TOWN_Z = -220, TOWN_Y = -1520, TOWN_SPAN = 3900 };
// Four pieces of the outer ridge broke away at different heights.
// The remnants are lower than the riding line. Their necks reach the
// trail between the seven gaps, where the cliff is still undercut.
static float outerMeadow(float s, float weather) {
  float ledge = 0;
  if (s > 304 && s < 371) {
    float reach = turnProgress((s - 304) / 22) * turnProgress((371 - s) / 36);
    float knoll = (s - 320 + 3 * weather) / 6;
    ledge = reach * (42 + 23 / (1 + knoll * knoll) + 11 * weather);
  } else if (s > 556 && s < 637) {
    // Leave the upper half of the first headwall open to the city.
    // A pair of long fluted spurs runs out below the landing.
    float ridge = turnProgress((s - 556) / 42) * turnProgress((637 - s) / 20);
    float saddle = (s - 604 - 2.1f * weather) / 7;
    float tip = (s - 589) / 12;
    ledge = ridge * (89 + 37 / (1 + tip * tip) - 29 / (1 + saddle * saddle) + 13 * weather);
  } else if (s > 686 && s < 751) {
    float fan = turnProgress((s - 686) / 22) * turnProgress((751 - s) / 39);
    float shoulder = (s - 720 - 4 * weather) / 13;
    ledge = fan * (36 + 33 / (1 + shoulder * shoulder) - 9 * weather);
  } else if (s > 1016 && s < 1085) {
    float ridge = turnProgress((s - 1016) / 43) * turnProgress((1085 - s) / 17);
    ledge = ridge * (29 - 8 * weather);
  }
  if (!ledge)
    return 0;
  float lip = tuftField(.093f * s - .25f * weather, 37.1f);
  return ledge * (1 + .073f * lip);
}
static float crownWidth(float s, int side) {
  float basin = turnProgress((s + 18) / 32) * turnProgress((52 - s) / 19);
  float high = turnProgress((s - 52) / 37) * turnProgress((221 - s) / 54);
  float spur = tuftField(.0145f * s, side * 5.41f);
  if (side > 0) {
    // There is a second, lower watershed inland. It carries the park
    // around the south bend, across and beyond the last headwall.
    float south = turnProgress((s - 1065) / 144);
    float terminal = turnProgress((s - 1190) / 111);
    float inner = 82 + 24 * spur + 16 * sinf(.043f * s) + 23 * basin + 46 * high;
    float park = turnProgress((s - 17) / 77) * turnProgress((399 - s) / 110);
    float spurEnd = (s - 235 + 15 * spur) / 36;
    float shoulder = 136 + 12 * spur + 21 / (1 + spurEnd * spurEnd);
    float join = shoulder - inner;
    inner += park * .5f * (join + sqrtf(join * join + 48));
    float reach = 127 + 12 * spur + 11 * sinf(.021f * s) + 9 * terminal;
    return inner + south * (reach - inner);
  }
  float crest = .5f + .5f * cosf(.058f * s + .86f * sinf(.093f * s));
  float lip = shoulder(s, side) + .21f + .18f * crest;
  float bench = fmaxf(lip, 3.14f + 2.54f * spur + 3.4f * crest + 10 * basin + 2.6f * high);
  // Once a second line opens, show the actual edge of the bluff just
  // outside it. A gentle apron widens the hill below each merge.
  float exposed = turnProgress(-outsideLine(route, s) * .57f);
  float breakaway = turnProgress((s - 43) / 9) * turnProgress((81 - s) / 10);
  int i = uncut ? crossingAt(s) : -1;
  if (i >= 0) {
    const Notch *cut = &notches[i];
    float bank = turnProgress((s - cut->start + 7) / 6) * turnProgress((cut->end + 7 - s) / 6);
    breakaway = fmaxf(breakaway, bank);
  }
  bench += outerMeadow(s, spur);
  if (openSlope)
    exposed = fmaxf(exposed, ridgeMeadow(s) * (.86f + .14f * cosf(.088f * s)));
  return bench + (lip - bench) * fmaxf(exposed, breakaway);
}
static float crownSod(float s, int side, float d) {
  float rim = crownWidth(s, side);
  return turnProgress(.68f + (rim - d) * .21f);
}
// The near wall is built from the same rock as the crest. One set
// of joints runs downhill at a steep angle, and another set cuts
// across it. Vary the width and bevel of each block independently.
// A joint's profile is a physical recess in the ridge silhouette.
static float jointProfile(float x, int salt, float width) {
  int cell = floorf(x);
  float closest = 2;
  for (int k = cell - 1; k <= cell + 1; ++k) {
    float crack = k + .48f + .44f * tuftValue(k, salt);
    float w = width * (1 + .36f * tuftValue(k, salt + 1));
    closest = fminf(closest, fabsf(x - crack) / w);
  }
  return turnProgress(closest);
}
// The exposed limestone and the trees beside the trail are lit by
// the same height map. Make the projecting ledges deep enough to
// cast shadows, including on the scree at the bottom of the wall.
static float outerScarp(float s, float y, float depth, float rock, float chip) {
  float fault = tuftField(s * .0127f - 4.3f, y * .0057f);
  float slope = tuftField(s * .00363f + 1.5f, y * .0019f - 25.8f);
  float strike = .0436f * s + .00157f * y + .34f * slope + .037f * fault;
  float plate = jointProfile(strike, 542, .42f);
  float wedge = jointProfile(.117f * s - .00361f * y + slope * .42f + rock * .073f, 85, .37f);
  float dip = y + .293f * s + 12.7f * slope + 2.3f * rock;
  float stratum = tuftField(.0072f * s + .18f * fault, dip * .028f);
  float bed = turnProgress((stratum + .26f * chip + .023f) * 3.45f);
  float gullies = tuftField(.031f * s + .18f * slope, .0091f * y + .077f * rock);
  float buttress = turnProgress(.47f + 1.19f * fault + .44f * slope);
  float notch = turnProgress(.52f + .97f * gullies + .24f * chip);
  float knobs = (plate - .51f) * (6.46f + 4.82f * buttress) + 3.14f * (wedge - .46f);
  float layers = (2.1f + 1.8f * notch) * (bed - .41f) + 2.37f * stratum;
  float face = 5.42f + knobs + layers + 6.33f * gullies + 7.28f * fault + 1.54f * rock + .88f * chip;
  float gorge = 8.94f * buttress + 6.21f * notch + 5.7f * slope;
  float fluting = (1.48f * plate + .95f * wedge + .8f * chip + .96f * bed) * turnProgress(depth * .179f);
  // Keep a steep shadowed undercut beneath the first ledge. Broad
  // stacks emerge from the lower wall where there is room for them.
  return fluting + turnProgress(depth / 22) * fmaxf(-1.13f, face) + turnProgress((depth - 15) / 55) * gorge;
}
// Short tributaries cut back through the turf above the rider. Their
// gradient follows an oblique bed of rock. A resistant ledge leaves a
// steep sunlit brow on one side, a shallow collection basin on the other.
// Evaluate on the survey grid, including its meeting with the close bank.
static float hangingBench(float s, float d, float fold, float chip) {
  float toe = shoulder(s, 1);
  float span = d - toe;
  if (span <= 0 || d > 74)
    return 0;
  float along = s + .23f * d + 1.22f * fold;
  float watershed = tuftField(.0192f * along + 1.256f, .0263f * d + 31.88f);
  float channel = tuftField(.074f * along + .47f * watershed, .041f * d + .13f * fold);
  float stream = fabsf(channel + .19f * chip + .13f * fold);
  float gravel = 1 - turnProgress(stream * 4.4f);
  float plane = .062f * d + .021f * along - .71f * watershed + .23f * fold;
  float outcrop = tuftField(.061f * along + .13f * channel, plane + 8.21f);
  float rim = turnProgress(3.38f * (outcrop + .11f * chip + .05f));
  float field = turnProgress(.65f + .88f * watershed - .25f * fold);
  float crest = (1.26f + .59f * field) * rim + .63f * chip - .92f * gravel;
  float lift = 3.68f * watershed + 1.37f * channel + crest - .45f;
  float near = turnProgress(span / 5.4f) * (1 - turnProgress((d - 34) / 40));
  // Leave the spring channel and its waterfalls on their surveyed bed.
  return near * turnProgress((fabsf(s - 102) - 6) / 12) *
         (lift * (.42f + .58f * turnProgress(span / 16)) + .52f * field);
}
// The broad, glacial shoulder runs down to the stream, across the
// line of the race. The foreground spur splits into two lower ridges
// with an uneven hollow between them. All distances are measured from
// the trail, so neither the high bank nor the stream bed has to move.
static float hangingMeadow(float s, float d, float lift, float fluting, float detail) {
  if (s < -13 || s > 395 || d <= 9)
    return lift;
  float extent = turnProgress((s + 13) / 23) * turnProgress((395 - s) / 101);
  float verge = turnProgress((d - 9) / 19);
  float spring = (1 - turnProgress((fabsf(s - 102) - 6) / 13)) * (1 - turnProgress((d - 41) / 33));
  float cross = (1 - spring) * verge * extent;
  float bowl = turnProgress((s - 23) / 46);
  float floor = tuftField(.0093f * s + .0067f * d, .0103f * d + .15f * fluting);
  float crest = tuftField(.018f * s - .008f * d + .28f * floor, .0152f * d + .17f * fluting);
  float flat = turnProgress((d - 32) / 66);
  float cut = (d - 39 - 7 * floor - .37f * (s - 31) - 4 * fluting) / 17;
  float bluff = (d - 91 + .13f * (s - 61) + 19 * floor) / 25;
  float spur = (s - 122 + .43f * d + 8 * fluting) / 38;
  float shoulder = (s - 207 + 8 * crest - .23f * d) / 53;
  float hollow = (d - 64 - .31f * (s - 138) + 13 * floor) / 22;
  float lee = 1 / (1 + hollow * hollow + shoulder * shoulder);
  float ridge = 1 / (1 + bluff * bluff + spur * spur);
  float shape = 6.71f * floor + 2.31f * crest + 1.49f * fluting + .44f * detail;
  float first = 3.72f - .178f * d - 6.17f / (1 + cut * cut) - 4.28f * flat;
  float next = 1.85f + .038f * d - 14.32f * lee + 12.89f * ridge;
  float land = first + (next - first) * bowl + shape * (.71f + .42f * flat);
  float exposure = turnProgress((s - 54) / 46);
  return lift + cross * (.91f - .24f * exposure) * (land - lift);
}
// A remnant of the high shoulder runs across the prevailing grade
// above the first dip. The sun reaches the launch from the notch
// beyond its toe. End the raised section inside the sloping grass.
static float firstSpur(float s, float x, float fold, float cut) {
  if (x < 8 || x >= 57 || s < -7 || s > 42)
    return 0;
  float away = x - 8;
  float edge = s + .26f * away - 2.1f * fold + .72f * cut;
  float ramp = turnProgress(away / 13) * turnProgress((57 - x) / 35);
  float shoulder = turnProgress((edge - 4) / 10) * turnProgress((39 - edge) / 12);
  float gully = (s - 23 + .52f * away + 2.1f * cut) / 2.8f;
  float horn = (s - 15 + .24f * away + 2.6f * fold) / 8;
  float rim = tuftField(.113f * s - .031f * away, .085f * x + fold);
  return ramp * shoulder * (17.7f + 4.9f / (1 + horn * horn) - 2.7f / (1 + gully * gully)
                            + 3.71f * fold + 1.52f * cut + 1.86f * rim);
}
// The long-range normal turns at the pace of the whole ridge. The
// steering direction can reverse in a few metres without folding the
// outside wall back over the trail.
static P crownFace(P centre, float grade, float s, int side, float d) {
  float axis = crownAxis(s);
  float rim = crownWidth(s, side);
  float crest = fminf(d, rim), below = d - crest;
  float u = side * crest;
  float fold = .7f * tuftField(s * .026f, u * .022f) + .3f * tuftField(s * .064f + 1, u * .078f);
  float small = tuftField(.13f * s - .044f * u, .17f * u + .052f * s);
  float bank = side > 0 ? .13f : -.225f;
  if (side > 0) {
    // The skyline should cross the running line rather than wrap
    // each undulation in the tread into another concentric band.
    float wall =
        turnProgress((s + 1 + .12f * crest) / 13) * turnProgress((45 - s + .16f * crest + 5 * fold) / 19);
    float lee = tuftField(s * .0092f, 5.17f);
    bank += .84f * wall * (1 - .88f * turnProgress((crest - 9) / 46)) + .3f * lee +
            .096f * cosf(.046f * s + .024f * u);
  }
  float slope = grade * sinf(bearing(s) - axis);
  float lift =
      crest * (bank + .235f * fold) + .4f * small + 1.9f * sinf(u * .082f + .047f * s) * turnProgress(d / 18);
  lift -= side * .83f * tanhf(slope) * 14 * tanhf(crest / 14);
  if (side < 0) {
    // The shelf is on the low side of the cut. The terrain below the
    // turn mustn't come up through the bike when the slope reverses.
    float highPoint = -.22f * crest - .075f * crest * crest;
    lift = fminf(lift, highPoint + .95f * fold);
    if (rim > 10 && s > 304) {
      // Ease away from the riding line before opening into gentler
      // pastures. Below the headwall the divide runs at an angle to
      // the trail, so the hanging valley levels out before the rider.
      float blend = turnProgress((rim - 10) / 12);
      float wide = turnProgress((crest - 7) / 25);
      float chute = tuftField(s * .022f - .013f * crest, crest * .024f + .37f * fold);
      float hollow = 1 - fminf(1, fabsf(.16f + chute - .15f * small) * 3.81f);
      float spur = (s - 578 - .13f * crest + 3 * fold) / 14;
      float crown = (crest - 71 + 9 * fold) / 32;
      float bulge = 12 / (1 + spur * spur + crown * crown);
      float cut = .93f * fold + wide * (6.17f * fold + 3.8f * chute + bulge -
                                       3.13f * hollow * hollow + 1.49f * small);
      float apron = -.218f * crest - 4.43f * turnProgress(crest / 17) + cut;
      float runout = turnProgress((s - 540) / 26) * turnProgress((633 - s) / 42);
      apron -= runout * (24 + 11 * fold) * turnProgress(crest / 63);
      lift += blend * (apron - lift);
    }
  }
  if (side > 0) {
    // Below the saddle the meadow spreads over an old landslip.
    float first = turnProgress((s + 34) / 35) * turnProgress((83 - s) / 37);
    float gully = (s - 30 - .22f * crest - 4 * fold) / 10;
    float mound = (s - 43 + .16f * crest + 5 * small) / 13;
    float toe = turnProgress((crest - 5) / 24);
    lift += first * toe * (-8 / (1 + gully * gully) + 3.2f / (1 + mound * mound) + 2.4f * fold - 2);
    // The windward spur crosses the trail obliquely. Its lee
    // shelters the trough. Wind scallops the exposed rim above it.
    float saddleCrest = (s - 26 + .19f * crest - 2.6f * fold) / 8;
    float behind = (s - 18 - .15f * crest + 3.1f * small) / 11;
    float shoulder = (crest - 20 + 6 * fold) / 19;
    lift += toe * first *
            (6.8f / (1 + saddleCrest * saddleCrest + shoulder * shoulder) -
             4.3f / (1 + behind * behind + shoulder * shoulder));
    // A chain of lower corries follows the ridge around the water.
    // Keep the runoff channel below its flanking spurs. The folds are
    // measured from the high ground, independently of the riding line.
    float runnel = tuftField(.0127f * s + .0091f * u + .21f * fold, u * .017f);
    float knob = tuftField(.029f * s - .014f * u, u * .026f + .28f * runnel);
    float crease = 1 - fminf(1, fabsf(runnel - .14f * knob) * 3.8f);
    float fringe = turnProgress((crest - 7) / 26);
    float fall = turnProgress((s - 425) / 87);
    float gentle = turnProgress((s - 588) / 64) * turnProgress((792 - s) / 44);
    float valley = turnProgress((s - 1198) / 51) * turnProgress((1416 - s) / 59);
    float trough = (crest - 45 + 9 * runnel + 6 * fold) / 24;
    lift += (fall * .57f + valley * .37f + gentle * .18f) * fringe *
            (6.8f * knob + 7.7f * runnel - 3.74f * crease * crease + .82f * small);
    lift -= valley * fringe * (14.2f / (1 + trough * trough) + .146f * crest);
    // Weather the tops of the outlying spurs into a separate set of
    // convex banks. The old escarpment followed even the smallest
    // changes in trail grade right to the edge of the park.
    float inland = turnProgress((crest - 15) / 69);
    float south = turnProgress((s - 1070) / 105);
    float knoll = (s - 1293 - .54f * crest - 8 * runnel) / 53;
    float saddle = (crest - 91 + 12 * runnel + 5 * knob) / 34;
    float stream = (s - 1221 - .43f * crest - 7 * fold) / 18;
    float roll = 7 * runnel + 4.6f * knob + 2.5f * fold + 1.47f * small;
    float drainage = 18 / (1 + knoll * knoll + saddle * saddle) - 9 / (1 + stream * stream);
    float low = -8 - .078f * crest + roll + drainage - .26f * fmaxf(0, crest - 108);
    lift += south * inland * (low - lift);
    // Round the high meadow on the far side of the starting chute.
    float north = turnProgress((s - 37) / 52) * turnProgress((316 - s) / 77);
    lift += north * inland * (.74f * roll + .11f * crest - lift * .58f);
    // Slumped turf below the exposed shelf. Folds run down to the
    // nearest drainage rather than circling the line of the trail.
    float bowls = tuftField(.026f * s - .021f * u + .29f * runnel, .014f * u + .37f * knob);
    float gullies = tuftField(.075f * s + .014f * u, .034f * u + .41f * bowls);
    float banked = turnProgress((crest - 11) / 31);
    float wet = 1 - turnProgress(5.9f * fabsf(bowls + .22f * gullies));
    float granite = turnProgress(.244f + .97f * knob + .27f * small);
    lift += banked * (3.4f * bowls + 2.62f * granite + 1.57f * gullies - 1.81f * wet);
    lift += turnProgress((crest - 8) / 11) * (.46f * small - .26f * wet);
  }
  // Carry the riding bank over the shoulder into the next hillside.
  // At the limit the tyres can be less than a metre from the first
  // foothill sample. Match the camber before rolling into the valley.
  float apron = openSlope ? ridgeMeadow(s) : 0;
  if (side > 0 && apron > 0 && d < 29) {
    float skirt = fmaxf(0, d - 8);
    // The sun catches the rim of the landing. Roll the high side
    // into a bench past the tyre line, before the inland wall rises.
    float landing = turnProgress((s - 35) / 16) * turnProgress((85 - s) / 15);
    float cap = 2.72f - 2.22f * landing;
    float shoulder = 8 + cap * tanhf(skirt / cap) - landing * turnProgress(skirt / 1.2f) *
        fminf(.94f, fmaxf(0, 8 - ridgeLimit(s, 1)));
    float ridge = ridgeRise(s, shoulder) + turnProgress(skirt / 9) * (.98f * fold + .63f * small);
    lift += apron * (1 - turnProgress(skirt / 21)) * (ridge - lift);
  }
  if (side > 0) {
    lift += hangingBench(s, crest, fold, small);
    lift = hangingMeadow(s, crest, lift, fold, small);
    lift += firstSpur(s, crest, fold, small);
  }
  float height = elevation(route, s) + lift;
  float y = height;
  float reach = d;
  if (below > 0) {
    float rock = tuftField(.081f * s + .0017f * below, .049f * below + .58f * fold);
    float rib = tuftField(.023f * s, .0074f * below + .11f * fold);
    float joint = tuftField(.22f * s + .06f * rock, .16f * below);
    float soften = turnProgress(below / 14);
    // Broken ribs project beyond the dark clefts. They taper at
    // both ends so the crests and river plain stay firmly joined.
    float span = height - TOWN_Y;
    // Across the steep inland faces the samples are far apart. Keep
    // successive beds in order even in a near-vertical gully.
    float fall = side > 0 ? 2.67f + .32f * tuftField(.021f * s, 4.17f) : 2.46f + .24f * rib + .092f * rock;
    float wall = below * tanhf(.39f * below) * fall / fmaxf(1, span);
    float foot = turnProgress((d - 152) / 568);
    float depth = (wall + foot) / (1 + wall);
    y -= depth * span;
    y += (2.4f * rock + 1.21f * joint) * soften * (1 - foot);
    if (side < 0) {
      float ledge = outerScarp(s, y, height - y, rock, joint);
      // Keep the first courses close to the turf. If they expand too
      // early the apron would be stretched across the tops of blocks.
      float lip = 3.89f * tanhf(.347f * below) + 1.43f * rib * soften;
      float split = .09f + .91f * turnProgress((d - 8.4f) / 15.1f);
      reach = crest + lip + .085f * below + 58 * foot + (1 - foot) * ledge * split;
    } else {
      float notch = tuftField(.075f * s + fold * .64f, .014f * below + rib * .52f);
      float fin = 1 - fabsf(notch + .17f * joint);
      float fan = tuftField(.015f * s + .17f * rock, .0034f * below);
      float split = tuftField(.021f * s - .004f * below, .0204f * below + .006f * s);
      float seam = tuftField(.063f * s - .019f * below, .051f * below + .45f * split);
      float deep = turnProgress(below / 95) * (1 - foot);
      float ravine = tuftField(.012f * s + .26f * fan, .0054f * below + .13f * rib);
      float crown = turnProgress(below / 36);
      float bulge = 5.8f * rib + 8 * ravine + 2.3f * rock + 1.26f * joint + 5.9f * fin * fin;
      reach = crest + 6.4f * tanhf(below * .17f) + below * .094f + foot * 56;
      reach += crown * (7.8f + bulge) + deep * (24 * split + 8 * seam + 8 * ravine - (rim - 94) * .64f);
    }
  }
  // Ease out the tighter bends below the cliff lip. The face follows
  // the large-scale arc as it flares into the river plain.
  P mid = mul(add(add(centerline(s - 17), centerline(s + 17)), mul(centre, 2)), .25f);
  P delta = t3_vec3_sub(mid, centre);
  // A wide bench follows the local tangent at the lip. Rotating
  // straight to the large-scale mountain axis at 9 m can fold the
  // outer strip underneath the verge on a sharp corner.
  if (apron > 0)
    axis += (bearing(s) - axis) * apron * (1 - turnProgress((d - 9) / 29));
  P p = add(centre, add(lateral(axis, side * reach), mul(delta, turnProgress((d - 9) / 48))));
  p.y = y;
  return p;
}
