// A headland bends around a city. The exposed shoulder narrows to
// a ledge on the two dives, while the inside opens into high meadows.
enum { TOWN_X = 730, TOWN_Z = -220, TOWN_Y = -1520, TOWN_SPAN = 3900 };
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
  return bench + (lip - bench) * fmaxf(exposed, breakaway);
}
static float crownSod(float s, int side, float d) {
  float rim = crownWidth(s, side);
  return turnProgress(.68f + (rim - d) * .21f);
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
    float notch = tuftField(.075f * s + fold * .64f, .014f * below + rib * .52f);
    float fin = 1 - fabsf(notch + .17f * joint);
    float fan = tuftField(.015f * s + .17f * rock, .0034f * below);
    float strata = tuftField(.033f * s + .011f * below, .062f * below + .14f * rock);
    float span = height - TOWN_Y;
    // Across the steep inland faces the samples are far apart. Keep
    // successive beds in order even in a near-vertical gully.
    float fall = side > 0 ? 2.67f + .32f * tuftField(.021f * s, 4.17f) : 2.46f + .6f * rib + .27f * rock;
    float wall = below * tanhf(.39f * below) * fall / fmaxf(1, span);
    float foot = turnProgress((d - 152) / 568);
    float depth = (wall + foot) / (1 + wall);
    y -= depth * span;
    y += (2.4f * rock + 1.21f * joint) * soften * (1 - foot);
    reach = crest + 5.7f * tanhf(below * .18f) + below * .073f +
            soften * (9.8f * rib + 3.15f * rock + 1.1f * joint) + foot * 42;
    reach += soften * (1 - foot) * (6.9f * fin * fin + .79f * strata + 8.f * fan + 4.24f);
    // Break up the curtain below the inland meadows. The outer
    // wall recedes in stages into gullies beneath the overhangs.
    if (side > 0) {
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
  P p = add(centre, add(lateral(axis, side * reach), mul(delta, turnProgress((d - 9) / 48))));
  p.y = y;
  return p;
}
