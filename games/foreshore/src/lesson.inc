// Every exercise waits for its first input. The rider can study the
// actual bend or the oncoming headlights for as long as they like.
static void lessonCard(void) {
  if (practice.state == READY_TO_RACE) {
    fade(0, 0, 1339, 1080, C(0x080d1ff8), C(0x080c1a00), false);
    ribbon(86, 174, 276);
    textLeft(heavy, "THREE FOR THREE", 83, 254, 42, 3, AQUA);
    textLeft(heavy, "READY TO RACE", 77, 362, 102, -3, CW_WHITE);
    textLeft(sans, "Draft, pass and slide all the way to the harbour.", 91, 464, 35, 0, CREAM);
    slash(85, 573, 391, 81, ORANGE);
    prompt("{tuck}    Race Open", 288, 588, 39);
    action("{slide}   Practise again          {back}   Title", 91, 743, 34);
    return;
  }
  int lesson = practice.lesson;
  const char *title[] = {"", "FIND THE DRAFT", "PASS ON THE LEFT", "SLIDE AND RELEASE"};
  const char *correct[] = {"", "IN THE DRAFT", "CLEAR OF TRAFFIC", "CLEAN EXIT"};
  const char *advice[] = {"",
                          "Use a shorter turn to stay on the road.",
                          "Wait for the cyan bar before releasing.",
                          "Release the slide as soon as the bar turns cyan.",
                          "Keep holding tuck as you release the slide.",
                          "Cross the centre line before the headlights reach you.",
                          "Tuck directly behind the blue rider."};
  bool good = practice.state == PASSED, bad = practice.state == RESETTING;
  fade(0, 0, 1920, 266, C(0x080c1ab6), C(0x080c1900), true);
  char name[42];
  snprintf(name, sizeof name, "PRACTICE      %d / 3", lesson);
  textLeft(heavy, name, 67, 69, 27, 4, AQUA);
  textLeft(heavy, title[lesson], 61, 140, 65, -1, CREAM);
  for (int k = 1; k <= 3; k++)
    slash(65 + (k - 1) * 103, 194, 94, 7,
          k < lesson || (k == lesson && good) ? AQUA
          : k == lesson                       ? ORANGE
                                              : C(0xffedcf60));
  action("{back}    Title", 1612, 46, 33);
  label(heavy, lesson == LESSON_SLIDE ? "1/3 SPEED" : "1/2 SPEED", 1689, 120, 24, 2, AQUA);
  fade(0, 745, 1920, 335, C(0x080b1600), C(0x080b16c9), true);
  if (good || bad) {
    slash(511, 854, 882, 74, good ? C(0x0c4551ed) : C(0x77261ce8));
    label(heavy, good ? correct[lesson] : "TRY AGAIN", 958, 890, 43, 3, CW_WHITE);
    if (bad) {
      label(sans, advice[practice.fault], 960, 991, 35, 0, CREAM);
      pressure(1 - practice.delay / 81.f, 652, 939, 615, ORANGE);
    }
    return;
  }
  const char *cue;
  float fill = 0;
  cw_color tint = ORANGE;
  if (practice.neutral) {
    cue = "Release the buttons and centre the stick";
  } else if (lesson == LESSON_DRAFT) {
    if (g.tow < .15f && g.rivalX - g.x > .95f)
      cue = "Carve {right} behind the blue rider";
    else if (g.tow < .15f && g.x - g.rivalX > .95f)
      cue = "Carve {left} behind the blue rider";
    else
      cue = "Hold {tuck} behind the blue rider";
    fill = g.drafting / 54.f;
    tint = AQUA;
  } else if (lesson == LESSON_CAR) {
    bool left = g.x > .539f;
    cue = left           ? "Carve {left} until you reach the centre line"
          : g.x < -2.18f ? "Carve {right} away from the shoulder"
                         : "Straighten up and let the car pass";
    fill = (56 - traffic(2, g.ticks) + g.s) / 58.f;
    if (!left)
      tint = AQUA;
  } else if (canRelease(&g)) {
    cue = "Release {slide} now and hold {tuck}";
    fill = (45 - g.drift) / 33.f;
    tint = AQUA;
  } else {
    cue = "Hold {right} and {slide} into the turn";
    fill = g.drift / 12.f;
  }
  slash(408, 883, 1087, 94, INK);
  prompt(cue, 960, 907, 38);
  pressure(fill, 443, 983, 1034, tint);
  if (lensNotice)
    label(heavy, lensName[camera], 1744, 916, 30, 1, CREAM);
}
