// The night number remains the save key. Every three nights tell one complete case.
static const char *chapterName[] = {"The Crown Tax", "The Spin Cycle", "Trial by Pie"};
static const char *postName[][6] = {
    {"Burger Keep", "Glasshouse", "Big Wheel", "Tire Gardens", "Your keep", "The Foundry"},
    {"Sock Shop", "Suds Club", "Spool Mill", "Lost & Found", "Soapbox Fort", "Spin Cycle"},
    {"Post Office", "Ink Pot", "Clock Tower", "The Stand", "Tin Keep", "High Court"}};
typedef struct {
  int speaker;
  const char *title, *line1, *line2, *answer, *goal;
} Scene;
static const Scene prologue[] = {{KING, "The Crown Tax", "I found this crown in a recycling bin yesterday.",
                                  "The Baron says I owe six years of crown tax.",
                                  "Sir Honks  /  I practice law. Mostly on clogged drains.",
                                  "Hold three outposts for 15 seconds. Confront the Baron at the Foundry."},
                                 {MEDIC, "The Spin Cycle", "The Baron's receipt went through the wash.",
                                  "Each half dried onto a different striped sock.",
                                  "Brutus  /  Find both socks. Then we play fetch. My rules.",
                                  "Capture the Sock Shop and Lost & Found. Meet Brutus at the washer."},
                                 {GOOSE, "Trial by Pie", "It says PIE FILLING. We need two witnesses.",
                                  "Fetch the baker and Sir Squeaks. I'll stall the judge.",
                                  "Ruffles  /  Please tell me you didn't put the plunger on the judge.",
                                  "Escort witnesses from the Post Office and the Stand to High Court."}};
static const Scene verdict[] = {
    {BOAR, "One small wrinkle", "You want proof? My receipt is in my trousers.",
     "My trousers are in the municipal washing machine.",
     "Fizz  /  At last. A case of actual money laundering.", "Next stop     /     The Spin Cycle"},
    {DOG, "Exhibit A", "Sir Squeaks pieced the soggy halves together.",
     "One can of pie filling. One very small fork.", "Sir Honks  /  Call that chicken to the stand.",
     "Next stop     /     The High Court"},
    {GOOSE, "The pull tab precedent", "Sir Squeaks testified for six hours. One squeak.",
     "The jury ruled it was a can. The tax is void.", "Baron von Bin  /  May I have my pie back?",
     "Ruffles kept the crown. The Baron got a slice. Nobody washed the fork."}};
static const char *bulletin[] = {"",
                                 "Pip  /  I found a tax loophole. It's a hole. I buried the tax.",
                                 "Sir Honks  /  The gates are open. Prepare my legal briefs.",
                                 "Mabel  /  One damp sock. Half a receipt. No volunteers.",
                                 "Brutus  /  Two matching socks? That's never happened before.",
                                 "The baker  /  Cheaper to mail myself than take the bus.",
                                 "Sir Squeaks  /  SQUEAK.",
                                 "Buck  /  One witness seated. One chair still suspiciously empty.",
                                 "Sir Honks  /  All rise. Especially the dough."};
static void sceneCard(bool ending) {
  int ch = g.chapter;
  const Scene *s = (ending ? verdict : prologue) + ch;
  int k = s->speaker;
  sprite(maps[ch], 960, 540, 1920, 1080, 0, C(0xb8a6caff));
  rect(960, 540, 1920, 1080, 0, C(0x10092055));
  halo(429, 527, 1080, alpha(GOLD, .78f));
  sparks(34, 975);
  mirrored = k >= RAT;
  actor(k, 370, 535 + 8 * sinf(clock_s() * 2), 635, .017f * sinf(clock_s() * 3), CW_WHITE, false);
  mirrored = false;
  if (k == DOG || ch == COURT)
    relic(DOG, 617, 730 + 12 * pulse(2), 200, -.35f + .1f * sinf(clock_s() * 4));
  panel(1280, 466, 1150, 681, GOLD);
  char pageTitle[96];
  snprintf(pageTitle, sizeof pageTitle, "Chapter %d of 3     /     Night %d     /     %s", ch + 1,
           g.night + 1, names[k]);
  txt(pageTitle, 1280, 211, 31, MINT);
  heading(s->title, 1280, 308, 60);
  line(821, 376, 1739, 376, 2, alpha(GOLD, .65f));
  txt(s->line1, 1280, 456, 36, CREAM);
  txt(s->line2, 1280, 518, 36, CREAM);
  txt(s->answer, 1280, 642, 30, GOLD);
  if (ending) {
    snprintf(pageTitle, sizeof pageTitle, "%d battles won     /     %d counters", g.clashes, g.parries);
    txt(pageTitle, 1280, 733, 27, MINT);
  }
  panel(960, 938, 1690, 176, GOLD);
  txt(s->goal, 960, 904, 33, CREAM);
  prompt(!ending       ? "{order}   Take command"
         : ch == COURT ? "{order}   Replay on a harder night"
                       : "{order}   Next chapter",
         960, 953, 32);
}

// Each item gets a different sales pitch as the case progresses.
static const char *pitch(int prize) {
  static const char *laundry[] = {
      "For fishing socks out of the drum.",    "Wash separately. Last time it ate a button.",
      "This was a large before the hot wash.", "Finally, a dark load I can drink.",
      "That explains the holes in my pants.",  "Shake well. Stand back. Inform the neighbours."};
  static const char *trial[] = {"I call my four sharpest witnesses.",
                                "The defence rests. Mostly on my head.",
                                "The jury would like to order another exhibit.",
                                "Your Honour, the bailiff is asleep again.",
                                "I object! That was my good lid!",
                                "Permission to approach the punch bowl?"};
  return g.chapter == COURT     ? trial[prize]
         : g.chapter == LAUNDRY ? laundry[prize]
                                : banter[g.attacker][prize];
}
