/* rainfield's sound, all synthesised at load (no recordings).
 *   effects  a stone thud for a raise, a gritty scrape for a carve, a soft burst of rain for a cloud, a hiss rising
 *            into a warm bell for a boil, a crackle for a scorch, a low boom for a breaker, a glassy shimmer for a
 *            frost, a dry tick to move and a click to turn, a bell a lake (higher with more lakes), a deep drone
 *            under a coming tremor and a long rumble when the ground settles
 *   rain     a filtered hiss on a loop, as loud as the rain is heavy
 *   music    a slow dusk piece: open fifths on a soft pad, a plucked line over them, 60 beats a minute */
#include "sound.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "cartwheel/audio.h"
#include "cartwheel/shell.h"

#define RATE 44100
#define PI2 6.283185307f
enum { S_MOVE, S_TURN, S_THUD, S_SCRAPE, S_CLOUD, S_HISS, S_CRACKLE, S_BOOM, S_SHIMMER, S_DRONE, S_RUMBLE, S_LEVEL, S_CALM, S_OVER, S_BELL,
       S_DROP, S_MENU, S_COUNT };
static cw_sound snd[S_COUNT], rain_loop, pad_note, pluck, bass;
static cw_voice rain_voice = { 0 };
static bool have_rain_voice;
static float *pcm;
static uint32_t rng = 99;
static float nz(void) { rng = rng * 1664525u + 1013904223u; return (float)(rng >> 8) / 8388608.0f - 1.0f; }
static cw_sound make(int n) { return cw_sound_from_pcm(pcm, n, 1, RATE, NULL); }
static int clear(float secs) { int n = (int)(secs * RATE); memset(pcm, 0, sizeof(float) * (size_t)n); return n; }

static void bell(int n, float hz, float gain, float decay) {
  static const float ratio[] = { 1.0f, 2.01f, 3.0f, 4.2f }, amp[] = { 1.0f, 0.4f, 0.18f, 0.08f };
  for (int p = 0; p < 4; p++)
    for (int i = 0; i < n; i++) {
      float t = (float)i / RATE;
      pcm[i] += sinf(PI2 * hz * ratio[p] * t) * amp[p] * expf(-t * decay * (1 + (float)p * 0.7f)) * gain * (i < 60 ? (float)i / 60 : 1);
    }
}

void rf_sound_init(void) {
  pcm = calloc(RATE * 6, sizeof(float));
  int n;
  /* move: a dry tick */
  n = clear(0.04f);
  for (int i = 0; i < n; i++) { float t = (float)i / RATE; pcm[i] = (nz() * 0.4f + sinf(PI2 * 1400 * t)) * expf(-t * 160) * 0.18f; }
  snd[S_MOVE] = make(n);
  /* turn: a stone click, two taps */
  n = clear(0.09f);
  for (int i = 0; i < n; i++) {
    float t = (float)i / RATE, t2 = t - 0.035f;
    pcm[i] = sinf(PI2 * 900 * t) * expf(-t * 120) * 0.2f + (t2 > 0 ? sinf(PI2 * 1250 * t2) * expf(-t2 * 120) * 0.16f : 0);
  }
  snd[S_TURN] = make(n);
  /* thud: stone set down */
  n = clear(0.35f);
  { float lp = 0;
    for (int i = 0; i < n; i++) { float t = (float)i / RATE; lp += (nz() - lp) * 0.04f;
      pcm[i] = (sinf(PI2 * 70 * t * (1 + 0.6f * expf(-t * 25))) * 0.8f + lp * 2.2f) * expf(-t * 13) * 0.45f; } }
  snd[S_THUD] = make(n);
  /* scrape: gritty, falling */
  n = clear(0.4f);
  { float lp = 0, hp = 0;
    for (int i = 0; i < n; i++) { float t = (float)i / RATE; float x = nz(); lp += (x - lp) * 0.25f; hp = x - lp;
      pcm[i] = (hp * 0.5f * (0.5f + 0.5f * sinf(PI2 * 38 * t)) + sinf(PI2 * (220 - 160 * t) * t) * 0.3f) * expf(-t * 6) * 0.35f; } }
  snd[S_SCRAPE] = make(n);
  /* cloud: a soft burst of rain */
  n = clear(0.9f);
  { float lp = 0;
    for (int i = 0; i < n; i++) { float t = (float)i / RATE; lp += (nz() - lp) * 0.3f;
      float env = (t < 0.05f ? t / 0.05f : expf(-(t - 0.05f) * 3.5f));
      pcm[i] = lp * env * 0.35f + (nz() > 0.996f ? 0.25f * expf(-t * 2) : 0); } }
  snd[S_CLOUD] = make(n);
  /* hiss: steam rising into a warm bell */
  n = clear(2.4f);
  { float lp = 0;
    for (int i = 0; i < n; i++) { float t = (float)i / RATE; float x = nz(); lp += (x - lp) * (0.2f + 0.5f * fminf(1, t));
      float env = t < 0.3f ? t / 0.3f : expf(-(t - 0.3f) * 1.4f);
      pcm[i] = (x - lp) * env * 0.3f; } }
  bell(n, 523.25f, 0.12f, 1.2f), bell(n, 783.99f, 0.08f, 1.3f);
  snd[S_HISS] = make(n);
  /* crackle */
  n = clear(0.8f);
  for (int i = 0; i < n; i++) { float t = (float)i / RATE; if (nz() > 0.985f - 0.02f * expf(-t * 3)) pcm[i] = nz() * 0.6f * expf(-t * 4); }
  { float lp = 0; for (int i = 0; i < n; i++) lp += (pcm[i] - lp) * 0.5f, pcm[i] = lp; }
  snd[S_CRACKLE] = make(n);
  /* boom */
  n = clear(1.2f);
  { float lp = 0;
    for (int i = 0; i < n; i++) { float t = (float)i / RATE; lp += (nz() - lp) * 0.02f;
      pcm[i] = (sinf(PI2 * 48 * t * (1 + 1.5f * expf(-t * 12))) * 0.7f + lp * 4) * expf(-t * 4) * 0.5f; } }
  snd[S_BOOM] = make(n);
  /* shimmer: glass */
  n = clear(1.6f);
  for (int k = 0; k < 14; k++) {
    float hz = 1800 + 2600 * (nz() * 0.5f + 0.5f), at = (nz() * 0.5f + 0.5f) * 0.4f;
    for (int i = (int)(at * RATE); i < n; i++) { float t = (float)i / RATE - at; pcm[i] += sinf(PI2 * hz * t) * expf(-t * 4) * 0.03f; }
  }
  snd[S_SHIMMER] = make(n);
  /* drone under a coming tremor (two seconds, played again while it lasts) */
  n = clear(2.0f);
  { float lp = 0;
    for (int i = 0; i < n; i++) { float t = (float)i / RATE; lp += (nz() - lp) * 0.01f;
      float env = sinf(3.14159f * t / 2.0f);
      pcm[i] = (sinf(PI2 * 41 * t) * 0.5f + sinf(PI2 * 61.5f * t) * 0.25f + lp * 3) * env * 0.35f; } }
  snd[S_DRONE] = make(n);
  /* rumble: the ground settling */
  n = clear(2.6f);
  { float lp = 0, lp2 = 0;
    for (int i = 0; i < n; i++) { float t = (float)i / RATE; lp += (nz() - lp) * 0.015f, lp2 += (lp - lp2) * 0.05f;
      float env = t < 0.2f ? t / 0.2f : expf(-(t - 0.2f) * 1.2f);
      pcm[i] = (lp2 * 9 + sinf(PI2 * 33 * t) * 0.4f) * env * 0.5f; } }
  snd[S_RUMBLE] = make(n);
  /* level: a rising open chord */
  n = clear(2.0f);
  { static const float notes[] = { 392.0f, 587.33f, 783.99f, 1174.66f };
    for (int k = 0; k < 4; k++) {
      int off = (int)((float)k * 0.12f * RATE);
      for (int i = off; i < n; i++) { float t = (float)(i - off) / RATE; pcm[i] += sinf(PI2 * notes[k] * t) * expf(-t * 1.6f) * 0.1f * (i - off < 200 ? (float)(i - off) / 200 : 1); } } }
  snd[S_LEVEL] = make(n);
  /* calm: a long wind sweep */
  n = clear(2.4f);
  { float lp = 0;
    for (int i = 0; i < n; i++) { float t = (float)i / RATE, k = t / 2.4f; lp += (nz() - lp) * (0.02f + 0.2f * sinf(3.14159f * k));
      pcm[i] = lp * sinf(3.14159f * k) * 0.6f; } }
  bell(n, 659.25f, 0.06f, 0.9f);
  snd[S_CALM] = make(n);
  /* over: three falling soft tones */
  n = clear(2.6f);
  { static const float notes[] = { 587.33f, 493.88f, 392.0f };
    for (int k = 0; k < 3; k++) {
      int off = (int)((float)k * 0.45f * RATE);
      for (int i = off; i < n; i++) { float t = (float)(i - off) / RATE; pcm[i] += sinf(PI2 * notes[k] * t) * expf(-t * 1.5f) * 0.14f * (i - off < 300 ? (float)(i - off) / 300 : 1); } } }
  snd[S_OVER] = make(n);
  /* a lake's bell (pitched by the count) */
  n = clear(1.4f);
  bell(n, 880.0f, 0.12f, 2.2f);
  snd[S_BELL] = make(n);
  /* drop: a short air whoosh */
  n = clear(0.25f);
  { float lp = 0; for (int i = 0; i < n; i++) { float t = (float)i / RATE; lp += (nz() - lp) * (0.05f + t); pcm[i] = lp * sinf(3.14159f * t / 0.25f) * 0.25f; } }
  snd[S_DROP] = make(n);
  /* the menus: a soft wooden tap */
  n = clear(0.06f);
  for (int i = 0; i < n; i++) { float t = (float)i / RATE; pcm[i] = sinf(PI2 * 660 * t) * expf(-t * 90) * 0.25f; }
  snd[S_MENU] = make(n);
  /* the rain loop: four seconds of pink-ish noise, the ends crossfaded */
  n = clear(4.0f);
  { float b0 = 0, b1 = 0, b2 = 0;
    for (int i = 0; i < n; i++) { float w = nz(); b0 = 0.99f * b0 + w * 0.05f, b1 = 0.96f * b1 + w * 0.1f, b2 = 0.6f * b2 + w * 0.2f;
      pcm[i] = (b0 + b1 + b2) * 0.25f + (nz() > 0.9993f ? nz() * 0.3f : 0); }
    int fade = RATE / 4;
    for (int i = 0; i < fade; i++) { float k = (float)i / fade; pcm[i] = pcm[i] * k + pcm[n - fade + i] * (1 - k); }
    n -= fade; }
  rain_loop = make(n);
  /* the music's instruments at one pitch each: a pad (A3), a pluck (A4), a bass (A1) */
  n = clear(4.0f);
  for (int h = 1; h <= 5; h++)
    for (int i = 0; i < n; i++) { float t = (float)i / RATE; float env = fminf(1, t / 0.8f) * (t > 3.0f ? (4.0f - t) : 1);
      pcm[i] += sinf(PI2 * 220 * (float)h * t + 0.3f * sinf(PI2 * 0.4f * t)) * 0.12f / (float)(h * h) * env; }
  pad_note = make(n);
  n = clear(1.6f);
  bell(n, 440, 0.16f, 3.0f);
  pluck = make(n);
  n = clear(2.0f);
  for (int i = 0; i < n; i++) { float t = (float)i / RATE; pcm[i] = (sinf(PI2 * 55 * t) + 0.3f * sinf(PI2 * 110 * t)) * expf(-t * 1.2f) * 0.3f * fminf(1, t * 50); }
  bass = make(n);
}

static void play(int s, float vol, float pitch) {
  cw_audio_play(snd[s], &(cw_play_desc){ .bus = cw_shell_sfx_bus(), .volume = vol, .pitch = pitch > 0 ? pitch : 1 });
}

void rf_sound_menu(void) { play(S_MENU, 0.6f, 1); }

void rf_sound_events(const rf_game *g) {
  for (int i = 0; i < g->nev; i++) {
    const rf_event *e = &g->ev[i];
    switch (e->kind) {
    case RF_EV_MOVE: play(S_MOVE, 0.5f, 1); break;
    case RF_EV_BUMP: play(S_MOVE, 0.3f, 0.7f); break;
    case RF_EV_ROTATE: play(S_TURN, 0.6f, 1); break;
    case RF_EV_DROP: play(S_DROP, 0.5f, 1); break;
    case RF_EV_RAISE: play(S_THUD, 0.8f, 1); break;
    case RF_EV_REPAIR: play(S_BELL, 0.5f, 1.5f); break;
    case RF_EV_CARVE: play(S_SCRAPE, 0.8f, 1); break;
    case RF_EV_CLOUD: play(S_CLOUD, 0.9f, 1); break;
    case RF_EV_BOIL: play(S_HISS, 0.9f, 1); break;
    case RF_EV_SCORCH: play(S_CRACKLE, 0.8f, 1); break;
    case RF_EV_BREAK: play(S_BOOM, 0.9f, 1); break;
    case RF_EV_FREEZE: play(S_SHIMMER, 0.9f, 1); break;
    case RF_EV_MELT: play(S_SHIMMER, 0.5f, 0.7f); break;
    case RF_EV_WARN: play(S_DRONE, 0.8f, 1); break;
    case RF_EV_SETTLE: play(S_RUMBLE, 1.0f, 1); break;
    case RF_EV_LEVEL: play(S_LEVEL, 0.8f, 1); break;
    case RF_EV_CALM: play(S_CALM, 0.9f, 1); break;
    case RF_EV_CALM_EARNED: play(S_LEVEL, 0.6f, 1.5f); break;
    case RF_EV_OVER: play(S_OVER, 0.9f, 1); break;
    case RF_EV_LAKES: if (e->amount > 0) play(S_BELL, 0.45f, powf(2.0f, (float)((int)e->amount - 1) * 2 / 12.0f)); break;
    case RF_EV_LILY: play(S_BELL, 0.6f, 1.335f); break;
    case RF_EV_AURORA: play(S_LEVEL, 0.7f, 0.75f); break;
    default: break;
    }
  }
  /* the drone again every two seconds while the tremor is coming */
  if (g->warn_t > 0 && g->warn_t % 120 == 0 && g->warn_t != RF_WARN_TICKS) play(S_DRONE, 0.8f, 1);
}

/* ── rain and music ──────────────────────────────────────────────────── */
static struct { bool on; int64_t next; int step; uint32_t r; } M = { false, -1, 0, 5 };

void rf_sound_music(bool on) {
  M.on = on;
  if (on && M.next < 0) M.next = cw_audio_mixed_frames() + RATE / 5, M.step = 0;
  if (!on) M.next = -1;
}

void rf_sound_update(float rain) {
  /* rain */
  if (!have_rain_voice && rain > 0.01f) {
    rain_voice = cw_audio_play(rain_loop, &(cw_play_desc){ .bus = cw_shell_sfx_bus(), .volume = 0.001f, .loop = true });
    have_rain_voice = true;
  }
  if (have_rain_voice) cw_voice_set_volume(rain_voice, rain * 0.5f);
  /* the music, scheduled a beat ahead on the mixer's clock: eight bars of two beats each round A minor's open fifths */
  if (!M.on || M.next < 0 || !cw_audio_sample_rate()) return;
  int64_t now = cw_audio_mixed_frames();
  int sr = cw_audio_sample_rate();
  static const int ROOT[8] = { 0, -4, 3, -2, 0, -4, 5, -5 };
  static const int SCALE[7] = { 0, 3, 5, 7, 10, 12, 15 };
  cw_bus bus = cw_shell_music_bus();
  while (M.next < now + sr / 2) {
    int64_t at = M.next;
    int s = M.step, bar = (s / 8) % 8;
    if (s % 8 == 0) {
      cw_audio_play(pad_note, &(cw_play_desc){ .bus = bus, .volume = 0.45f, .pitch = powf(2.0f, (float)ROOT[bar] / 12.0f), .start_frame = at });
      cw_audio_play(pad_note, &(cw_play_desc){ .bus = bus, .volume = 0.32f, .pitch = powf(2.0f, (float)(ROOT[bar] + 7) / 12.0f), .start_frame = at });
      cw_audio_play(bass, &(cw_play_desc){ .bus = bus, .volume = 0.45f, .pitch = powf(2.0f, (float)ROOT[bar] / 12.0f), .start_frame = at });
    }
    M.r = M.r * 1664525u + 1013904223u;
    if ((s % 2 == 0 && ((M.r >> 9) & 3) != 0) || ((M.r >> 13) & 7) == 0) {
      int semi = ROOT[bar] + SCALE[(M.r >> 16) % 7];
      cw_audio_play(pluck, &(cw_play_desc){ .bus = bus, .volume = 0.16f + 0.06f * (float)((M.r >> 4) & 1), .pitch = powf(2.0f, (float)semi / 12.0f), .start_frame = at });
    }
    M.step++;
    M.next += sr / 4; /* an eighth at 120 eighths a minute: a quarter at 60 */
  }
}
