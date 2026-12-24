// The night number remains the save key. Each cycle has two connected three-night stories.
static const char *chapterName[] = {"The Crown Tax", "The Spin Cycle", "Trial by Pie",
                                    "The Big Dip",   "Cold Launch",    "The Last Grate"};
static const char *postName[][6] = {
    {"Burger Keep", "Glasshouse", "Big Wheel", "Tire Gardens", "Your keep", "The Foundry"},
    {"Sock Shop", "Suds Club", "Spool Mill", "Lost & Found", "Soapbox Fort", "Spin Cycle"},
    {"Post Office", "Ink Pot", "Clock Tower", "The Stand", "Tin Keep", "High Court"},
    {"Cheese Hut", "Grape Press", "Oven", "Pump", "Fort Brie", "The Big Pot"},
    {"Toaster", "Soup Club", "Igloo", "Thermos", "Ice Keep", "Fridge Pad"},
    {"Dish", "Glass Dome", "Solar Farm", "Launch Bay", "Moon Base", "Grate Hall"}};
typedef struct {
  int speaker;
  const char *title, *line1, *line2, *answer, *goal;
} Scene;
static const Scene prologue[] = {
    {KING, "The Crown Tax", "I found this crown in a recycling bin yesterday.",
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
     "Escort witnesses from the Post Office and the Stand to High Court."},
    {TANK, "The Big Dip", "Someone used our dirty fork to jam the pump.",
     "The whole valley is filling up with fondue.",
     "Fizz  /  I can smell the crime from here. Usually that's my job.",
     "Hold the Oven and Pump together for two seconds. Reach the Big Pot."},
    {SCOUT, "Cold Launch", "Whiskers stole the fork and fled to the moon.",
     "Fuse has a rocket. He keeps his lunch in it.",
     "Fuse  /  The light goes out when you shut the door. Probably.",
     "Station squads at the Toaster or Thermos. Fill the heat gauge. Board the fridge."},
    {SKUNK, "The Last Grate", "Whiskers bolted our fork to a giant grater.",
     "He plans to sprinkle the moon over dinner.", "Sir Honks  /  Good thing I packed the emergency plunger.",
     "Capture the Dish and beat three patrols. Stop Whiskers at Grate Hall."}};
static const Scene verdict[] = {
    {BOAR, "One small wrinkle", "You want proof? My receipt is in my trousers.",
     "My trousers are in the municipal washing machine.",
     "Fizz  /  At last. A case of actual money laundering.", "Next stop     /     The Spin Cycle"},
    {DOG, "Exhibit A", "Sir Squeaks pieced the soggy halves together.",
     "One can of pie filling. One very small fork.", "Sir Honks  /  Call that chicken to the stand.",
     "Next stop     /     The High Court"},
    {GOOSE, "The pull tab precedent", "Sir Squeaks testified for six hours. One squeak.",
     "The jury ruled it was a can. The tax is void.", "Baron von Bin  /  May I have my pie back?",
     "Ruffles kept the crown. The Baron got a slice. Nobody washed the fork."},
    {BUG, "Chef Grub spills it", "Whiskers took the fork. He wants more cheese.",
     "He asked me how far away the moon was.", "Buck  /  Find me a pilot. And a very long extension cord.",
     "Next stop     /     The refrigerator launch pad"},
    {BIRD, "Cleared for leftovers", "All aboard. Buck, shut the freezer door.",
     "Sir Honks, quit honking. That's the air supply.",
     "Pip  /  The seat belts are spaghetti. Are we sure about this?", "Next stop     /     The moon"},
    {RAT, "A grate mistake", "One turn of the crank. A billion crumbs.",
     "It's a rock. I've put gravel on everyone's dinner.", "Sir Honks  /  Stand aside. I've unclogged worse.",
     "Honks plugged the crater. The Baron did the dishes. Even the fork."}};
static const char *bulletin[] = {"",
                                 "Pip  /  I found a tax loophole. It's a hole. I buried the tax.",
                                 "Sir Honks  /  The gates are open. Prepare my legal briefs.",
                                 "Mabel  /  One damp sock. Half a receipt. No volunteers.",
                                 "Brutus  /  Two matching socks? That's never happened before.",
                                 "The baker  /  Cheaper to mail myself than take the bus.",
                                 "Sir Squeaks  /  SQUEAK.",
                                 "Buck  /  One witness seated. One chair still suspiciously empty.",
                                 "Sir Honks  /  All rise. Especially the dough.",
                                 "Buck  /  I can hold this end. Someone turn off the other one.",
                                 "Chef Grub  /  Who stopped the cheese? I was poaching an onion.",
                                 "Pip  /  Heating the launch pad. Also my socks.",
                                 "Fuse  /  The fridge is running. Better catch it.",
                                 "Fizz  /  The Dish is picking up orders. Mostly for extra cheese.",
                                 "Whiskers  /  One small step for rat. One giant lunch for me."};
static const char *speakerName(int k) {
  if (g.chapter >= FONDUE && k == opponent(8, 0, g.night))
    return (const char *[]){"Chef Grub", "Captain Fuse", "Admiral Whiskers"}[g.chapter - FONDUE];
  return names[k];
}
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
  if (ch >= FONDUE && !ending)
    relic(ch == LUNA ? GOOSE : KING, 602, 719 + 8 * pulse(2), 190, .25f);
  panel(1280, 466, 1150, 681, GOLD);
  char pageTitle[96];
  snprintf(pageTitle, sizeof pageTitle, "Chapter %d of %d     /     Night %d     /     %s", ch + 1, CHAPTERS,
           g.night + 1, speakerName(k));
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
  prompt(!ending      ? "{order}   Take command"
         : ch == LUNA ? "{order}   Play again"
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
  static const char *expedition[][6] = {
      {"A fork! Check it for fingerprints.", "Pass the crackers. All of them.", "Finally, a raft.",
       "I'll dip anything once.", "That is a very aggressive napkin.", "Shake before evacuating."},
      {"Perfect for jump-starting the toaster.", "I call the crisper drawer.", "It's frozen to my tongue.",
       "Pre-flight fuel. For the pilot.", "My new space helmet has a point.",
       "This is technically a rocket."},
      {"Keep that away from the moon.", "A flying saucer. Tiny passengers.", "One small bite for me.",
       "The cup just floated off.", "Now the moon has a spare crater.", "Do NOT open that indoors."}};
  if (g.chapter >= FONDUE)
    return expedition[g.chapter - FONDUE][prize];
  return g.chapter == COURT     ? trial[prize]
         : g.chapter == LAUNDRY ? laundry[prize]
                                : banter[g.attacker][prize];
}
