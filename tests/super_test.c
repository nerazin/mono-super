/* Mono Track SUPER, loaded from the built bundle like a host. What the comparison with the firmware cannot see (it takes
 * the plug-in's block words as given): which track a note, a parameter and a state reach, and where its sound comes out.
 * usage: super_test "build/Mono Super.clap"
 *  - twenty-three plug-ins; SUPER's parameters (six tracks' and its own) with unique ids, the track in each name; its own
 *    all automatable, which is what Bitwig lists; no remote page holds a hidden one
 *  - a note plays the track of its channel, 1-6, and no other channel plays
 *  - the auto track channel, 1 unless set: its notes play the track shown, before that channel's own track; off, they
 *    do not; a note-off goes to the track its note-on went to, whatever is shown by then
 *  - OUT AB/CD/EF put a track on those outputs; 6xMONO puts track n alone on output n
 *  - NEIBOR: an FX machine hears the track before it, on track 4 track 3 (the other DSP sends it) and on track 1
 *    track 3 as well (its own DSP's last); nothing hears track 6
 *  - INP A+B: an FX machine passes the plug-in's input with no note
 *  - MACHINE renames a track's SYN knobs, sets them to the machine's defaults and tells the host
 *  - a parameter event reaches its own track only, and reads back
 *  - state: round trip to the same bytes and the same sound; a cut, a wrong and a single track's state refused;
 *    0.24.0's, with no auto track channel, loads with it off
 *  - the kit memory and SysEx: a kit's dump goes into the memory and comes back byte for byte; LOAD KIT puts it into the
 *    parameters (machines, pages, levels, routing, KIT ASSIGN, KIT > TRIG, TRIG POS, MULTI TRIG, MULTI ENV) and the host
 *    is told; a machine not built here loads as an empty track and goes back out as it came; SAVE KIT writes only what a
 *    parameter says otherwise; a wrong checksum, length or version is refused; the state keeps the memory, and a state
 *    of before loads with none
 *  - a pattern's SysEx dump: a cleared pattern asked for; one made with trigs, pitches, a lock, a transpose, swing and a
 *    kit goes in, comes back byte for byte (the MIDI tracks' part with it), plays, and brings its kit when it begins;
 *    versions 2 to 5 are upgraded, unsupported versions and a wrong checksum refused; the state keeps the patterns' kits and images
 *  - input, note and automation timing, reset, host buffer sizes and latency at 44.1, 48 and 96 kHz
 *  - fractional swing with MIDI clock present, pitch transfers across reset and RINGMOD assignment timing
 *  - its own parameters' texts round trip */
#include <clap/clap.h>
#include "settings.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/mono_six_sysex.h"   /* to make a dump and to open one: the packing itself is checked against the unit's */

#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); exit(1); } } while (0)
enum { NPARAM = 81, TRACKS = 6, STRIDE = 256, OWN = TRACKS * STRIDE, MACHINE = 0, OUT_AB, OUT_CD, OUT_EF, INPUT, PER, ROUTING = TRACKS * PER, EDIT, AUTO,
       MULTI_CH, MULTI_MODE, SPLIT_KEY, SPLIT_TRACK, MENV_ATK, MENV_DEC, MENV_SUS, MENV_REL, POLY, TRIG_POS, PORTA = TRIG_POS + TRACKS, LEGATO = PORTA + TRACKS, MUTE = LEGATO + 3 * TRACKS, PAT_BANK = MUTE + TRACKS, PAT_NUMBER, PAT_NOW, PAT_LINK,
       TR, TR_TRACK = TR + 1, TR_SCALE = TR_TRACK + TRACKS, TR_KEY = TR_SCALE + TRACKS,
       JOY = TR_KEY + TRACKS, JOY_PER = 26, SWING = JOY + JOY_PER * TRACKS,
       ARP, ARP_PER = 9, OWNED = ARP + ARP_PER * TRACKS,   /* a track's: MODE, SPD, PLAY, OJMP, RNGE, LEN, TRIG AMP, FILT, LFO */   /* a track's: R, L, U, D x two rows x PAGE, DEST, ADD, then MIRR R/L, U/D */
       SCENE = 20 + 16 * TRACKS + ARP_PER * TRACKS + 16 * TRACKS,   /* a pattern's record: settings, swing masks, slide masks, arpeggiators, rhythm tracks */
       HEAD = 8 + 8 * OWNED + 2 + 128 * SCENE,   /* the parameters, the record's size, the records */
       AMP_DEC = 10, AMP_REL = 11, AMP_VOL = 13, AMP_PORT = 15, LEVEL = 56, BEND = 59, LOCK_END = 65, BANK = 78, PAT_CHANGE = 79, NUMBER = 80, FRAMES = 22050 };
enum { SAW = 2, PULS = 3, THRU = 8, FLANGER = 14, VO6 = 15, SID = 16, WAVE = 17, BBOX = 18, DDRW = 19, DENS = 20 };
#define T(t, id) ((t) * STRIDE + (id))
#define O(t, k) (OWN + (t) * PER + (k))

typedef union { clap_event_header_t h; clap_event_param_mod_t mod; clap_event_param_value_t v; clap_event_note_t n; clap_event_midi_t m; clap_event_midi_sysex_t x; clap_event_transport_t tr; } Event;
typedef struct { clap_input_events_t api; Event v[64]; uint32_t n; } Events;
static uint32_t ev_size(const clap_input_events_t *e) { return ((const Events *)e->ctx)->n; }
static const clap_event_header_t *ev_get(const clap_input_events_t *e, uint32_t i) { return &((const Events *)e->ctx)->v[i].h; }
static int callbacks, info_rescans;
static void c_rescan(const clap_host_t *h, clap_param_rescan_flags f) { (void)h; info_rescans += (f & CLAP_PARAM_RESCAN_INFO) != 0; }
static void c_clear(const clap_host_t *h, clap_id i, clap_param_clear_flags f) { (void)h; (void)i; (void)f; }
static void host_cb(const clap_host_t *h) { (void)h; }
static const clap_host_params_t c_params = {c_rescan, c_clear, host_cb};
static const void *c_ext(const clap_host_t *h, const char *id) { (void)h; return !strcmp(id, CLAP_EXT_PARAMS) ? &c_params : NULL; }
static void c_callback(const clap_host_t *h) { (void)h; ++callbacks; }
static const clap_host_t host = {CLAP_VERSION_INIT, NULL, "test", "", "", "1", c_ext, host_cb, host_cb, c_callback};
static const clap_plugin_factory_t *factory;

typedef struct { uint8_t *data; uint64_t size, pos, cap; } Buffer;
static int64_t buf_write(const clap_ostream_t *s, const void *p, uint64_t n) {
   Buffer *b = s->ctx;
   if (b->size + n > b->cap) { b->cap = 2 * (b->size + n); b->data = realloc(b->data, b->cap); }
   memcpy(b->data + b->size, p, n);
   b->size += n;
   return (int64_t)n;
}
static int64_t buf_read(const clap_istream_t *s, void *p, uint64_t n) { Buffer *b = s->ctx; if (n > b->size - b->pos) n = b->size - b->pos; memcpy(p, b->data + b->pos, n); b->pos += n; return (int64_t)n; }

static const clap_plugin_t *create(double rate) {
   const clap_plugin_t *p = factory->create_plugin(factory, &host, MT_CLAP_ID);
   CHECK(p && p->init(p) && p->activate(p, rate, 1, 4096), "create");
   return p;
}
static void done(const clap_plugin_t *p) { p->deactivate(p); p->destroy(p); }
static void set(const clap_plugin_t *p, int id, double v) {
   const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   ev.v[ev.n++].v = (clap_event_param_value_t){{sizeof ev.v[0].v, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, (clap_id)id, NULL, -1, -1, -1, -1, v};
   params->flush(p, &ev.api, NULL);
   if (callbacks) { callbacks = 0; p->on_main_thread(p); }
}
static double get(const clap_plugin_t *p, int id) {
   const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
   double v = -1;
   CHECK(params->get_value(p, (clap_id)id, &v), "get %d", id);
   return v;
}
/* FRAMES frames: a note on `channel` from frame 64 (none for key -1), noise at the input if asked. out: six channels, A-F. */
static float out[6][FRAMES];
static int playing;   /* the transport runs, from beat 0 at each render */
static int idleLane;   /* send a value and modulation to a dormant set of controls */
static int vol_locks;   /* load_notes locks VOL at 10 on step 1 and at 120 on step 4 */
typedef struct { int frame, id, value; } Change;   /* at 64-frame boundaries, ending with frame -1 */
static void render_changes(const clap_plugin_t *p, int channel, int key, int noise, const Change *change) {
   static float in[2][FRAMES];
   uint32_t seed = 7;
   for (int i = 0; i < FRAMES; ++i)
      for (int c = 0; c < 2; ++c) { seed = seed * 1664525u + 1013904223u; in[c][i] = noise ? (float)((int32_t)(seed >> 8) - 0x800000) / 0x2000000 : 0; }
   for (int done_ = 0; done_ < FRAMES; done_ += 64) {
      float *o[3][2] = {{out[0] + done_, out[1] + done_}, {out[2] + done_, out[3] + done_}, {out[4] + done_, out[5] + done_}}, *i2[2] = {in[0] + done_, in[1] + done_};
      clap_audio_buffer_t ob[3], ib;
      memset(ob, 0, sizeof ob);
      memset(&ib, 0, sizeof ib);
      for (int b = 0; b < 3; ++b) { ob[b].data32 = o[b]; ob[b].channel_count = 2; }
      ib.data32 = i2;
      ib.channel_count = 2;
      Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
      ev.api.ctx = &ev;
      if (key >= 0 && done_ == 64)
         ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, (int16_t)channel, (int16_t)key, 1.0};
      while (change && change->frame == done_) {
         ev.v[ev.n++].v = (clap_event_param_value_t){{sizeof ev.v[0].v, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, (clap_id)change->id, NULL, -1, -1, -1, -1, change->value};
         ++change;
      }
      if (idleLane && done_ == 256) {
         const clap_id id = (clap_id)(idleLane+LEVEL);
         ev.v[ev.n++].v = (clap_event_param_value_t){{sizeof ev.v[0].v, 7, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, id, NULL, -1, -1, -1, -1, 22.25};
         ev.v[ev.n++].mod = (clap_event_param_mod_t){{sizeof ev.v[0].mod, 21, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_MOD, 0}, id, NULL, -1, -1, -1, -1, -99};
      }
      clap_process_t pr;
      memset(&pr, 0, sizeof pr);
      pr.frames_count = FRAMES - done_ < 64 ? (uint32_t)(FRAMES - done_) : 64;
      pr.steady_time = -1;
      clap_event_transport_t tr;
      memset(&tr, 0, sizeof tr);
      tr.tempo = 120;
      tr.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_BEATS_TIMELINE;
      tr.song_pos_beats = (clap_beattime)llround(done_ * (120 / 60.0 / 44100.0) * CLAP_BEATTIME_FACTOR);
      if (playing) pr.transport = &tr;
      pr.audio_outputs = ob;
      pr.audio_outputs_count = 3;
      pr.audio_inputs = &ib;
      pr.audio_inputs_count = 1;
      pr.in_events = &ev.api;
      CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
   }
   for (int c = 0; c < 6; ++c)
      for (int i = 0; i < FRAMES; ++i) CHECK(isfinite(out[c][i]) && fabsf(out[c][i]) <= 1.0f, "output %c at %d", 'A' + c, i);
}
static void render(const clap_plugin_t *p, int channel, int key, int noise) { render_changes(p, channel, key, noise, NULL); }
static void note_now(const clap_plugin_t *p, int channel, int key, int on);
static void note_off(const clap_plugin_t *p, int channel, int key) { note_now(p, channel, key, 0); }
static void note_now(const clap_plugin_t *p, int channel, int key, int on) {
   static float l[64], r[64];
   float *o[2] = {l, r};
   clap_audio_buffer_t ob[3];
   memset(ob, 0, sizeof ob);
   for (int b = 0; b < 3; ++b) { ob[b].data32 = o; ob[b].channel_count = 2; }
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, 0, CLAP_CORE_EVENT_SPACE_ID, on ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF, 0}, -1, 0, (int16_t)channel, (int16_t)key, on ? 1.0 : 0};
   clap_process_t pr;
   memset(&pr, 0, sizeof pr);
   pr.frames_count = 64;
   pr.steady_time = -1;
   pr.audio_outputs = ob;
   pr.audio_outputs_count = 3;
   pr.in_events = &ev.api;
   CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
}
/* How many periods the sound has in the render: upward zero crossings of its running mean over 64 frames, which leaves
 * the fundamental of a note around C4. */
static int periods(int c) {
   double sum = 0, last = 0;
   int n = 0;
   for (int i = 0; i < FRAMES; ++i) {
      sum += out[c][i] - (i >= 64 ? out[c][i - 64] : 0);
      if (i >= 64 && last <= 0 && sum > 0) ++n;
      last = sum;
   }
   return n;
}
static double energy(int c, int from, int to) { double s = 0; for (int i = from; i < to; ++i) s += (double)out[c][i] * out[c][i]; return s; }
/* How many notes begin in the render: blocks of 256 frames at least eight times as loud as the one before. */
static int bursts(int c) {
   int n = 0;
   double last = 1;
   for (int i = 0; i + 256 <= FRAMES; i += 256) {
      const double e = energy(c, i, i + 256);
      if (e > 8 * last && e > 1e-4) ++n;
      last = e;
   }
   return n;
}
/* A MIDI message: 64 frames with it at their start. */
static void midi_now(const clap_plugin_t *p, int status, int a, int b) {
   static float l[64], r[64];
   float *o[2] = {l, r};
   clap_audio_buffer_t ob[3];
   memset(ob, 0, sizeof ob);
   for (int i = 0; i < 3; ++i) { ob[i].data32 = o; ob[i].channel_count = 2; }
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   ev.v[ev.n++].m = (clap_event_midi_t){{sizeof ev.v[0].m, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0}, 0, {(uint8_t)status, (uint8_t)a, (uint8_t)b}};
   clap_process_t pr;
   memset(&pr, 0, sizeof pr);
   pr.frames_count = 64;
   pr.steady_time = -1;
   pr.audio_outputs = ob;
   pr.audio_outputs_count = 3;
   pr.in_events = &ev.api;
   CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
}
/* A SysEx message in, and what comes out for it: the message goes to the main thread, the answer out with the next block. */
static uint8_t answer[MX_MESSAGE(MX_PATTERN_SIZE)];
static int answered;
static bool out_push(const clap_output_events_t *o, const clap_event_header_t *h) {
   (void)o;
   if (h->type != CLAP_EVENT_MIDI_SYSEX) return true;
   const clap_event_midi_sysex_t *e = (const void *)h;
   CHECK(e->size <= sizeof answer && !answered, "one answer, of a dump's size: %u", e->size);
   memcpy(answer, e->buffer, e->size);
   answered = (int)e->size;
   return true;
}
static int sysex(const clap_plugin_t *p, const uint8_t *msg, int n) {
   static float l[64], r[64];
   float *o[2] = {l, r};
   answered = 0;
   for (int pass = 0; pass < 2; ++pass) {
      clap_audio_buffer_t ob[3];
      memset(ob, 0, sizeof ob);
      for (int i = 0; i < 3; ++i) { ob[i].data32 = o; ob[i].channel_count = 2; }
      Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
      ev.api.ctx = &ev;
      if (!pass) ev.v[ev.n++].x = (clap_event_midi_sysex_t){{sizeof ev.v[0].x, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI_SYSEX, 0}, 0, msg, (uint32_t)n};
      const clap_output_events_t oe = {NULL, out_push};
      clap_process_t pr;
      memset(&pr, 0, sizeof pr);
      pr.frames_count = 64;
      pr.steady_time = -1;
      pr.audio_outputs = ob;
      pr.audio_outputs_count = 3;
      pr.in_events = &ev.api;
      pr.out_events = &oe;
      CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
      if (callbacks) { callbacks = 0; p->on_main_thread(p); }
   }
   return answered;
}
static int command(const clap_plugin_t *p, int id, int kit) {
   const uint8_t msg[9] = {0xf0, 0x00, 0x20, 0x3c, 0x03, 0x00, (uint8_t)id, (uint8_t)kit, 0xf7};
   return sysex(p, msg, 9);
}
/* Kit `kit` of the memory, asked for: its 0x2ba bytes. */
static void kit_of(const clap_plugin_t *p, int kit, uint8_t *image) {
   int version, number;
   const int n = command(p, MX_KIT_ASK, kit);
   CHECK(n > 15 && mx_open(answer, n, &version, &number, image, MX_KIT_SIZE) == MX_KIT_SIZE && version == MX_KIT_VERSION && number == kit, "kit %d asked for: %d bytes", kit, n);
}
static void kit_send(const clap_plugin_t *p, int kit, const uint8_t *image) {
   static uint8_t msg[MX_MESSAGE(MX_KIT_SIZE)], runs[2 * MX_KIT_SIZE];
   sysex(p, msg, mx_dump(MX_KIT, MX_KIT_VERSION, kit, image, MX_KIT_SIZE, msg, runs));
}
/* The same for pattern `k`: its 0x1978 bytes. */
static void pat_of(const clap_plugin_t *p, int k, uint8_t *image) {
   int version, number;
   const int n = command(p, MX_PATTERN_ASK, k);
   CHECK(n > 15 && mx_open(answer, n, &version, &number, image, MX_PATTERN_SIZE) == MX_PATTERN_SIZE && version == MX_PATTERN_VERSION && number == k, "pattern %d asked for: %d bytes", k, n);
}
static int pat_make(int k, int version, const uint8_t *image, uint8_t *msg) {
   static uint8_t runs[2 * MX_PATTERN_SIZE];
   return mx_dump(MX_PATTERN, version, k, image, MX_PATTERN_SIZE, msg, runs);
}
static void pat_send(const clap_plugin_t *p, int k, const uint8_t *image) {
   static uint8_t msg[MX_MESSAGE(MX_PATTERN_SIZE)];
   sysex(p, msg, pat_make(k, MX_PATTERN_VERSION, image, msg));
}
static double tail(int c) { double s = 0; for (int i = FRAMES - 2000; i < FRAMES; ++i) s += (double)out[c][i] * out[c][i]; return sqrt(s / 2000); }
/* the note's start: the 4000 frames from its note-on; and how often the sound crosses zero there */
static double head(int c) { double s = 0; for (int i = 64; i < 4064; ++i) s += (double)out[c][i] * out[c][i]; return sqrt(s / 4000); }
static int crossings(int c) { int n = 0; for (int i = 65; i < 4064; ++i) n += (out[c][i] < 0) != (out[c][i - 1] < 0); return n; }
static double rms(int c) { double s = 0; for (int i = 0; i < FRAMES; ++i) s += (double)out[c][i] * out[c][i]; return sqrt(s / FRAMES); }
/* which of the six outputs carry sound, a bit each */
static int loud(void) { int m = 0; for (int c = 0; c < 6; ++c) m |= (rms(c) > 1e-4) << c; return m; }
/* Track 1 gets pattern A01 with the length given: its state replaced by a version 11 one. slide < 0: `note` on every
 * step. Else `note` on step 1 and, on step 3, the pitch `slide` alone, with no trig. */
static void load_notes(const clap_plugin_t *p, int length, int note, int slide) {
   const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
   enum { P11 = 5 * 8 + 2 + 64 * (1 + 5 + 56), SIZE = 8 + 8 * NPARAM + 5 + P11 };
   Buffer a = {0};
   clap_ostream_t os = {&a, buf_write};
   CHECK(state->save(p, &os), "save");
   const uint64_t at = HEAD, len = a.data[at] | (uint64_t)a.data[at + 1] << 8 | (uint64_t)a.data[at + 2] << 16 | (uint64_t)a.data[at + 3] << 24;
   Buffer b = {calloc(1, a.size - len + SIZE), a.size - len + SIZE, 0, a.size - len + SIZE};
   memcpy(b.data, a.data, at);
   uint8_t *t = b.data + at + 4, *q = t + 8 + 8 * NPARAM + 5;
   for (int i = 0; i < 4; ++i) b.data[at + i] = (uint8_t)((uint32_t)SIZE >> (8 * i));
   memcpy(t, a.data + at + 4, 4);
   t[7] = 11;
   for (int i = 0; i < NPARAM; ++i) { const double v = get(p, T(0, i)); memcpy(t + 8 + 8 * i, &v, 8); }
   q[-2] = 1;   /* one pattern, A01 */
   for (int k = 0; k < 5; ++k) if (k != 3) q[8 * k] = slide < 0 ? 0xff : 1, q[8 * k + 1] = slide < 0 ? 0xff : 0;   /* AMP, FILT, LFO and the trig itself */
   if (slide >= 0) q[8 * 4] |= 4;   /* step 3: a trigless trig */
   q[40] = (uint8_t)length;
   memset(q + 42, 0xff, 64 * 6 + 64 * 56);
   memset(q + 42, note, 16);
   if (slide >= 0) { memset(q + 43, 0xff, 15); q[42 + 2] = (uint8_t)slide; }
   if (vol_locks) { q[42 + 64 * 6 + 0 * 56 + 13] = 10; q[42 + 64 * 6 + 3 * 56 + 13] = 120; }
   memcpy(t + SIZE, a.data + at + 4 + len, a.size - at - 4 - len);
   clap_istream_t is = {&b, buf_read};
   CHECK(state->load(p, &is), "load a pattern into track 1");
   free(a.data);
   free(b.data);
}
/* The length of track 2's pattern A01, from its state: 78 parameters, eight trig bytes, then the length. */
static void load_pattern(const clap_plugin_t *p, int length) { load_notes(p, length, 60, -1); }
static int length_of_track_2(const clap_plugin_t *p) {
   const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
   Buffer a = {0};
   clap_ostream_t os = {&a, buf_write};
   CHECK(state->save(p, &os), "save");
   uint64_t at = HEAD;
   at += 4 + (a.data[at] | (uint64_t)a.data[at + 1] << 8 | (uint64_t)a.data[at + 2] << 16 | (uint64_t)a.data[at + 3] << 24);
   CHECK(a.data[at + 4 + 7] < 9, "track 2's state is the short one: version %d", a.data[at + 4 + 7]);
   const int length = a.data[at + 4 + 8 + 8 * 78 + 8];
   free(a.data);
   return length;
}
static void info(const clap_plugin_t *p, int id, clap_param_info_t *pi) {
   const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
   for (uint32_t i = 0; i < params->count(p); ++i) { CHECK(params->get_info(p, i, pi), "info %u", i); if ((int)pi->id == id) return; }
   CHECK(0, "no parameter %d", id);
}

/* A settled THRU receives an impulse, then a tone with a filter trigger or a level edit.
 * Re-render after a partial block so a stale ADC, control or output block will show up. */
enum { IMPULSE = 4096 };
static void timing_render(const clap_plugin_t *p, int t, int size, int event, bool edit) {
   static float in[FRAMES];
   in[IMPULSE] = 0.15f;
   for (int i = IMPULSE + 1024; i < FRAMES; ++i) in[i] = (float)(0.1 * sin(0.13 * i));
   set(p, T(t, LEVEL), 127);
   p->reset(p);
   for (int pos = 0; pos < FRAMES; pos += size) {
      const int n = FRAMES - pos < size ? FRAMES - pos : size;
      float *src[2] = {in + pos, in + pos}, *dst[2] = {out[0] + pos, out[1] + pos};
      clap_audio_buffer_t ib = {.data32 = src, .channel_count = 2}, ob = {.data32 = dst, .channel_count = 2};
      Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
      ev.api.ctx = &ev;
      if ((!pos && (edit || event < 0)) || (pos <= event && event < pos + n)) {
         const uint32_t when = pos ? (uint32_t)(event - pos) : 0;
         if (pos && edit)
            ev.v[ev.n++].v = (clap_event_param_value_t){{sizeof ev.v[0].v, when, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0},
               (clap_id)T(t, LEVEL), NULL, -1, -1, -1, -1, 16};
         else
            ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, when, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0},
               -1, 0, (int16_t)t, 60, 1.0};
      }
      clap_process_t pr = {.steady_time = -1, .frames_count = (uint32_t)n, .audio_inputs = &ib, .audio_inputs_count = 1,
                           .audio_outputs = &ob, .audio_outputs_count = 1, .in_events = &ev.api};
      CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "timing process");
   }
}

static void timing_test(int rate, int latency, int t, int transfer, bool mono) {
   const clap_plugin_t *p = create(rate);
   const clap_plugin_latency_t *lat = p->get_extension(p, CLAP_EXT_LATENCY);
   set(p, OWN + AUTO, 0);
   set(p, O(t, MACHINE), THRU);
   set(p, O(t, INPUT), 3);
   set(p, O(t, OUT_AB), 1);
   if (mono) set(p, OWN + ROUTING, 2);
   set(p, T(t, AMP_DEC), 127);
   set(p, T(t, AMP_REL), 127);
   CHECK(lat && lat->get(p) == (uint32_t)latency, "%d Hz latency, track %d", rate, t + 1);
   /* Control blocks start at 16 + 32*k. The last sample belongs to that block. */
   const int edge = (int)floor((16 + 32 * 192 + 15) * (rate / 44100.0));
   timing_render(p, t, 127, -1, false);
   int peak = 0;
   for (int i = 1; i < 512; ++i)
      if (fabsf(out[0][IMPULSE + i]) > fabsf(out[0][IMPULSE + peak])) peak = i;
   /* The neutral filter peaks about eight native samples into the signal. */
   const double expected = latency + (8 + transfer - 32) * rate / 44100.0;
   CHECK(fabsf(out[0][IMPULSE + peak]) > 0.001f && fabs(peak - expected) <= 1,
         "%d Hz track %d impulse at %d, expected %.2f", rate, t + 1, peak, expected);
   if (!t && !mono) {
      static float ref[FRAMES];
      set(p, T(t, 16), 51);   /* a note sweeps a resonant filter */
      set(p, T(t, 17), 51);
      set(p, T(t, 19), 110);
      set(p, T(t, 22), 0);
      set(p, T(t, 21), 53);
      set(p, T(t, 23), 127);
      for (int edit = 0; edit <= 1; ++edit) {
         timing_render(p, t, 127, edge, edit);
         memcpy(ref, out[0], sizeof ref);
         timing_render(p, t, 512, edge - 1, edit);
         CHECK(!memcmp(ref, out[0], sizeof ref), "%d Hz: same tick, different output (edit %d)", rate, edit);
         timing_render(p, t, 32, edge + 1, edit);
         CHECK(memcmp(ref, out[0], sizeof ref), "%d Hz: next tick, unchanged output (edit %d)", rate, edit);
      }
   }
   done(p);
}

/* Two SysEx bytes that select TRI, then two that select RND. They
 * sound alike as ordinary locks but cross list boundaries at different
 * clocks when the first step slides to the third. */
static void slide_lists(void) {
   static float ref[FRAMES];
   static uint8_t pat[MX_PATTERN_SIZE];
   for (int slide = 0; slide <= 1; ++slide) {
      for (int high = 0; high <= 1; ++high) {
         const clap_plugin_t *p = create(44100);
         pat_of(p, 0, pat);
         pat[XP_PITCH] = 60;
         mx_put_mask(pat + XP_AMP, 1);
         mx_put_mask(pat + XP_FILT, 1);
         mx_put_mask(pat + XP_LFO, 1);
         mx_put_mask(pat + XP_NONE, 1);
         mx_put_mask(pat + XP_SLIDE, (uint64_t)slide);
         pat[XP_SLOTS + 4] = 8;   /* LFO 1 WAVE */
         memset(pat + XP_LOCKS, 0xff, 64);
         pat[XP_LOCKS] = high ? 11 : 0;
         pat[XP_LOCKS + 2] = high ? 127 : 117;
         pat_send(p, 0, pat);
         set(p, T(0, AMP_DEC), 127);
         set(p, T(0, 32), 2);   /* AMP VOL */
         set(p, T(0, 33), 5);
         set(p, T(0, 36), 4);
         set(p, T(0, 39), 100);
         p->reset(p);
         playing = 1;
         render(p, 0, -1, 0);
         playing = 0;
         CHECK(rms(0) > 0.001, "missing LFO slide reference");
         if (!high) memcpy(ref, out[0], sizeof ref);
         else {
            CHECK(!memcmp(ref, out[0], 900 * sizeof(float)), "a list entry changed before the first clock");
            const int changed = memcmp(ref, out[0], 10500 * sizeof(float)) != 0;
            CHECK(changed == slide, "LFO list positions, slide %d", slide);
         }
         done(p);
      }
   }
}

/* A01 ends with a VOL slide whose target lies beyond the wrap. At the
 * first AMP trig in A02, only a page with no slots cancels that slide. */
static void slide_across_patterns(void) {
   enum { OUTSIDE, EMPTY, ABSENT };
   static float ref[FRAMES];
   for (int kind = OUTSIDE; kind <= ABSENT; ++kind) {
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, T(0, AMP_DEC), 127);
      set(p, T(0, 13), 4);
      uint8_t b[MX_PATTERN_SIZE], got[MX_PATTERN_SIZE];
      mx_pattern_clear(b);
      b[XP_LENGTH] = 3;
      b[XP_SLOTS + 1] = 1 << 5;
      b[XP_LOCKS - 1] = 1;
      b[XP_LOCKS + 1] = 127;
      b[XP_LOCKS + 2] = 8;
      b[XP_SLIDE + 7] = 4;
      b[XP_AMP + 7] = b[XP_FILT + 7] = b[XP_LFO + 7] = b[XP_NONE + 7] = 6;
      b[XP_PITCH + 1] = b[XP_PITCH + 2] = 60;
      pat_send(p, 0, b);
      mx_pattern_clear(b);
      b[XP_AMP + 7] = b[XP_FILT + 7] = b[XP_LFO + 7] = b[XP_NONE + 7] = 1;
      b[XP_PITCH] = 60;
      if (kind != ABSENT) {
         b[XP_SLOTS + 1] = 1 << 5;
         b[XP_LOCKS - 1] = 1;
         if (kind == OUTSIDE) b[XP_LOCKS + 63] = 7;   /* outside the playing length */
      }
      pat_send(p, 1, b);
      pat_of(p, 1, got);
      CHECK(!memcmp(b, got, sizeof b), "slot reservation changed on export, case %d", kind);
      p->reset(p);
      const Change change[] = {{256, OWN + PAT_NUMBER, 1}, {-1, 0, 0}};
      playing = 1;
      render_changes(p, 0, -1, 0, change);
      playing = 0;
      if (kind == OUTSIDE) memcpy(ref, out[0], sizeof ref);
      if (kind == EMPTY) CHECK(!memcmp(ref, out[0], sizeof ref), "an empty reserved slot interrupted the slide");
      CHECK((energy(0, 17000, 21000) > 0.01) == (kind != ABSENT), "slide through A02, case %d", kind);
      done(p);
   }
}

/* At 250 BPM each clock lasts 441 samples. Clock 23 straddles a control block at the pattern
 * change: the old arpeggiator must play it. The next pattern first plays on clock 27. */
static void arp_clock_test(void) {
   enum { KEY_START, QUEUED, RECEIVE, AFTER_RESET, FREE_CLOCK };
   for (int what = KEY_START; what <= FREE_CLOCK; ++what) {
      const int rate = what == FREE_CLOCK ? 48000 : 44100;
      const int size = what == QUEUED ? 127 : 64;
      const double tempo = what == FREE_CLOCK ? 239 : 250;
      const clap_plugin_t *p = create(rate);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, T(0, AMP_DEC), 127);
      set(p, T(0, AMP_REL), 0);
      static uint8_t msg[MX_MESSAGE(MX_PATTERN_SIZE)];
      int len = 0;
      if (what == KEY_START) {
         set(p, OWN + ARP, 1);
      } else {
         uint8_t b[MX_PATTERN_SIZE];
         mx_pattern_clear(b);
         b[XP_LENGTH] = 4;
         b[XP_ARP_MODE] = 1;
         b[XP_ARP_SPEED] = what == FREE_CLOCK ? 40 : 0;
         b[XP_PITCH] = 60;
         b[XP_AMP + 7] = b[XP_FILT + 7] = b[XP_LFO + 7] = b[XP_NONE + 7] = 1;
         b[XP_ARP_STEPS] = 0xff;
         pat_send(p, 0, b);
         if (what != FREE_CLOCK) {
            mx_pattern_clear(b);
            b[XP_LENGTH] = 5;
            b[XP_SPEED] = 1;   /* the next pattern runs at double speed */
            b[XP_ARP_MODE] = 1;
            b[XP_PITCH + 1] = 72;
            if (what == AFTER_RESET) {
               b[XP_SWING + 7] = 1;
               b[XP_AMOUNT + 3] = 25;   /* half a step, still at the outgoing speed */
               b[XP_ARP_STEPS + 1] = 76;   /* the second ARP note plays an octave higher */
            }
            b[XP_AMP + 7] = b[XP_FILT + 7] = b[XP_LFO + 7] = b[XP_NONE + 7] = 2;
            pat_send(p, 1, b);
         }
         if (what == RECEIVE) len = pat_make(4, MX_PATTERN_VERSION, b, msg);
         if (what == AFTER_RESET || what == FREE_CLOCK) p->reset(p);
      }
      const int change_at = what == AFTER_RESET ? 2000 : 9000;
      for (int pos = 0; pos < FRAMES; pos += size) {
         const int n = FRAMES - pos < size ? FRAMES - pos : size;
         float *dst[2] = {out[0] + pos, out[1] + pos};
         clap_audio_buffer_t ob = {.data32 = dst, .channel_count = 2};
         Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
         ev.api.ctx = &ev;
         if ((what == KEY_START || what == FREE_CLOCK) && pos == 0)
            ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, 0, 60, 1.0};
         if ((what == QUEUED || what == RECEIVE || what == AFTER_RESET) && pos <= change_at && change_at < pos + n)
            ev.v[ev.n++].v = (clap_event_param_value_t){{sizeof ev.v[0].v, (uint32_t)(change_at - pos), CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0},
               OWN + PAT_NUMBER, NULL, -1, -1, -1, -1, 1};
         /* Receiving A05 while A02 is queued must leave A01 playing until the change. */
         if (what == RECEIVE && pos <= 9600 && 9600 < pos + n)
            ev.v[ev.n++].x = (clap_event_midi_sysex_t){{sizeof ev.v[0].x, (uint32_t)(9600 - pos), CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI_SYSEX, 0}, 0, msg, (uint32_t)len};
         clap_event_transport_t tr = {.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE,
                                      .song_pos_beats = (clap_beattime)llround(pos * (tempo / 60.0 / rate) * CLAP_BEATTIME_FACTOR), .tempo = tempo};
         if (what != FREE_CLOCK) tr.flags |= CLAP_TRANSPORT_IS_PLAYING;
         clap_process_t pr = {.steady_time = -1, .frames_count = (uint32_t)n, .audio_outputs = &ob, .audio_outputs_count = 1, .in_events = &ev.api, .transport = &tr};
         CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "arp process");
         if (callbacks) { callbacks = 0; p->on_main_thread(p); }
      }
      int first = 0;
      while (first < FRAMES && fabsf(out[0][first]) < 1e-4f) ++first;
      if (what == KEY_START) {
         CHECK(first < 200, "a held key plays on clock zero, first sound at %d", first);
      } else if (what == FREE_CLOCK) {
         /* One rest, then a hit, with 41 clocks per note. The first clock itself takes a full interval.
          * Keep the fraction of a sample at every tick. Allow the control block and output delay. */
         const int clock = (int)ceil(42 * rate * 60.0 / (24 * tempo));
         CHECK(first >= clock + 130 && first < clock + 172, "stopped ARP clock %d, first sound at %d", clock, first);
      } else {
         CHECK(first >= 441 && first < 600, "the initial rest survives a reset, first sound at %d", first);
         double end[28] = {0};
         for (int k = 23; k <= 27; ++k)
            for (int i = 300; i < 441; ++i) end[k] += fabsf(out[0][441 * k + i]);
         CHECK(end[23] > 0.6 && end[25] < 0.01 && end[26] < 0.01 && end[27] > 0.6,
               "ARP change, case %d: last hit %g, gap %g %g, next hit %g", what, end[23], end[25], end[26], end[27]);
         if (what == AFTER_RESET) {
            /* The swung timer and the new grid both fire on clock 27. The second hit comes
             * after the ARP clock. It restarts the cycle on 28, so the octave waits until 34. */
            int changes[2] = {0};
            for (int k = 0; k < 2; ++k)
               for (int i = 441 * (33 + k) + 100; i < 441 * (34 + k); ++i)
                  changes[k] += (out[0][i] < 0) != (out[0][i - 1] < 0);
            CHECK(changes[0] >= 14 && changes[0] <= 20 && changes[1] >= 28 && changes[1] <= 36,
                  "ARP after swing: zero crossings on clocks 33 and 34: %d, %d", changes[0], changes[1]);
         }
         if (what == RECEIVE) {
            uint8_t got[MX_PATTERN_SIZE];
            pat_of(p, 4, got);
            CHECK(got[XP_LENGTH] == 5 && got[XP_PITCH + 1] == 72, "received A05");
         }
         CHECK(get(p, OWN + PAT_NUMBER) == 1 && get(p, OWN + ARP + 1) == 5, "the second pattern sets ARP speed");
      }
      done(p);
   }
}

/* Let the audio thread run without callbacks. A real host can wait until
 * after the first step to rescan the parameters, or render offline. */
static void transport_block(const clap_plugin_t *p, int dst, int n, const clap_event_transport_t *tr, Events *ev) {
   CHECK(dst >= 0 && n > 0 && n <= 4096 && dst+n <= FRAMES, "test buffer");
   clap_audio_buffer_t ob[3] = {0};
   float *channels[6];
   for (int c = 0; c < 6; ++c) channels[c] = out[c] + dst;
   for (int b = 0; b < 3; ++b) {
      ob[b].data32 = channels + 2*b;
      ob[b].channel_count = 2;
   }
   if (ev) ev->api = (clap_input_events_t){ev, ev_size, ev_get};
   const clap_process_t pr = {.steady_time = -1, .frames_count = (uint32_t)n, .transport = tr,
      .audio_outputs = ob, .audio_outputs_count = 3, .in_events = ev ? &ev->api : NULL};
   CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "stream");
}
static clap_event_transport_t transport_at(int sample, double beat, double bpm, bool run) {
   return (clap_event_transport_t){.header = {sizeof(clap_event_transport_t), (uint32_t)sample, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_TRANSPORT, 0},
      .flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | (run ? CLAP_TRANSPORT_IS_PLAYING : 0),
      .tempo = bpm, .song_pos_beats = llround(beat * CLAP_BEATTIME_FACTOR)};
}
static void stream_block(const clap_plugin_t *p, int dst, int n, int64_t frame, int rate, double bpm, bool run, Events *ev) {
   const clap_event_transport_t tr = transport_at(0, frame*bpm/(60.0*rate), bpm, run);
   transport_block(p, dst, n, &tr, ev);
}
static void parameter(Events *ev, int at, int id, double x) {
   ev->v[ev->n++].v = (clap_event_param_value_t){{sizeof ev->v[0].v, (uint32_t)at, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0},
      (clap_id)id, NULL, -1, -1, -1, -1, x};
}
static void midi_at(Events *ev, int at, int status, int key, int vel) {
   ev->v[ev->n++].m = (clap_event_midi_t){{sizeof ev->v[0].m, (uint32_t)at, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0},
      0, {(uint8_t)status, (uint8_t)key, (uint8_t)vel}};
}

/* A system message between two opposite POLY edits must be inaudible.
 * If it syncs POLY early, the brief ON can release the held note. */
static void system_midi(void) {
   static float held[4096];
   const int status[] = {0, 0xf8, 0xfa, 0xfb, 0xfc, 0xf2, 0xfe, 0xff};
   const clap_plugin_t *p = create(44100);
   set(p, OWN + ROUTING, 2);
   set(p, OWN + AUTO, 0);
   set(p, T(0, AMP_DEC), 127);
   set(p, T(0, AMP_REL), 0);
   for (int i = 0; i < (int)(sizeof status / sizeof *status); ++i) {
      p->reset(p);
      Events ev = {0};
      midi_at(&ev, 8, 0x90, 60, 100);
      parameter(&ev, 1030, OWN + POLY, 1);
      if (i) midi_at(&ev, 1032, status[i], status[i] == 0xf2 ? 3 : 0, 0);
      parameter(&ev, 1034, OWN + POLY, 0);
      stream_block(p, 0, 4096, 0, 44100, 125, false, &ev);
      if (i) CHECK(!memcmp(held, out[0], sizeof held), "MIDI %02x changed a held note", status[i]);
      else {
         CHECK(energy(0, 3000, 4096) > .001, "silent held note");
         memcpy(held, out[0], sizeof held);
      }
   }
   done(p);
}

/* Give each step its own output so a skipped, repeated or late step
 * cannot hide behind an earlier note. The host can place a swung note
 * between clocks, even at 2x and 75% where both gaps are half-integers. */
static void host_swing(void) {
   static float ref[6][FRAMES];
   const int rates[] = {44100, 48000, 96000};
   const int clocks[] = {6, 3, 8, 4}, amount[] = {16, 25, 7, 30};
   for (int r = 0; r < 3; ++r) for (int speed = 0; speed < 4; ++speed) {
      const int rate = rates[r], bpm = speed ? 250 : 125;
      const clap_plugin_t *p = create(rate);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      uint8_t b[MX_PATTERN_SIZE];
      mx_pattern_clear(b);
      b[XP_LENGTH] = 32;
      b[XP_SPEED] = (uint8_t)speed;
      b[XP_AMOUNT + 3] = (uint8_t)amount[speed];
      for (int t = 0; t < TRACKS; ++t) {
         const int at = 8*t + 7;
         b[XP_SWING + at] = speed == 2 ? 0xab : 0xaa;   /* also swing the first step at 3/4x */
         b[XP_PITCH + 64*t + t] = 60;
         b[XP_AMP + at] = b[XP_FILT + at] = b[XP_LFO + at] = b[XP_NONE + at] = (uint8_t)(1 << t);
         set(p, T(t, AMP_DEC), 127);
      }
      pat_send(p, 0, b);
      enum { PATTERN_ONLY, BOTH_CLOCKS, STOPPED, DIRECT };
      for (int run = PATTERN_ONLY; run <= DIRECT; ++run) {
         p->reset(p);
         const int size = run == PATTERN_ONLY ? 127 : 4096;
         for (int i = 0; i < FRAMES; i += size) {
            const int n = FRAMES-i < size ? FRAMES-i : size;
            Events ev = {0};
            if (run == DIRECT) {
               /* A stopped host can play the same notes directly. Step
                * messages lead the beat by two host samples. */
               const double step = rate*60.0*clocks[speed]/(24*bpm);
               for (int t = 0; t < TRACKS; ++t) {
                  const double late = (t%2 || (!t && speed == 2)) ? amount[speed]/50.0 : 0;
                  const int at = (int)fmax(0, ceil((t + late)*step) - 2);
                  if (at >= i && at < i+n) midi_at(&ev, at-i, 0x90+t, 60, 100);
               }
            } else if (run == BOTH_CLOCKS || run == STOPPED) {
               /* An unrelated MIDI clock, with start, stop, song position
                * and continue arriving inside buffers. */
               for (int k = (i+196)/197; k*197 < i+n; ++k) {
                  const int status = !k ? 0xfa : k == 16 ? 0xfc : k == 17 ? 0xf2 : k == 18 ? 0xfb : 0xf8;
                  midi_at(&ev, k*197-i, status, status == 0xf2 ? 3 : 0, 0);
               }
            }
            stream_block(p, i, n, i, rate, bpm, run == PATTERN_ONLY || run == BOTH_CLOCKS, &ev);
         }
         if (run == PATTERN_ONLY) {
            CHECK((loud() & 3) == 3, "missing swing reference");
            memcpy(ref, out, sizeof ref);
         } else if (run == STOPPED) CHECK(!loud(), "MIDI clock started a stopped sequencer");
         else CHECK(!memcmp(ref, out, sizeof out), "%d Hz, speed %d: %s changed playback", rate, speed,
                    run == DIRECT ? "direct note timing" : "MIDI clock");
      }
      done(p);
   }
}

/* Listen for the first changed sample on the far side of each PRCH
 * transfer. The two pitch sources have separate outputs in 6xMONO. */
static void pitch_timing(void) {
   enum { N = 2048 };
   static float ref[6][N];
   for (int wave = 0; wave < 2; ++wave) {
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      for (int t = 0; t < TRACKS; ++t) {
         if (t == 0 || t == 3) {
            set(p, O(t, MACHINE), wave ? WAVE : SID);
            set(p, T(t, 4), wave ? 99 : 32);   /* WAVE sync or SID ring */
            if (!wave) set(p, T(t, 5), 64);   /* MSRC PRCH */
         }
         set(p, T(t, AMP_DEC), 127);
      }
      for (int pass = 0; pass < 6; ++pass) {
         const int dst = pass <= 2 ? 0 : 3, at = pass % 2 ? 511 : 512;
         p->reset(p);
         Events ev = {0};
         for (int t = 0; t < TRACKS; ++t) midi_at(&ev, 0, 0x90+t, t % 3 == 2 ? 36 : 60, 100);
         if (pass > 0 && pass < 5) midi_at(&ev, at, 0x90 + (5-dst), 96, 100);
         transport_block(p, 0, N, NULL, &ev);
         if (!pass) {
            for (int t = 0; t < TRACKS; ++t) memcpy(ref[t], out[t], sizeof ref[t]);
         } else if (pass == 5) {
            for (int t = 0; t < TRACKS; ++t)
               CHECK(!memcmp(ref[t], out[t], sizeof ref[t]), "PRCH across reset on track %d", t+1);
         } else {
            /* The update closing on 511 starts at 496. Track 3 gets it one
             * block later. Pitch travels two blocks, audio takes 35 samples
             * plus one more block on track 1. Both paths arrive together. */
            const int start = (at < 512 ? 496 : 528) + 2*16 + 35 + 16;
            int first = 0;
            while (first < N && out[dst][first] == ref[dst][first]) ++first;
            CHECK(first >= start && first < start+16, "%s PRCH %d to %d at %d, changed at %d",
                  wave ? "WAVE" : "SID", 6-dst, dst+1, at, first);
         }
      }
      done(p);
   }
}

/* A constant on A is the signal. An impulse on B can reach the
 * right channel only as RINGMOD's external carrier. */
static void ring_timing(void) {
   enum { N = 2048 };
   static float left[N], right[N];
   for (int i = 0; i < N; ++i) left[i] = 0.125f;
   right[1024] = 0.5f;
   for (int t = 0; t < TRACKS; ++t) {
      const clap_plugin_t *p = create(44100);
      /* Start in RINGMOD, then switch from THRU at every sample of
       * the 32-sample control frame. EXT keeps its phase across buffers. */
      for (int pass = 0; pass <= 32; ++pass) {
         if (pass) {
            set(p, O(t, MACHINE), THRU);
            p->reset(p);
            transport_block(p, 0, 255 + pass, NULL, NULL);
         }
         set(p, O(t, MACHINE), 12);   /* FX RINGMOD */
         set(p, O(t, INPUT), 1);
         set(p, O(t, OUT_AB), 1);
         set(p, T(t, 1), 127);
         set(p, T(t, 3), 127);
         set(p, T(t, AMP_DEC), 127);
         set(p, T(t, AMP_REL), 127);
         if (!pass) p->reset(p);
         const int size = pass ? 127 : N;
         for (int i = 0; i < N; i += size) {
            float *src[] = {left+i, right+i}, *dst[] = {out[0]+i, out[1]+i};
            clap_audio_buffer_t ib = {.data32 = src, .channel_count = 2}, ob = {.data32 = dst, .channel_count = 2};
            clap_process_t pr = {.steady_time = -1, .frames_count = (uint32_t)(N-i < size ? N-i : size),
                                 .audio_inputs = &ib, .audio_inputs_count = 1, .audio_outputs = &ob, .audio_outputs_count = 1};
            CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "external carrier input");
         }
         /* Exclude the transient from changing machines. */
         int peak = pass ? 960 : 0;
         for (int j = peak + 1; j < N; ++j) if (fabsf(out[1][j]) > fabsf(out[1][peak])) peak = j;
         /* The fixed stages peak 16 samples after the carrier impulse.
          * Include the input buffer and B's two extra transfer blocks. */
         const int carrier[] = {8, 14, 19, 4, 9, 14};
         const int when = 1024 + (t < 3 ? 67 : 35) + 16 - carrier[t];
         CHECK(peak == when && fabsf(out[1][peak]) > 0.01f, "RINGMOD track %d phase %d peak at %d, expected %d", t+1, pass, peak, when);
      }
      done(p);
   }
}

static void kit_boundary(int rate, int size) {
   const clap_plugin_t *p = create(rate);
   uint8_t kit[MX_KIT_SIZE], b[MX_PATTERN_SIZE];
   set(p, OWN + ROUTING, 2);
   set(p, OWN + AUTO, 0);
   kit_of(p, 0, kit);
   for (int t = 0; t < 2; ++t) {
      kit[XK_PAGES + XK_PER*t + AMP_DEC] = 127;
      kit[XK_PAGES + XK_PER*t + AMP_REL] = 0;
      kit[XK_LEVEL + t] = t ? 120 : 0;
   }
   kit_send(p, 0, kit);
   command(p, MX_LOAD_KIT, 0);
   kit[XK_LEVEL] = 120;
   kit[XK_LEVEL + 1] = 0;
   kit[XK_MACHINE] = 4;
   kit[XK_MACHINE + 1] = 5;
   kit_send(p, 127, kit);
   mx_pattern_clear(b);
   b[XP_LENGTH] = 2;
   b[XP_PITCH + 64] = 60;
   b[XP_AMP + 15] = b[XP_FILT + 15] = b[XP_LFO + 15] = b[XP_NONE + 15] = 1;
   pat_send(p, 0, b);
   /* Track 1 first note, track 2 FILT/LFO only, then an AMP without pitch. */
   b[XP_KIT] = 127;
   b[XP_PITCH] = 72;
   b[XP_AMP + 7] = b[XP_FILT + 7] = b[XP_LFO + 7] = b[XP_NONE + 7] = 1;
   b[XP_PITCH + 64] = 0xff;
   b[XP_AMP + 15] = 2;
   pat_send(p, 1, b);
   pat_send(p, 2, b);
   mx_pattern_clear(b);
   b[XP_LENGTH] = 2;
   pat_send(p, 3, b);
   b[0xc0 + 7] = 1;   /* a stored MIDI trig also makes the pattern nonempty */
   pat_send(p, 4, b);
   p->reset(p);
   const int step = rate / 20;
   for (int pos = 0; pos < 4*step; pos += size) {
      const int n = 4*step - pos < size ? 4*step - pos : size;
      Events ev = {0};
      if (pos <= 137 && pos+n > 137) parameter(&ev, 137-pos, OWN+PAT_NUMBER, 1);
      stream_block(p, pos, n, pos, rate, 300, true, &ev);
      if (pos+n < step) CHECK(get(p, LEVEL) == 0, "queued kit loaded too soon");
   }
   CHECK(get(p, LEVEL) == 120 && get(p, O(1, MACHINE)) == PULS, "kit changes without a main-thread callback");
   CHECK(energy(0, 0, 2*step) < 1e-8 && energy(0, 2*step+300, 2*step+900) > .001,
         "kit on first note, %d Hz, block %d", rate, size);
   CHECK(energy(1, 2*step+500, 3*step) > .01 && energy(1, 3*step+500, 4*step) < 1e-8,
         "held track takes its kit only on AMP, %d Hz, block %d", rate, size);
   set(p, LEVEL, 82);
   set(p, OWN+PAT_NUMBER, 2);
   for (int turn = 0; turn < 3; ++turn) {
      if (turn) set(p, OWN+PAT_NUMBER, 2+turn);
      for (int j = 0; j < 2*step; j += 512) {
         const int n = 2*step-j < 512 ? 2*step-j : 512;
         stream_block(p, j, n, (4+turn*2)*step+j, rate, 300, true, NULL);
      }
      CHECK(get(p, LEVEL) == (turn == 2 ? 0 : 82), "same kit, empty pattern, MIDI pattern: %d", turn);
   }
   pat_of(p, 3, b);
   CHECK(b[XP_KIT] == 127, "empty pattern kept the working kit when queued");
   set(p, OWN+PAT_NUMBER, 3);
   CHECK(get(p, LEVEL) == 120, "direct selection of empty pattern follows its link");
   command(p, MX_LOAD_KIT, 0);
   set(p, LEVEL, 87);
   Buffer a = {0};
   const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
   clap_ostream_t os = {&a, buf_write};
   clap_istream_t is = {&a, buf_read};
   CHECK(st->save(p, &os), "save manual kit");
   set(p, OWN+PAT_NUMBER, 4);
   CHECK(st->load(p, &is), "restore manual kit");
   free(a.data);
   stream_block(p, 0, 128, 0, rate, 300, true, NULL);
   p->on_main_thread(p);
   CHECK(get(p, LEVEL) == 87 && get(p, O(0, MACHINE)) == 0, "recall kept manually loaded sound and unsaved edit");
   done(p);
}

/* A lock on the attack wins over the kit reload and the first slide
 * clock. A lock from an earlier step does not win over a later reload. */
static void kit_locks(void) {
   const clap_plugin_t *p = create(44100);
   set(p, OWN+ROUTING, 2);
   set(p, OWN+AUTO, 0);
   set(p, O(0, MACHINE), 0);
   set(p, AMP_DEC, 127);
   set(p, AMP_VOL, 100);
   set(p, LOCK_END, 0);
   uint8_t kit[MX_KIT_SIZE], b[MX_PATTERN_SIZE];
   kit_of(p, 0, kit);
   kit_send(p, 1, kit);
   mx_pattern_clear(b);
   b[XP_LENGTH] = 4;
   b[XP_KIT] = 1;
   b[XP_NONE+7] = 1;
   b[XP_SLOTS+1] = 32;
   b[XP_LOCKS] = 0;
   pat_send(p, 1, b);
   b[XP_PITCH] = 60;
   b[XP_AMP+7] = b[XP_FILT+7] = b[XP_LFO+7] = 1;
   b[XP_LOCKS+1] = 120;
   b[XP_SLIDE+7] = 1;
   pat_send(p, 2, b);
   for (int i = 1; i <= 2; ++i) {
      p->reset(p);
      set(p, OWN+PAT_NUMBER, 0);
      command(p, MX_LOAD_KIT, 0);
      stream_block(p, 0, 256, 0, 44100, 125, false, NULL);
      set(p, OWN+PAT_NUMBER, i);
      Events ev = {0};
      if (i == 1) midi_at(&ev, 500, 0x90, 60, 127);
      stream_block(p, 0, 4096, 0, 44100, 125, true, &ev);
      CHECK(energy(0, 2000, 4096) > .001, "kit reload or later slide clocks lost on pattern %d", i);
      if (i == 2) CHECK(energy(0, 350, 850) < 1e-8, "slide moved before first clock after locked attack");
   }
   done(p);
}

/* The six separate outputs tell us which physical voices moved. */
static void joy_routes(bool poly) {
   const clap_plugin_t *p = create(44100);
   set(p, OWN+ROUTING, 2);
   set(p, OWN+EDIT, 3);
   set(p, OWN+AUTO, 9);
   set(p, OWN+MULTI_CH, 8);
   set(p, OWN+MULTI_MODE, 1);
   for (int t = 0; t < TRACKS; ++t) {
      set(p, O(t, MACHINE), 0);
      set(p, T(t, AMP_DEC), 127);
      set(p, T(t, AMP_REL), 0);
      for (int j = 12; j <= 18; j += 6) {
         const int id = OWN+JOY+t*JOY_PER+j;
         set(p, id, 2); set(p, id+1, 5);
         set(p, id+2, j == 12 ? 4 : 58);   /* distinguish CC1 and CC2 by AMP VOL */
      }
   }
   set(p, OWN+POLY, poly);
   p->reset(p);
   for (int t = 0; t < TRACKS; ++t) note_now(p, poly ? 3 : t, 55+t, 1);
   render(p, 0, -1, 0);
   render(p, 0, -1, 0);
   double ref[TRACKS];
   int hz[TRACKS];
   for (int t = 0; t < TRACKS; ++t) {
      ref[t] = rms(t);
      hz[t] = periods(t);
      CHECK(ref[t] > .0001 && hz[t] > 45, "JOY control note %d, poly %d", t, poly);
   }
   const int channel[] = {2, 3, 7, 8, 15};
   for (int i = 0; i < 5; ++i) {
      const int ch = channel[i];
      const int mask = ch == 15 ? 0 : ch == 7 ? 63 : poly ? (ch == 2 ? 0 : 63) : 1 << (ch == 8 ? 3 : ch);
      for (int j = 0; j < 3; ++j) {
         midi_now(p, (j ? 0xb0 : 0xe0)+ch, j ? j : 127, 127);
         render(p, 0, -1, 0);
         for (int t = 0; t < TRACKS; ++t) {
            const bool moves = (mask >> t) & 1;
            const double level = rms(t)/ref[t];
            const int cycles = periods(t);
            if (j) CHECK(!moves ? level > .9 : j == 1 ? level < .3 : level > .3 && level < .9,
                         "CC%d ch%d, POLY %d, out %d level %g", j, ch+1, poly, t, level);
            else CHECK(moves ? cycles > 1.10*hz[t] : abs(cycles-hz[t]) <= 2,
                       "bend ch%d, POLY %d, out %d cycles %d / %d", ch+1, poly, t, cycles, hz[t]);
         }
         midi_now(p, (j ? 0xb0 : 0xe0)+ch, j, j ? 0 : 64);
      }
   }
   done(p);
}

static void repeated_keys(void) {
   const clap_plugin_t *p = create(44100);
   set(p, OWN+ROUTING, 2);
   set(p, OWN+AUTO, 9);
   set(p, OWN+MULTI_CH, 8);
   set(p, OWN+EDIT, 4);
   for (int t = 0; t < TRACKS; ++t) {
      set(p, O(t, MACHINE), 0);
      set(p, T(t, AMP_DEC), 127);
      set(p, T(t, AMP_REL), 0);
   }
   for (int i = 0; i < 5; ++i) {
      const int ch = i == 1 ? 8 : i == 2 ? 7 : 4;
      set(p, OWN+TR_TRACK+4, 64);
      set(p, OWN+TR_SCALE+4, i == 3 ? 2 : 0);
      p->reset(p);
      /* Keep the transport running. No stop or reset can rescue a
       * missed release between the two attacks and the measurement. */
      Events ev = {0};
      const int second = 0x90+(i == 4 ? 7 : ch), key = i == 3 ? 61 : 60;
      midi_at(&ev, 0, 0x90+ch, 60, 120);
      parameter(&ev, 256, OWN+TR_TRACK+4, 71);
      midi_at(&ev, 400, second, key, 88);
      midi_at(&ev, 640, 0x80+ch, 60, 64);
      midi_at(&ev, 2048, second, key, 0);
      stream_block(p, 0, 4096, 0, 44100, 125, true, &ev);
      stream_block(p, 4096, 4096, 4096, 44100, 125, true, NULL);
      CHECK(energy(4, 1200, 1850) > .001, "premature unison release %d", i);
      CHECK(energy(4, 6000, 8000) < 1e-8, "pending transpose stranded a repeated pitch %d", i);
      render(p, 4, 60, 0);
      CHECK(periods(4) > 180, "transpose missing on next attack %d", i);
   }
   set(p, OWN+TR_TRACK+4, 40);
   p->reset(p);
   midi_now(p, 0x98, 127, 100);
   note_now(p, 0, 60, 1);
   set(p, OWN+EDIT, 0);
   render(p, 0, -1, 0);
   CHECK(tail(4) > .0001, "AUTO TRACK 127 missing");
   midi_now(p, 0x88, 127, 64);
   render(p, 0, -1, 0);
   CHECK(tail(4) < 1e-6 && tail(0) > .0001, "AUTO TRACK 127 release after a note on track 1");
   /* Two different sources forwarding key 127 to track 6, even if a
    * TRIG POS assignment changes before the first release. */
   p->reset(p);
   set(p, OWN+TR_TRACK+4, 64);
   set(p, OWN+TR_TRACK+5, 40);
   set(p, OWN+TRIG_POS, 6);
   set(p, OWN+TRIG_POS+1, 6);
   note_now(p, 0, 127, 1);
   note_now(p, 1, 127, 1);
   set(p, OWN+TRIG_POS, 0);
   note_off(p, 0, 127);
   render(p, 0, -1, 0);
   CHECK(tail(5) > .0001, "second TRIG POS owner lost key 127");
   note_off(p, 1, 127);
   render(p, 0, -1, 0);
   CHECK(tail(5) < 1e-6, "TRIG POS left key 127 sounding");
   for (int first = 0; first < 2; ++first) {
      set(p, OWN+TR_TRACK+5, 64);
      note_now(p, first ? 1 : 5, 60, 1);
      set(p, OWN+TR_TRACK+5, 71);
      note_now(p, first ? 5 : 1, 60, 1);
      note_off(p, 1, 60);
      note_off(p, 5, 60);
      render(p, 0, -1, 0);
      CHECK(tail(5) < 1e-6, "transpose while TRIG POS and MIDI overlap, order %d", first);
   }
   set(p, OWN+TRIG_POS+1, 0);
   set(p, OWN+MULTI_MODE, 1);
   set(p, OWN+SPLIT_KEY, 64);
   set(p, OWN+SPLIT_TRACK, 2);
   note_now(p, 7, 56, 1);
   set(p, OWN+SPLIT_KEY, 48);
   set(p, OWN+MULTI_CH, 11);
   note_off(p, 7, 56);
   render(p, 0, -1, 0);
   CHECK(tail(0) < 1e-6 && tail(1) < 1e-6, "release after a split and channel change");
   note_now(p, 2, 60, 1);
   set(p, OWN+ARP+2*ARP_PER, 1);
   note_now(p, 2, 67, 1);
   note_off(p, 2, 60);
   note_off(p, 2, 67);
   set(p, OWN+ARP+2*ARP_PER, 0);
   render(p, 0, -1, 0);
   CHECK(tail(2) < 1e-6, "switching ARP on over a held key left a direct note");
   done(p);
}

/* The sequencer and TRIG POS both insert notes in step order. A chord
 * forwarded from the keyboard keeps playing when the host stops. */
static void transport_chord(void) {
   const clap_plugin_t *p = create(44100);
   set(p, OWN+ROUTING, 2);
   set(p, OWN+AUTO, 0);
   set(p, O(1, MACHINE), 0);
   set(p, T(1, AMP_DEC), 127);
   set(p, T(1, AMP_REL), 0);
   set(p, OWN+TRIG_POS+4, 2);
   set(p, OWN+ARP+ARP_PER, 1);
   set(p, OWN+ARP+ARP_PER+1, 0);
   p->reset(p);
   Events ev = {0};
   midi_at(&ev, 100, 0x94, 60, 110);
   midi_at(&ev, 140, 0x94, 67, 110);
   ev.v[ev.n++].tr = transport_at(2100, 0, 125, false);
   stream_block(p, 0, 4096, 0, 44100, 125, true, &ev);
   stream_block(p, 4096, 4096, 0, 44100, 125, false, NULL);
   CHECK(energy(1, 1300, 1900) > .001 && energy(1, 5200, 8192) > .001,
         "host stop cut the keyboard arpeggio through TRIG POS");
   note_off(p, 4, 60);
   note_off(p, 4, 67);
   render(p, 0, -1, 0);
   CHECK(tail(1) < 1e-6, "forwarded ARP kept playing after key-up");
   /* Play 60 and 79 in TRUE order. Step 2 adds another 60, then a
    * transport event removes only that entry. At 125 BPM a clock is
    * exactly 882 samples. The second pitch is almost three times as high. */
   for (int mode = 1; mode <= 3; ++mode) {
      uint8_t b[MX_PATTERN_SIZE];
      mx_pattern_clear(b);
      b[XP_LENGTH] = 8;
      b[XP_AMP+15] = b[XP_NONE+15] = b[XP_FILT+15] = b[XP_LFO+15] = 2;
      b[XP_PITCH+65] = 60;
      b[XP_ARP_MODE+1] = (uint8_t)mode;
      b[XP_ARP_SPEED+1] = b[XP_ARP_PLAY+1] = 0;
      pat_send(p, 0, b);
      p->reset(p);
      ev.n = 0;
      midi_at(&ev, 100, 0x94, 60, 110);
      midi_at(&ev, 140, 0x94, 79, 110);
      stream_block(p, 0, 4096, 0, 44100, 125, true, &ev);
      ev.n = 0;
      ev.v[ev.n++].tr = transport_at(2100, 0, 125, false);
      stream_block(p, 4096, 4096, 4096, 44100, 125, true, &ev);
      stream_block(p, 8192, 4096, 0, 44100, 125, false, NULL);
      int changes[4] = {0};
      for (int j = 0; j < 4; ++j) {
         const int from = 4096 + 2100 + 882*(j+1);
         for (int i = from+200; i < from+800; ++i) changes[j] += (out[1][i] < 0) != (out[1][i-1] < 0);
      }
      CHECK(changes[0] > 0 && changes[2] > 0 && changes[1] > 1.5*changes[0] && changes[3] > 1.5*changes[2],
            "ARP %d lost TRUE order at stop, crossings %d %d %d %d", mode, changes[0], changes[1], changes[2], changes[3]);
      note_off(p, 4, 60);
      note_off(p, 4, 79);
      render(p, 0, -1, 0);
      CHECK((tail(1) > .001) == (mode == 2), "only SID latches a keyboard chord, ARP %d", mode);
   }
   done(p);
}

/* A real-time host can turn a loop or change tempo inside a buffer.
 * Cutting at every loop edge or using a different block size must produce
 * the same six outputs. The negative start also exercises pre-roll. */
enum { RUN_LOOP, RUN_RAMP, RUN_SHORT };
static void transport_render(const clap_plugin_t *p, int size, int kind) {
   p->reset(p);
   if (kind == RUN_SHORT) set(p, OWN+PAT_NUMBER, 0);
   const bool ramp = kind == RUN_RAMP;
   const int loop = kind == RUN_SHORT ? 29 : 5292;
   for (int i = 0; i < FRAMES; ) {
      int n = FRAMES-i < size ? FRAMES-i : size;
      const double inc = ramp ? 120.0/FRAMES : 0;
      const double bpm = ramp ? 120 : kind == RUN_SHORT ? 60.0*44100/32768 : 250;
      double beat = i*(bpm + (i-1)*inc/2)/(60*44100);
      if (!ramp) {
         beat = (i%loop)*bpm/(60*44100) - (kind == RUN_SHORT ? 0 : .25);
         if (size == 127 && i%loop + n > loop) n = loop-i%loop;
      }
      clap_event_transport_t tr = transport_at(0, beat, bpm+i*inc, true);
      tr.tempo_inc = inc;
      if (!ramp) {
         tr.flags |= CLAP_TRANSPORT_IS_LOOP_ACTIVE;
         tr.loop_start_beats = kind == RUN_SHORT ? 0 : -CLAP_BEATTIME_FACTOR/4;
         tr.loop_end_beats = kind == RUN_SHORT ? 29*(CLAP_BEATTIME_FACTOR/32768) : CLAP_BEATTIME_FACTOR/4;
      }
      Events ev = {0};
      if (!i && kind == RUN_SHORT) parameter(&ev, 5, OWN+PAT_NUMBER, 1);
      transport_block(p, i, n, &tr, ev.n ? &ev : NULL);
      i += n;
   }
   if (kind == RUN_SHORT) CHECK(get(p, OWN+TR_TRACK) == 71, "short loop missed the queued change");
}
static void transport_changes(void) {
   const clap_plugin_t *p = create(44100);
   set(p, OWN+ROUTING, 2);
   set(p, OWN+AUTO, 0);
   for (int t = 0; t < TRACKS; ++t) {
      set(p, O(t, MACHINE), 0);
      set(p, T(t, AMP_DEC), 127);
      set(p, T(t, AMP_REL), 0);
   }
   uint8_t b[MX_PATTERN_SIZE];
   mx_pattern_clear(b);
   b[XP_LENGTH] = 8;
   for (int t = 0; t < 3; ++t) {
      b[XP_PITCH + t*64] = 58+t;
      b[XP_AMP + t*8+7] = b[XP_NONE + t*8+7] = 1;
      if (t != 2) b[XP_FILT + t*8+7] = b[XP_LFO + t*8+7] = 1;
   }
   b[XP_SLOTS+1] = 32;   /* AMP VOL slide */
   b[XP_LOCKS] = 100;
   b[XP_LOCKS+5] = 20;
   b[XP_SLIDE+7] = 1;
   b[XP_ARP_MODE+1] = 2;   /* a SID chord can keep playing after its releases */
   b[XP_ARP_SPEED+1] = 0;
   b[XP_CHORD+15] = b[XP_CHORDS+1] = 1;
   b[XP_CHORD_LIST] = 67*2;
   b[XP_CHORD_LIST+1] = 1<<6;
   pat_send(p, 0, b);
   b[XP_TR_TRACK] = 7;
   pat_send(p, 1, b);
   p->reset(p);
   Events ev = {0};
   midi_at(&ev, 33, 0x94, 60, 127);
   parameter(&ev, 283, OWN+PAT_NUMBER, 1);
   /* Both sides of the seek are in MIDI clock 1. The pending pattern
    * must still take effect, without the old note, slide or AMP trig. */
   ev.v[ev.n++].tr = transport_at(1234, .07, 125, true);
   stream_block(p, 0, 4096, 0, 44100, 125, true, &ev);
   CHECK(get(p, OWN+TR_TRACK) == 71, "seek with a queued change");
   for (int t = 0; t < 3; ++t)
      CHECK(energy(t, 500, 1200) > .001 && energy(t, 3100, 4096) < 1e-8, "seek left track %d sounding", t);
   CHECK(energy(4, 3100, 4096) > .001, "seek cut a live key");
   ev.n = 0;
   ev.v[ev.n++].tr = transport_at(100, 0, 125, false);
   ev.v[ev.n++].tr = transport_at(700, 0, 125, true);
   ev.v[ev.n++].tr = transport_at(1900, 0, 125, false);
   stream_block(p, 0, 4096, 0, 44100, 125, false, &ev);
   CHECK(energy(0, 1000, 1800) > .001 && energy(0, 3500, 4096) < 1e-8, "in-buffer restart or stop");
   CHECK(energy(4, 3500, 4096) > .001, "stop cut a live key");
   note_off(p, 4, 60);
   render(p, 0, -1, 0);
   for (int t = 0; t < TRACKS; ++t) CHECK(tail(t) < 1e-6, "post-stop track %d", t);
   static float reference[6][FRAMES];
   for (int kind = RUN_LOOP; kind <= RUN_SHORT; ++kind) {
      transport_render(p, 127, kind);
      CHECK(energy(0, 4000, FRAMES) > .01, "silent transport test");
      memcpy(reference, out, sizeof out);
      transport_render(p, 4096, kind);
      CHECK(!memcmp(reference, out, sizeof out), "different block sizes on transport run %d", kind);
   }
   done(p);
}


int main(int argc, char **argv) {
   CHECK(argc > 1, "usage: super_test bundle");
   CHECK(temporary_settings(), "temporary settings directory");
   void *lib = module_open(argv[1]);
   CHECK(lib, "load module");
   const clap_plugin_entry_t *entry = module_symbol(lib, "clap_entry");
   CHECK(entry && entry->init(argv[1]), "entry");
   factory = entry->get_factory("works.reconstruction.monosuper.tracks");
   CHECK(factory && factory->get_plugin_count(factory) == 23, "twenty-three plug-ins");

   {  /* parameters */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
      const uint32_t n = params->count(p);
      CHECK(n == 2 * (TRACKS * NPARAM + OWNED), "%u parameters", n);
      static clap_id seen[2 * (TRACKS * NPARAM + OWNED)];
      for (uint32_t i = 0; i < n; ++i) {
         clap_param_info_t pi;
         CHECK(params->get_info(p, i, &pi), "info %u", i);
         for (uint32_t j = 0; j < i; ++j) CHECK(seen[j] != pi.id, "id %u twice", pi.id);
         seen[i] = pi.id;
         double v;
         CHECK(params->get_value(p, pi.id, &v) && v == pi.default_value && v >= pi.min_value && v <= pi.max_value, "default of %s", pi.name);
         const uint32_t local = pi.id % 2048;
         CHECK(!strncmp(pi.module, pi.id >= 2048 ? "Extended/" : "Normal/", pi.id >= 2048 ? 9 : 7), "range grouping %s", pi.module);
         if (local < OWN) CHECK(pi.name[0] == '1' + (char)(local / STRIDE) && pi.name[1] == ' ', "track in the name: %s", pi.name);
         else CHECK(pi.flags & CLAP_PARAM_IS_AUTOMATABLE, "%s is not automatable: Bitwig would not list it", pi.name);
         if (local >= OWN) for (int k = 0; k <= (int)pi.max_value; ++k) {   /* its own: every value's text reads back */
            char text[64];
            double back = -1;
            CHECK(params->value_to_text(p, pi.id, k, text, sizeof text) && params->text_to_value(p, pi.id, text, &back) && back == k, "%s at %d: %s", pi.name, k, text);
         }
      }
      clap_param_info_t pi;
      info(p, T(2, 0), &pi);
      CHECK(!strcmp(pi.name, "3 PCH2") && !strcmp(pi.module, "Normal/TRACK 3/SYN"), "track 3's first knob: %s in %s", pi.name, pi.module);
      const clap_plugin_remote_controls_t *remote = p->get_extension(p, CLAP_EXT_REMOTE_CONTROLS);
      CHECK(remote && remote->count(p) == TRACKS * 8, "remote pages");
      for (uint32_t i = 0; i < remote->count(p); ++i) {   /* a page holds its own track's parameters, and none that is hidden */
         clap_remote_controls_page_t page;
         CHECK(remote->get(p, i, &page), "page %u", i);
         for (int k = 0; k < CLAP_REMOTE_CONTROLS_COUNT; ++k) {
            if (page.param_ids[k] == CLAP_INVALID_ID) continue;
            info(p, (int)page.param_ids[k], &pi);
            CHECK(page.param_ids[k] / STRIDE == i / 8 && !(pi.flags & CLAP_PARAM_IS_HIDDEN), "page %u holds %s", i, pi.name);
         }
      }
      const clap_plugin_audio_ports_t *ports = p->get_extension(p, CLAP_EXT_AUDIO_PORTS);
      CHECK(ports->count(p, true) == 1 && ports->count(p, false) == 3, "ports");
      done(p);
   }
   {  /* 0.29.0: send automation before the first switch. Save, reopen
       * and compare the active output with an instance without those events. */
      enum { ALT = 2048 };
      const clap_plugin_t *p = create(44100), *q = create(44100);
      const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
      const clap_plugin_params_t *pa = p->get_extension(p, CLAP_EXT_PARAMS);
      Buffer a = {0}, b = {0}, first = {0};
      clap_ostream_t os = {&a, buf_write}, os2 = {&b, buf_write}, start = {&first, buf_write};
      clap_istream_t is = {&a, buf_read}, original = {&first, buf_read};
      CHECK(st->save(p, &start) && first.data[7] == 13, "unused ranges");
      for (int wide = 0; wide < 2; ++wide) {
         if (wide) {
            /* Previously saved with Extended on. The original IDs belong to Extended. */
            uint8_t tail[2 + 24 + 128*6*48] = {0, 2};
            for (int i = 0; i < 12; ++i) tail[2+2*i] = 200;
            memset(tail + 26, 64, sizeof tail - 26);
            first.data[7] = 16;
            buf_write(&start, tail, sizeof tail);
         }
         first.pos = 0;
         CHECK(st->load(p, &original), "initial project");
         first.pos = 0;
         CHECK(st->load(q, &original), "control project");
         set(p, LEVEL, 115.125);
         set(q, LEVEL, 115.125);
         set(p, ALT+O(0, MACHINE), 10);
         set(p, ALT+4, 117.625);
         set(p, ALT+OWN+SWING, 29);
         set(p, ALT+OWN+ARP+1, 84);
         set(p, ALT+OWN+TR_TRACK, 33);
         set(p, ALT+OWN+MUTE, 1);
         set(p, ALT+O(0, OUT_AB), 0);
         set(p, ALT+T(5, LEVEL), 53.75);
         CHECK(get(p, O(0, MACHINE)) == SAW && get(p, ALT+O(0, MACHINE)) == 10 && get(p, OWN+SWING) == 0,
               "inactive automation changed the playing kit");
         static float expected[6][FRAMES];
         q->reset(q);
         render(q, 0, 60, 0);
         CHECK(rms(0) > 0.001, "silent reference");
         memcpy(expected, out, sizeof out);
         p->reset(p);
         idleLane = ALT;
         render(p, 0, 60, 0);
         idleLane = 0;
         CHECK(!memcmp(out, expected, sizeof out), "inactive changes audible with mode %d", wide);
         CHECK(get(p, ALT+LEVEL) == 22.25 && get(p, LEVEL) == 115.125, "process automation");
         a.size = a.pos = 0;
         CHECK(st->save(p, &os) && a.data[7] == 17, "inactive automation missing from state");
         CHECK(st->load(q, &is), "two ranges failed to load");
         CHECK(get(q, ALT+4) == 117.625 && get(q, ALT+T(5, LEVEL)) == 53.75 && get(q, ALT+OWN+SWING) == 29 &&
               get(q, ALT+OWN+ARP+1) == 84 && get(q, ALT+OWN+TR_TRACK) == 33, "inactive controls lost");
         clap_param_info_t pi;
         info(q, ALT+4, &pi);
         CHECK(pi.default_value == (wide ? 0 : 64) && strstr(pi.module, wide ? "Normal/" : "Extended/"), "original lane assignment lost");
         b.size = 0;
         CHECK(st->save(q, &os2) && a.size == b.size && !memcmp(a.data, b.data, b.size), "inactive state round trip");
         double v;
         CHECK(!pa->get_value(q, ALT+NPARAM, &v) && !pa->get_value(q, ALT+OWN+OWNED, &v) &&
               !pa->get_value(q, CLAP_INVALID_ID, &v), "unused lane accepted");
         if (wide) {
            /* Loading a preset exported from a migrated song must not change
             * the lane assignment of an existing Normal song. */
            const clap_plugin_t *r = create(44100);
            const clap_plugin_state_context_t *context = r->get_extension(r, CLAP_EXT_STATE_CONTEXT);
            a.pos = 0;
            CHECK(context && context->load(r, &is, CLAP_STATE_CONTEXT_FOR_PRESET), "preset load");
            CHECK(get(r, LEVEL) == 22.25 && get(r, ALT+LEVEL) == 115.125 && get(r, 4) == 117.625,
                  "preset reassigned automation lanes");
            info(r, 4, &pi);
            CHECK(!strncmp(pi.module, "Normal/", 7), "preset changed module names");
            done(r);
         }
         /* The v17 addition starts just after the wave count in this project. */
         const uint64_t other = first.size - (wide ? 1 + 24 + 128*6*48 : 0) + !wide;
         CHECK(a.data[other] == wide, "original mode");
         set(q, LEVEL, 82);
         a.data[other] = 2;
         a.pos = 0;
         CHECK(!st->load(q, &is), "invalid lane assignment accepted");
         a.data[other] = (uint8_t)wide;
         memset(a.data + other + 2 + MX_KIT_SIZE, 255, 8);
         a.pos = 0;
         CHECK(!st->load(q, &is), "invalid inactive machine accepted");
         memcpy(a.data, b.data, b.size);
         a.pos = 0;
         --a.size;
         CHECK(!st->load(q, &is) && get(q, LEVEL) == 82 && get(q, ALT+4) == 117.625, "cut state changed the kit");
         first.pos = 0;
         CHECK(st->load(q, &original) && get(q, ALT+O(0, MACHINE)) == SAW, "old state retained a second kit");
      }
      free(first.data);
      free(a.data);
      free(b.data);
      done(p);
      done(q);
   }
   {  /* 0.28.0: v16 with an inverted filter and a step after 16. */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_params_t *pa = p->get_extension(p, CLAP_EXT_PARAMS);
      const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
      Buffer a = {0}, b = {0};
      clap_ostream_t os = {&a, buf_write}, os2 = {&b, buf_write};
      clap_istream_t is = {&a, buf_read};
      CHECK(st->save(p, &os) && a.data[7] == 13, "normal project");
      uint8_t tail[2 + 24 + 128*6*48] = {0, 2};
      for (int i = 1; i < 12; ++i) tail[2+2*i] = 200;
      memset(tail + 26, 64, sizeof tail - 26);
      tail[26+47] = 76;
      a.data[7] = 16;
      buf_write(&os, tail, sizeof tail);
      CHECK(st->load(p, &is) && st->save(p, &os2) && a.size == b.size && !memcmp(a.data,b.data,b.size), "expanded state round trip");
      const uint64_t start = a.size - sizeof tail;
      a.data[start+3] = 2;
      a.pos = 0;
      CHECK(!st->load(p, &is), "accepted invalid key tracking");
      a.data[start+3] = 0;
      a.data[start+26] = 128;
      a.pos = 0;
      CHECK(!st->load(p, &is), "accepted invalid arp step");
      a.data[start+26] = 64;
      a.pos = 0;
      a.size--;
      CHECK(!st->load(p, &is), "accepted truncated v16");
      double v = -999;
      char t[128] = {0};
      CHECK(pa->text_to_value(p, 29, "0%", &v) && v == 64, "DFB zero %g", v);
      CHECK(pa->text_to_value(p, 29, "+100%", &v) && v == 96, "DFB unity %g", v);
      CHECK(pa->text_to_value(p, 29, "-99%", &v) && v == 0, "DFB negative %g", v);
      CHECK(pa->text_to_value(p, 27, "2/1", &v) && v == 127, "extended delay %g", v);
      CHECK(pa->text_to_value(p, 39, "off", &v) && v == 0, "depth off");
      CHECK(pa->text_to_value(p, 39, "-32", &v) && v == 32, "negative depth %g", v);
      CHECK(pa->value_to_text(p, OWN+SWING, 15, t, sizeof t) && !strcmp(t, "50%"), "swing center %s", t);
      CHECK(pa->text_to_value(p, OWN+SWING, "20%", &v) && v == 0, "early swing %g", v);
      CHECK(pa->text_to_value(p, OWN+ARP+1, "384", &v) && v == 95, "arp clocks %g", v);
      CHECK(pa->text_to_value(p, OWN+ARP+5, "64", &v) && v == 15, "arp length %g", v);
      set(p, O(0, MACHINE), 9);
      CHECK(pa->text_to_value(p, 0, "freeze", &v) && v == 127, "reverb freeze %g", v);
      set(p, O(0, MACHINE), SID);
      CHECK(pa->text_to_value(p, 6, "8 kHz", &v) && v > 126.4, "SID MFRQ %g", v);
      set(p, O(0, MACHINE), BBOX);
      CHECK(pa->text_to_value(p, 1, "100%", &v) && v == 127, "BBOX start %g", v);
      set(p, 1, 127);
      p->reset(p);
      render(p, 0, 60, 1);
      CHECK(isfinite(rms(0)), "invalid output after v16 load");
      free(a.data);
      free(b.data);
      done(p);
   }
   {  /* 0.28.1: positive feedback keeps the wet signal. The final
       * resampler must stay in range even with hot, fully wet repeats. */
      const int rates[] = {44100, 48000, 96000};
      for (int r = 0; r < 3; ++r) {
         const clap_plugin_t *p = create(rates[r]);
         const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
         Buffer a = {0};
         clap_ostream_t os = {&a, buf_write};
         clap_istream_t is = {&a, buf_read};
         set(p, O(0, MACHINE), 10);
         set(p, O(0, INPUT), 3);
         set(p, 0, 0); set(p, 1, 0); set(p, 3, 127); set(p, 6, 127); set(p, 7, 64);
         CHECK(st->save(p, &os) && a.data[7] == 13, "normal chorus");
         uint8_t tail[2 + 24 + 128*6*48] = {0, 2};
         for (int i = 0; i < 12; ++i) tail[2+2*i] = 200;
         memset(tail + 26, 64, sizeof tail - 26);
         a.data[7] = 16;
         buf_write(&os, tail, sizeof tail);
         CHECK(st->load(p, &is), "extended chorus");
         double level[2];
         for (int i = 0; i < 2; ++i) {
            set(p, 4, i ? 127 : 0);
            p->reset(p);
            render(p, 0, -1, 1);
            for (int c = 0; c < 2; ++c) {
               if (!i) level[c] = rms(c);
               else CHECK(level[c] > 0.01 && fabs(20*log10(rms(c)/level[c])) < 1.5,
                          "chorus at %d, channel %d: -99%% %g, +99%% %g", rates[r], c, level[c], rms(c));
            }
         }
         free(a.data);
         done(p);
      }
   }
   {  /* 0.27.0: a saved chorus-only project keeps its original positions and gain law. */
      const clap_plugin_t *p = create(44100), *q = create(44100);
      const clap_plugin_params_t *pa = p->get_extension(p, CLAP_EXT_PARAMS);
      const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
      enum { CHORUS = 10, FB = 4 };
      const int id = T(0, FB);
      set(p, O(0, MACHINE), CHORUS);
      set(p, O(0, INPUT), 3);
      set(p, O(0, OUT_AB), 1);
      set(p, id, 96);
      set(q, O(0, MACHINE), CHORUS);
      Buffer a = {0}, b = {0};
      clap_ostream_t os = {&a, buf_write}, os2 = {&b, buf_write};
      clap_istream_t is = {&a, buf_read};
      CHECK(st->save(p, &os) && a.data[7] == 13, "normal range by default");
      const uint8_t tail[2] = {0, 1};
      a.data[7] = 15;
      buf_write(&os, tail, sizeof tail);
      CHECK(st->load(p, &is) && get(p, id) == 96, "loading a bipolar project moved FB");
      CHECK(st->save(p, &os2) && b.size == a.size && !memcmp(a.data, b.data, b.size), "extended project round trip");
      clap_param_info_t pi;
      info(p, id, &pi);
      CHECK(pi.default_value == 64 && pi.min_value == 0 && pi.max_value == 127, "extended FB default or range");
      char t[CLAP_NAME_SIZE];
      CHECK(pa->value_to_text(q, id, 0, t, sizeof t) && !strcmp(t, "0.0 (−0.8%)"), "another instance's FB changed: %s", t);
      CHECK(pa->value_to_text(p, id, 32, t, sizeof t) && !strcmp(t, "-32.0 (−49.5%)"), "negative feedback: %s", t);
      CHECK(pa->value_to_text(p, id, 64, t, sizeof t) && !strcmp(t, "0.0 (0.0%)"), "zero feedback: %s", t);
      CHECK(pa->value_to_text(p, id, 127, t, sizeof t) && !strcmp(t, "+63.0 (+99.0%)"), "positive feedback: %s", t);
      double v = -1;
      CHECK(pa->text_to_value(p, id, "+32", &v) && v == 96, "signed FB: %g", v);
      CHECK(pa->text_to_value(p, id, "-99%", &v) && v == 0, "negative end: %g", v);
      CHECK(pa->text_to_value(p, id, "0%", &v) && v == 64, "zero: %g", v);
      CHECK(pa->text_to_value(p, id, "+99%", &v) && v == 127, "positive end: %g", v);
      CHECK(!pa->text_to_value(p, id, "100%", &v) && !pa->text_to_value(p, id, "-100%", &v), "FB past an end");
      p->reset(p);
      render(p, 0, -1, 1);
      const double plus = rms(0);
      set(p, id, 64);
      p->reset(p);
      render(p, 0, -1, 1);
      const double zero = rms(0);
      set(p, id, 32);
      p->reset(p);
      render(p, 0, -1, 1);
      CHECK(plus > 1e-4 && zero > 1.1 * plus && rms(0) > 1.1 * zero, "chorus feed at +32, 0, -32: %g %g %g", plus, zero, rms(0));
      set(p, O(5, MACHINE), CHORUS);
      CHECK(get(p, T(5, FB)) == 64, "new chorus on track 6 did not start at zero");
      a.pos = 0;
      --a.size;
      CHECK(!st->load(p, &is), "truncated extended state accepted");
      a.pos = 0;
      a.data[a.size++] = 2;
      CHECK(!st->load(p, &is) && get(p, id) == 32, "unknown flag accepted or changed FB");
      a.pos = 0;
      a.data[7] = 13;
      a.size -= 2;
      CHECK(st->load(p, &is) && get(p, id) == 96, "load regular state");
      info(p, id, &pi);
      CHECK(pi.default_value == 0 && pa->value_to_text(p, id, 0, t, sizeof t) && !strcmp(t, "0.0 (−0.8%)"), "standard FB after load: %s", t);
      p->reset(p);
      render(p, 0, -1, 1);
      CHECK(rms(0) > 1.1 * plus, "same raw position, standard feedback was not restored");
      free(a.data);
      free(b.data);
      done(q);
      done(p);
   }
   {  /* Setup controls keep their raw values and accept useful units from a host. */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_params_t *pa = p->get_extension(p, CLAP_EXT_PARAMS);
      char t[CLAP_NAME_SIZE];
      double v = -1;
      CHECK(pa->value_to_text(p, OWN + SPLIT_KEY, 60, t, sizeof t) && !strcmp(t, "60 (C4)"), "split: %s", t);
      CHECK(pa->text_to_value(p, OWN + SPLIT_KEY, "C#4", &v) && v == 61, "split typed: %g", v);
      CHECK(!pa->text_to_value(p, OWN + SPLIT_KEY, "60xyz", &v) && !pa->text_to_value(p, OWN + SPLIT_KEY, "G#9", &v), "invalid split key");
      CHECK(pa->text_to_value(p, OWN + TR, "-1 oct", &v) && v == 52 &&
            pa->text_to_value(p, OWN + TR_TRACK + 5, "+7 st", &v) && v == 71, "typed transpose: %g", v);
      CHECK(!pa->text_to_value(p, OWN + TR, "1/2", &v) && !pa->text_to_value(p, OWN + TR_TRACK, "+64", &v) &&
            !pa->text_to_value(p, OWN + SWING, "60 ms", &v) && !pa->text_to_value(p, OWN + ARP + 3, "2 oct", &v), "invalid number or unit");
      CHECK(pa->value_to_text(p, OWN + MENV_ATK, 0, t, sizeof t) && !strcmp(t, "0 (0.73 ms)"), "attack: %s", t);
      CHECK(pa->value_to_text(p, OWN + MENV_SUS, 64, t, sizeof t) && !strcmp(t, "64 (−24.1 dB)"), "sustain: %s", t);
      CHECK(pa->text_to_value(p, OWN + MENV_SUS, "-24.1 dB", &v) && v == 64, "sustain typed: %g", v);
      CHECK(!pa->text_to_value(p, OWN + MENV_SUS, "12 dB", &v), "positive sustain became a raw value");
      CHECK(pa->text_to_value(p, OWN + ARP + 4, "3 oct", &v) && v == 2, "ARP range typed: %g", v);
      CHECK(pa->value_to_text(p, OWN + MENV_REL, 127, t, sizeof t) && !strcmp(t, "127 (holds)"), "release: %s", t);
      CHECK(pa->value_to_text(p, OWN + ARP + 1, 5, t, sizeof t) && !strcmp(t, "6 (1/16)"), "ARP SPD: %s", t);
      CHECK(pa->value_to_text(p, OWN + ARP + 5, 7, t, sizeof t) && !strcmp(t, "8 (1/2)"), "ARP LEN: %s", t);
      CHECK(pa->text_to_value(p, OWN + ARP + 1, "1/8", &v) && v == 11, "ARP SPD typed: %g", v);
      set(p, OWN + ARP + 1, 11);
      CHECK(pa->value_to_text(p, OWN + ARP + 5, 7, t, sizeof t) && !strcmp(t, "8 (1 bar)"), "ARP LEN at SPD 12: %s", t);
      CHECK(pa->text_to_value(p, OWN + ARP + 5, "1/2", &v) && v == 3, "ARP LEN typed: %g", v);
      CHECK(pa->value_to_text(p, OWN + JOY + 2, 127, t, sizeof t) && !strcmp(t, "+63 (+2.01 st)"), "JOY pitch: %s", t);
      CHECK(pa->text_to_value(p, OWN + JOY + 1, "7/12", &v) && v == 2, "JOY pitch destination: %g", v);
      CHECK(pa->text_to_value(p, OWN + JOY + 2, "+2.01 st", &v) && v == 127, "JOY pitch typed: %g", v);
      set(p, OWN + JOY, 1);
      CHECK(pa->value_to_text(p, OWN + JOY + 2, 127, t, sizeof t) && !strcmp(t, "+63"), "JOY off pitch: %s", t);
      CHECK(pa->text_to_value(p, OWN + JOY + 1, "subx", &v) && v == 4 && !pa->text_to_value(p, OWN + JOY + 1, "-", &v) &&
            !pa->text_to_value(p, OWN + JOY + 2, "2 st", &v), "JOY saw destination or ADD");
      CHECK(!pa->text_to_value(p, 2048 + OWN + JOY + 1, "subx", &v), "JOY destination crossed modes");
      done(p);
   }
   {  /* a note's channel is its track; the outputs */
      for (int ch = 0; ch < 8; ++ch) {
         const clap_plugin_t *p = create(44100);
         render(p, ch, 60, 0);
         CHECK(loud() == (ch <= TRACKS ? 3 : 0), "channel %d: outputs %x", ch + 1, loud());   /* 7 is MULTI TRIG's */
         done(p);
      }
      const clap_plugin_t *p = create(44100);
      set(p, O(0, OUT_AB), 0);
      set(p, O(0, OUT_CD), 1);
      render(p, 0, 60, 0);
      CHECK(loud() == 0xc, "track 1 on CD: outputs %x", loud());
      set(p, O(0, OUT_EF), 1);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x3c, "track 1 on CD and EF: outputs %x", loud());
      done(p);
      for (int t = 0; t < TRACKS; ++t) {
         p = create(44100);
         set(p, OWN + ROUTING, 2);
         render(p, t, 60, 0);
         CHECK(loud() == 1 << t, "6xMONO, track %d: outputs %x", t + 1, loud());
         done(p);
      }
   }
   {  /* the auto track channel; 6xMONO, so output n is track n */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + EDIT, 3);
      CHECK(get(p, OWN + AUTO) == 1, "the auto track channel is %g", get(p, OWN + AUTO));
      render(p, 0, 60, 0);
      CHECK(loud() == 1 << 3, "channel 1 with track 4 shown: outputs %x", loud());
      p->reset(p);
      render(p, 1, 60, 0);
      CHECK(loud() == 1 << 1, "channel 2 is track 2 still: outputs %x", loud());
      set(p, OWN + AUTO, 0);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 1, "off, channel 1 is track 1: outputs %x", loud());
      set(p, OWN + AUTO, 9);
      p->reset(p);
      render(p, 8, 60, 0);
      CHECK(loud() == 1 << 3, "the unit's channel 9: outputs %x", loud());
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 1, "and channel 1 is track 1 then: outputs %x", loud());
      /* a held note, another track shown, the key let go: the note ends where it began */
      set(p, OWN + AUTO, 1);
      set(p, OWN + EDIT, 2);
      set(p, T(2, AMP_DEC), 127);
      set(p, T(2, AMP_REL), 0);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 1 << 2 && tail(2) > 1e-3, "a held note on track 3: outputs %x, its end %g", loud(), tail(2));
      set(p, OWN + EDIT, 4);
      render(p, 0, -1, 0);
      CHECK(tail(2) > 1e-3, "it holds while another track is shown: %g", tail(2));
      note_off(p, 0, 60);
      render(p, 0, -1, 0);
      CHECK(tail(2) < 1e-5, "its note-off reached it: %g", tail(2));
      done(p);
   }
   {  /* NEIBOR: the track before; tracks 4 and 1 hear track 3, as on the emulated unit; nothing hears track 6 */
      static const int pair[9][3] = {{0, 1, 1}, {1, 2, 1}, {2, 3, 1}, {3, 4, 1}, {4, 5, 1}, {2, 0, 1}, {5, 0, 0}, {5, 3, 0}, {5, 1, 0}};   /* source, effect, heard */
      for (int i = 0; i < 9; ++i) {
         const int from = pair[i][0], t = pair[i][1];
         const clap_plugin_t *p = create(44100);
         set(p, O(t, MACHINE), THRU);
         set(p, O(t, INPUT), 0);
         set(p, O(t, OUT_AB), 0);
         set(p, O(t, OUT_EF), 1);
         set(p, O(from, OUT_AB), 0);
         render(p, from, 60, 0);
         CHECK(loud() == (pair[i][2] ? 0x30 : 0), "NEIBOR on track %d, track %d playing: outputs %x", t + 1, from + 1, loud());
         done(p);
      }
      /* and when: track 3 reaches track 4 as late as its buses reach the outputs, two blocks after track 4 reaches 5 */
      int start[2];
      for (int i = 0; i < 2; ++i) {
         const clap_plugin_t *p = create(44100);
         set(p, O(3 + i, MACHINE), THRU);
         set(p, O(3 + i, INPUT), 0);
         set(p, O(2 + i, OUT_AB), 0);
         render(p, 2 + i, 60, 0);
         for (start[i] = 0; start[i] < FRAMES && out[0][start[i]] == 0; ++start[i]) {}
         done(p);
      }
      CHECK(start[0] == start[1] + 32 && start[0] < FRAMES, "track 3 into 4 starts at %d, track 4 into 5 at %d", start[0], start[1]);
   }
   for (int fx = THRU; fx <= FLANGER; ++fx) {  /* stereo input through every fresh effect, no note */
      const clap_plugin_t *p = create(44100);
      set(p, O(4, MACHINE), fx);
      CHECK(get(p, O(4, INPUT)) == 3 && get(p, T(4, 7)) == 64, "FX %d input defaults", fx);
      set(p, O(4, OUT_AB), 0);
      set(p, O(4, OUT_CD), 1);
      render(p, 0, -1, 0);
      CHECK(loud() == 0, "FX %d no input: outputs %x", fx, loud());
      render(p, 0, -1, 1);
      CHECK(loud() == 0xc, "FX %d input on CD: outputs %x", fx, loud());
      done(p);
   }
   {  /* MACHINE */
      const clap_plugin_t *p = create(44100);
      clap_param_info_t pi;
      set(p, T(0, 4), 99);
      set(p, T(0, AMP_DEC), 20);
      callbacks = info_rescans = 0;
      set(p, O(0, MACHINE), PULS);
      info(p, T(0, 4), &pi);
      CHECK(!strcmp(pi.name, "1 PW") && get(p, T(0, 4)) == 64 && pi.default_value == 64, "PULS on track 1: %s at %g", pi.name, get(p, T(0, 4)));
      CHECK(info_rescans == 1, "%d info rescans", info_rescans);
      CHECK(get(p, T(0, AMP_DEC)) == 64 && get(p, T(0, 16 + 1)) == 127 && get(p, T(0, 24 + 5)) == 28 && get(p, T(0, 32 + 5)) == 64,
            "the unit's assign puts AMP, FILT, EFX and the LFOs at their defaults: DEC %g", get(p, T(0, AMP_DEC)));
      set(p, T(0, LEVEL), 99);
      set(p, O(0, MACHINE), THRU);
      CHECK(get(p, T(0, LEVEL)) == 99, "and leaves the level: %g", get(p, T(0, LEVEL)));
      set(p, T(0, LEVEL), 127);
      CHECK(get(p, T(0, AMP_DEC)) == 127 && get(p, T(0, AMP_REL)) == 127, "an effect is held open");
      info(p, T(1, 4), &pi);
      CHECK(!strcmp(pi.name, "2 PW"), "track 2 is as it was: %s", pi.name);
      /* a parameter reaches its own track only */
      set(p, T(3, LEVEL), 17);
      for (int t = 0; t < TRACKS; ++t) CHECK(get(p, T(t, LEVEL)) == (t == 3 ? 17 : 127), "LEVEL of track %d: %g", t + 1, get(p, T(t, LEVEL)));
      done(p);
   }
   {  /* state */
      const clap_plugin_t *p = create(44100), *q = create(44100);
      const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
      set(p, O(1, MACHINE), THRU);
      set(p, O(1, INPUT), 0);
      set(p, O(1, OUT_CD), 1);
      set(p, O(5, MACHINE), SAW);
      set(p, T(5, 0), 90);
      set(p, T(0, LEVEL), 80);
      set(p, OWN + ROUTING, 1);
      set(p, OWN + MULTI_CH, 12);
      set(p, OWN + MULTI_MODE, 1);
      set(p, OWN + SPLIT_KEY, 48);
      set(p, OWN + SPLIT_TRACK, 2);
      set(p, OWN + MENV_ATK, 33);
      set(p, OWN + MENV_REL, 44);
      set(p, OWN + TRIG_POS + 3, 6);
      set(p, OWN + PORTA + 2, 0);
      set(p, OWN + LEGATO + TRACKS + 4, 0);
      set(p, OWN + MUTE + 4, 1);
      set(p, OWN + PAT_LINK, 0);
      set(p, T(3, NUMBER), 9);
      set(p, OWN + TR_TRACK + 2, 64 - 7);
      set(p, OWN + TR_SCALE + 2, 3);
      set(p, T(2, BEND), 5);
      set(p, OWN + JOY + JOY_PER * 2 + 14, 64 + 20);
      set(p, OWN + SWING, 17);
      set(p, OWN + ARP + ARP_PER * 2, 2);
      set(p, OWN + ARP + ARP_PER * 2 + 1, 11);
      set(p, OWN + ARP + ARP_PER * 2 + 6, 0);
      uint8_t kept[MX_KIT_SIZE], back[MX_KIT_SIZE];
      kit_of(p, 9, kept);
      memcpy(kept, "MINE", 5);
      kept[0x0b] = 33;
      kit_send(p, 9, kept);   /* a kit in the memory: the state keeps it */
      command(p, MX_SAVE_KIT, 127);
      static uint8_t pat[MX_PATTERN_SIZE], pat_back[MX_PATTERN_SIZE];
      pat_of(p, 7, pat);
      pat[XP_KIT] = 3;         /* a pattern received, with a kit of its own and something on a MIDI track: the state keeps both */
      pat[0xc0] = 0x5a;
      pat[XP_AMP + 8] = 0x11;
      pat_send(p, 7, pat);
      Buffer a = {0}, b = {0};
      clap_ostream_t os = {&a, buf_write};
      clap_istream_t is = {&a, buf_read};
      CHECK(state->save(p, &os) && a.size > 8 && !memcmp(a.data, "MTSU", 4), "save");
      CHECK(state->load(q, &is), "load");
      os.ctx = &b;
      CHECK(state->save(q, &os) && b.size == a.size && !memcmp(a.data, b.data, a.size), "the state loaded is the state saved");
      kit_of(q, 9, back);
      CHECK(!memcmp(kept, back, MX_KIT_SIZE), "the kit memory after the load");
      pat_of(q, 7, pat_back);
      CHECK(!memcmp(pat, pat_back, MX_PATTERN_SIZE), "the pattern received, its kit and its MIDI track after the load");
      kit_of(q, 127, back);
      CHECK(back[0x1c1 + 1] == 12 && back[0x11 + 72 * 5] == 90, "and the kit saved from the parameters: track 2's machine %d, track 6's UNIL %d", back[0x1c1 + 1], back[0x11 + 72 * 5]);
      clap_param_info_t pi;
      info(q, T(5, 0), &pi);
      CHECK(!strcmp(pi.name, "6 UNIL") && get(q, T(5, 0)) == 90 && get(q, O(1, INPUT)) == 0, "track 6 after the load: %s", pi.name);
      CHECK(get(q, OWN + MULTI_CH) == 12 && get(q, OWN + MULTI_MODE) == 1 && get(q, OWN + SPLIT_KEY) == 48 && get(q, OWN + SPLIT_TRACK) == 2
            && get(q, OWN + MENV_ATK) == 33 && get(q, OWN + MENV_REL) == 44 && get(q, OWN + TRIG_POS + 3) == 6, "MULTI TRIG and TRIG POS after the load");
      CHECK(get(q, OWN + PORTA + 2) == 0 && get(q, OWN + PORTA + 3) == 1 && get(q, OWN + LEGATO + TRACKS + 4) == 0 && get(q, OWN + LEGATO + 4) == 1, "KIT > TRIG after the load");
      CHECK(get(q, OWN + MUTE + 4) == 1 && get(q, OWN + MUTE + 3) == 0, "the mutes after the load");
      CHECK(get(q, OWN + TR_TRACK + 2) == 64 - 7 && get(q, OWN + TR_SCALE + 2) == 3 && get(q, OWN + TR_KEY + 2) == 0, "TRANSPOSE after the load");
      CHECK(get(q, OWN + JOY + JOY_PER * 2 + 1) == 5 && get(q, T(2, BEND)) == 5 && get(q, OWN + JOY + JOY_PER * 2 + 14) == 64 + 20, "the joystick's rows after the load");
      set(q, OWN + SPLIT_KEY, 48);   /* a flush: the parameters show what the pattern holds */
      CHECK(get(q, OWN + TR_TRACK + 2) == 64 - 7 && get(q, OWN + TR_SCALE + 2) == 3, "the pattern's own TRANSPOSE after the load: %g", get(q, OWN + TR_TRACK + 2));
      CHECK(get(q, OWN + SWING) == 17, "the pattern's swing after the load: %g", get(q, OWN + SWING));
      CHECK(get(q, OWN + ARP + ARP_PER * 2) == 2 && get(q, OWN + ARP + ARP_PER * 2 + 1) == 11 && get(q, OWN + ARP + ARP_PER * 2 + 6) == 0 && get(q, OWN + ARP + ARP_PER * 3 + 1) == 5,
            "the pattern's arpeggiators after the load: %g %g", get(q, OWN + ARP + ARP_PER * 2), get(q, OWN + ARP + ARP_PER * 2 + 1));
      static float first[6][FRAMES];
      p->reset(p);   /* the kits went in and out through blocks of sound, more on one than on the other */
      q->reset(q);
      render(p, 0, 60, 0);
      memcpy(first, out, sizeof first);
      CHECK(loud() == 0xf, "track 1 on AB, through track 2's THRU on AB and CD: outputs %x", loud());
      render(q, 0, 60, 0);
      CHECK(!memcmp(first, out, sizeof first), "the loaded one sounds as the saved one");
      /* refused: cut short, one byte more, another magic, a track's own state, a kit of fewer bytes than a kit has */
      for (int k = 0; k < 5; ++k) {
         Buffer bad = {malloc(a.size + 1), a.size, 0, a.size + 1};
         memcpy(bad.data, a.data, a.size);
         if (k == 0) bad.size -= 5;
         if (k == 1) bad.data[bad.size++] = 0;
         if (k == 2) bad.data[3] = 'X';
         if (k == 3) bad.data[HEAD + 4] ^= 1;   /* track 1's state under another machine's name */
         if (k == 4) {   /* the kit memory: the image the parameters came from, cut to 100 bytes and packed again */
            uint64_t at = HEAD;
            uint8_t runs[2 * MX_KIT_SIZE];
            for (int t = 0; t < TRACKS; ++t) at += 4 + (a.data[at] | (uint64_t)a.data[at + 1] << 8 | (uint64_t)a.data[at + 2] << 16 | (uint64_t)a.data[at + 3] << 24);
            const int n = mx_pack(kept, 100, bad.data + at + 4, runs);
            bad.data[at + 1] = 0;   /* and no kit behind it */
            bad.data[at + 2] = (uint8_t)n;
            bad.data[at + 3] = (uint8_t)(n >> 8);
            bad.size = at + 4 + (uint64_t)n;
         }
         is.ctx = &bad;
         CHECK(!state->load(q, &is), "bad state %d taken", k);
         free(bad.data);
      }
      {  /* older states: Mono Track 0.24.0's (version 1) ends before AUTO TRACK CH, Mono Super 0.1.0's (version 2) with it,
            0.2.0's and 0.3.0's (version 3) before KIT > TRIG, 0.4.0's (version 4) before the mutes. What they lack: the
            channels off, as they played, the rest as a new kit. */
         uint64_t tracks = HEAD;   /* where the six tracks' states end: the kit memory comes behind them from version 12 */
         for (int t = 0; t < TRACKS; ++t) tracks += 4 + (a.data[tracks] | (uint64_t)a.data[tracks + 1] << 8 | (uint64_t)a.data[tracks + 2] << 16 | (uint64_t)a.data[tracks + 3] << 24);
         CHECK(tracks < a.size, "the kit memory behind the tracks");
         for (int version = 1; version <= 11; ++version) {
            const uint64_t cut = 8 + 8 * (uint64_t)(version == 1 ? AUTO : version == 2 ? MULTI_CH : version == 3 ? PORTA : version == 4 ? MUTE : version == 5 ? PAT_BANK : version == 6 ? TR : version == 7 ? JOY : version == 8 ? SWING : version <= 10 ? ARP : OWNED);
            /* from version 7 the patterns' settings come behind the parameters: a record's size in one byte, then 128 records of
               19 bytes (versions 7 and 8), 68 (9) or 116 (10), each the start of today's */
            const uint64_t wide = version >= 11, record = version < 7 ? 0 : version < 9 ? 19 : version == 9 ? 68 : version == 10 ? 116 : SCENE, block = record ? 1 + wide + 128 * record : 0;
            Buffer old = {malloc(a.size), cut + block + tracks - HEAD, 0, a.size};
            memcpy(old.data, a.data, cut);
            if (record) { old.data[cut] = (uint8_t)record; if (wide) old.data[cut + 1] = (uint8_t)(record >> 8); }
            for (int k = 0; k < 128 && record; ++k) memcpy(old.data + cut + 1 + wide + record * k, a.data + 8 + 8 * OWNED + 2 + SCENE * k, record);
            memcpy(old.data + cut + block, a.data + HEAD, tracks - HEAD);
            old.data[7] = (uint8_t)version;
            is.ctx = &old;
            CHECK(state->load(q, &is) && get(q, OWN + AUTO) == (version == 1 ? 0 : 1) && get(q, OWN + ROUTING) == 1, "version %d: auto track channel %g", version, get(q, OWN + AUTO));
            if (version < 3) CHECK(get(q, OWN + MULTI_CH) == 0 && get(q, OWN + MULTI_MODE) == 0 && get(q, OWN + SPLIT_KEY) == 60 && get(q, OWN + MENV_SUS) == 127
                  && get(q, OWN + TRIG_POS + 3) == 0 && get(q, OWN + POLY) == 0, "version %d: MULTI TRIG CH %g", version, get(q, OWN + MULTI_CH));
            else CHECK(get(q, OWN + MULTI_CH) == 12 && get(q, OWN + TRIG_POS + 3) == 6, "version %d keeps MULTI TRIG and TRIG POS", version);
            if (version < 4) CHECK(get(q, OWN + PORTA + 2) == 1 && get(q, OWN + LEGATO + TRACKS + 4) == 1, "version %d: KIT > TRIG as a new kit's", version);
            else CHECK(get(q, OWN + PORTA + 2) == 0 && get(q, OWN + LEGATO + TRACKS + 4) == 0, "version 4 keeps KIT > TRIG");
            CHECK(get(q, OWN + MUTE + 4) == (version >= 5), "version %d: the mutes", version);
            CHECK(get(q, OWN + PAT_LINK) == 0 && get(q, T(3, NUMBER)) == 9 && get(q, T(2, NUMBER)) == 0, "version %d: each track's pattern its own, as it played", version);
            if (version < 7) CHECK(get(q, OWN + TR_TRACK + 2) == 64 && get(q, OWN + TR_SCALE + 2) == 0, "version %d: no transpose", version);
            else CHECK(get(q, OWN + TR_TRACK + 2) == 64 - 7 && get(q, OWN + TR_SCALE + 2) == 3, "version %d keeps TRANSPOSE", version);
            if (version < 8) CHECK(get(q, OWN + JOY + JOY_PER * 2 + 1) == 5 && get(q, OWN + JOY + 1) == 1 && get(q, OWN + JOY + JOY_PER * 2 + 14) == 64 && get(q, OWN + JOY + JOY_PER * 2 + 20) == 64
                  && get(q, OWN + JOY + JOY_PER * 2 + 2) == 127 && get(q, OWN + JOY + JOY_PER * 2 + 24) == 1,
                  "version %d: the bend with the track's BEND as its range, the controllers moving nothing: %g %g", version, get(q, OWN + JOY + JOY_PER * 2 + 1), get(q, OWN + JOY + JOY_PER * 2 + 14));
            else CHECK(get(q, OWN + JOY + JOY_PER * 2 + 14) == 64 + 20, "version 8 keeps the joystick's rows");
            set(q, OWN + SPLIT_KEY, 48);
            CHECK(get(q, OWN + SWING) == (version >= 9 ? 17 : 0), "version %d: swing: %g", version, get(q, OWN + SWING));
            if (version < 11) CHECK(get(q, OWN + ARP + ARP_PER * 2) == 0 && get(q, OWN + ARP + ARP_PER * 2 + 1) == 5 && get(q, OWN + ARP + ARP_PER * 2 + 6) == 1, "version %d: no arpeggiator", version);
            else CHECK(get(q, OWN + ARP + ARP_PER * 2) == 2 && get(q, OWN + ARP + ARP_PER * 2 + 1) == 11, "version 11 keeps the arpeggiators");
            uint8_t none[MX_KIT_SIZE];
            kit_of(q, 9, none);
            CHECK(none[0] == 0xff && none[0x0b] == 90, "version %d: no kit in the memory", version);
            free(old.data);
         }
         {  /* version 12 (0.12.0) ends with the kit memory: no pattern names a kit */
            uint64_t kits = tracks + 2;
            for (int j = -1, count = a.data[tracks + 1]; j < count; ++j) kits += (j >= 0) + 2 + (a.data[kits + (j >= 0)] | (uint64_t)a.data[kits + (j >= 0) + 1] << 8);
            Buffer old = {malloc(a.size), kits, 0, a.size};
            memcpy(old.data, a.data, kits);
            old.data[7] = 12;
            is.ctx = &old;
            CHECK(state->load(q, &is), "version 12");
            kit_of(q, 9, back);
            pat_of(q, 7, pat_back);
            CHECK(!memcmp(kept, back, MX_KIT_SIZE) && pat_back[XP_KIT] == 127 && pat_back[0xc0] == 0 && pat_back[XP_AMP + 8] == 0x11,   /* its dump names the kit being played */
                  "version 12 keeps the kits and the tracks' patterns; no pattern has a kit or an image: %d %d", pat_back[XP_KIT], pat_back[0xc0]);
            free(old.data);
         }
         a.pos = 0;
         is.ctx = &a;
         CHECK(state->load(q, &is) && get(q, OWN + AUTO) == 1 && get(q, OWN + MULTI_CH) == 12, "and this version's again");
      }
      Buffer still = {0};
      os.ctx = &still;
      CHECK(state->save(q, &os) && still.size == a.size && !memcmp(still.data, a.data, a.size), "a refused state changes nothing");
      const clap_plugin_t *one = factory->create_plugin(factory, &host, "works.reconstruction.monosuper.saw");
      CHECK(one && one->init(one), "a single track");
      const clap_plugin_state_t *one_state = one->get_extension(one, CLAP_EXT_STATE);
      a.pos = 0;
      is.ctx = &a;
      CHECK(!one_state->load(one, &is), "a single track took SUPER's state");
      Buffer single = {0};
      os.ctx = &single;
      is.ctx = &single;
      CHECK(one_state->save(one, &os) && !state->load(q, &is), "SUPER took a single track's state");
      one->destroy(one);
      free(a.data); free(b.data); free(still.data); free(single.data);
      done(p);
      done(q);
   }
   {  /* MULTI TRIG; 6xMONO, so output n is track n */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      CHECK(get(p, OWN + MULTI_CH) == 7, "MULTI TRIG's channel is %g", get(p, OWN + MULTI_CH));
      render(p, 6, 60, 0);
      CHECK(loud() == 0x3f, "ALL TRK: outputs %x", loud());
      set(p, OWN + MULTI_MODE, 1);
      p->reset(p);
      render(p, 6, 59, 0);
      CHECK(loud() == 0x07, "SPLIT KEY, below the key: outputs %x", loud());
      p->reset(p);
      render(p, 6, 60, 0);
      CHECK(loud() == 0x38, "SPLIT KEY, from the key up: outputs %x", loud());
      set(p, OWN + SPLIT_TRACK, 0);
      set(p, OWN + SPLIT_KEY, 72);
      p->reset(p);
      render(p, 6, 71, 0);
      CHECK(loud() == 0, "all tracks above a higher key: outputs %x", loud());
      set(p, OWN + MULTI_CH, 0);
      set(p, OWN + MULTI_MODE, 0);
      p->reset(p);
      render(p, 6, 60, 0);
      CHECK(loud() == 0, "MULTI TRIG off: outputs %x", loud());
      done(p);
   }
   {  /* The kit can hold two different MULTI envelopes. Release only
       * track 4's, and all three tracks on its DSP must fall together. */
      const clap_plugin_t *p = create(44100), *q = create(44100);
      for (int t = 0; t < TRACKS; ++t) {
         set(p, O(t, MACHINE), SAW);
         set(p, T(t, AMP_DEC), 127);
         set(p, T(t, AMP_REL), 127);
      }
      uint8_t kit[MX_KIT_SIZE], back[MX_KIT_SIZE];
      command(p, MX_SAVE_KIT, 8);
      kit_of(p, 8, kit);
      for (int t = 0; t < TRACKS; ++t) {
         uint8_t *f = kit + XK_PAGES + XK_PER*t + 64;
         f[0] = (uint8_t)(2 + t);
         f[1] = (uint8_t)(51 + t);
         f[2] = 127;
         f[3] = t == 3 ? 0 : 127;
         f[4] = (uint8_t)(17 + 2*t);
      }
      kit_send(p, 9, kit);
      command(p, MX_LOAD_KIT, 9);
      set(p, OWN + ROUTING, 2);
      CHECK(get(p, OWN + MENV_ATK) == 2 && get(p, OWN + MENV_REL) == 127, "panel follows track 1");
      set(p, OWN + MENV_REL, 127);   /* a host echo leaves the other side alone */
      command(p, MX_SAVE_KIT, 10);
      kit_of(p, 10, back);
      CHECK(!memcmp(kit, back, sizeof kit), "unequal envelope kit round trip");
      set(p, OWN + MENV_DEC, 44);
      set(p, OWN + MENV_DEC, 51);
      for (int t = 0; t < TRACKS; ++t) kit[XK_PAGES + XK_PER*t + 65] = 51;
      Buffer data = {0};
      clap_ostream_t os = {&data, buf_write};
      clap_istream_t is = {&data, buf_read};
      const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
      CHECK(st->save(p, &os) && st->load(q, &is), "recall split MULTI ENV");
      command(q, MX_SAVE_KIT, 11);
      kit_of(q, 11, back);
      CHECK(!memcmp(kit, back, sizeof kit), "only the touched knob became common");
      q->reset(q);
      render(q, 6, 60, 0);
      CHECK(loud() == 0x3f, "split kit starts all tracks");
      note_off(q, 6, 60);
      render(q, 0, -1, 0);
      for (int t = 0; t < TRACKS; ++t)
         CHECK(t < 3 ? tail(t) > 1e-3 : tail(t) < 1e-5, "MULTI ENV release on track %d: %g", t + 1, tail(t));
      set(q, OWN + MENV_REL, 1);
      q->reset(q);
      render(q, 6, 60, 0);
      note_off(q, 6, 60);
      render(q, 0, -1, 0);
      for (int t = 0; t < TRACKS; ++t)
         CHECK(tail(t) < 1e-5, "common MULTI ENV release on track %d: %g", t + 1, tail(t));
      free(data.data);
      done(p);
      done(q);
   }
   {  /* MULTI ENV: over every track, and only notes on MULTI TRIG's channel move it */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      for (int t = 0; t < TRACKS; ++t) { set(p, T(t, AMP_DEC), 127); set(p, T(t, AMP_REL), 127); }
      render(p, 6, 60, 0);
      const double full = tail(0), full4 = tail(3);
      CHECK(full > 1e-3 && full4 > 1e-3, "held notes on tracks 1 and 4: %g %g", full, full4);
      note_off(p, 6, 60);
      render(p, 0, -1, 0);
      CHECK(tail(0) > 0.5 * full, "REL 127 on both envelopes holds: %g of %g", tail(0), full);
      set(p, OWN + MENV_REL, 30);
      p->reset(p);
      render(p, 6, 60, 0);
      note_off(p, 6, 60);
      render(p, 0, -1, 0);
      CHECK(tail(0) < 0.01 * full && tail(3) < 0.01 * full4, "MULTI ENV's release ends tracks 1 and 4: %g %g", tail(0), tail(3));
      render(p, 6, 60, 0);
      CHECK(tail(0) > 0.5 * full, "and a new note opens it again: %g", tail(0));
      set(p, OWN + MENV_ATK, 110);
      set(p, OWN + MENV_REL, 127);
      p->reset(p);
      render(p, 6, 60, 0);
      note_off(p, 6, 60);
      note_now(p, 6, 62, 1);
      CHECK(rms(0) > 1e-4, "a first note finds it open: %g", rms(0));
      set(p, OWN + MENV_REL, 0);
      p->reset(p);
      render(p, 6, 60, 0);
      note_off(p, 6, 60);
      render(p, 0, -1, 0);
      render(p, 6, 62, 0);
      CHECK(rms(0) < 0.2 * full, "after a release a slow attack rises from where it fell: %g of %g", rms(0), full);
      set(p, OWN + MENV_REL, 30);
      set(p, OWN + MENV_ATK, 0);
      set(p, OWN + AUTO, 0);
      p->reset(p);
      render(p, 0, 60, 0);
      note_off(p, 0, 60);
      render(p, 0, -1, 0);
      CHECK(tail(0) > 0.5 * full, "a note on the track's own channel leaves MULTI ENV alone: %g", tail(0));
      done(p);
   }
   {  /* TRIG POS: a track's notes go on to another, and on along the chain */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      for (int t = 0; t < TRACKS; ++t) { set(p, T(t, AMP_DEC), 127); set(p, T(t, AMP_REL), 0); }
      set(p, OWN + TRIG_POS + 0, 3);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x05, "track 1 on to track 3: outputs %x", loud());
      set(p, OWN + TRIG_POS + 2, 5);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x15 && tail(4) > 1e-3, "and on to track 5: outputs %x", loud());
      note_off(p, 0, 60);
      render(p, 0, -1, 0);
      CHECK(tail(0) < 1e-5 && tail(2) < 1e-5 && tail(4) < 1e-5, "the note-off goes on too: %g %g %g", tail(0), tail(2), tail(4));
      p->reset(p);
      render(p, 2, 60, 0);
      CHECK(loud() == 0x14, "track 3's own notes go on to track 5 alone: outputs %x", loud());
      set(p, OWN + TRIG_POS + 0, 1);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x01, "a track that points at itself points nowhere: outputs %x", loud());
      done(p);
   }
   {  /* KIT > TRIG: a track's held notes as the unit keeps them, LEGATO TRIG MODES, PORTAMENTO */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, T(0, AMP_DEC), 30);   /* a short note: its end is silent while the key is held */
      render(p, 0, 60, 0);
      const double one = head(0);
      CHECK(one > 1e-3 && tail(0) < 0.02 * one, "a short note: %g, then %g", one, tail(0));
      render(p, 0, 64, 0);
      CHECK(head(0) > 0.5 * one, "a key over a held one trigs: %g of %g", head(0), one);
      note_off(p, 0, 64);
      render(p, 0, -1, 0);
      CHECK(head(0) < 0.02 * one, "the key let go: the one under it sounds on with no trig: %g of %g", head(0), one);
      set(p, OWN + LEGATO + 0, 0);
      render(p, 0, 67, 0);
      CHECK(head(0) < 0.02 * one, "LEGATO AMP off: a key over a held one does not trig: %g of %g", head(0), one);
      set(p, OWN + LEGATO + 0, 1);
      render(p, 0, 69, 0);
      CHECK(head(0) > 0.5 * one, "LEGATO AMP on again: %g of %g", head(0), one);
      set(p, OWN + LEGATO + 0, 0);
      note_off(p, 0, 60); note_off(p, 0, 67); note_off(p, 0, 69);
      render(p, 0, 60, 0);
      CHECK(head(0) > 0.5 * one, "LEGATO AMP off: a key played alone trigs: %g of %g", head(0), one);
      set(p, OWN + LEGATO + 0, 1);
      set(p, OWN + LEGATO + TRACKS + 0, 0);   /* track 1's LEGATO FILT and LFO, track 2's LEGATO AMP: none is track 1's AMP */
      set(p, OWN + LEGATO + 2 * TRACKS + 0, 0);
      set(p, OWN + LEGATO + 1, 0);
      render(p, 0, 62, 0);
      CHECK(head(0) > 0.5 * one, "LEGATO FILT and LFO off, and track 2's AMP: track 1's key over a held one trigs: %g of %g", head(0), one);
      note_off(p, 0, 60); note_off(p, 0, 62);
      /* PORTAMENTO: a slow glide from a low note to a high one has few zero crossings at its start */
      set(p, T(0, AMP_DEC), 127);
      set(p, T(0, AMP_REL), 0);
      set(p, T(0, AMP_PORT), 100);
      render(p, 0, 36, 0);
      note_off(p, 0, 36);
      render(p, 0, 84, 0);
      const int always = crossings(0);
      note_off(p, 0, 84);
      set(p, OWN + PORTA + 0, 0);
      render(p, 0, 36, 0);
      note_off(p, 0, 36);
      render(p, 0, 84, 0);
      const int alone = crossings(0);
      CHECK(alone > 3 * always && alone > 100, "ONLY LEGATO: a note played alone does not glide: %d crossings, %d with ALWAYS", alone, always);
      render(p, 0, 36, 0);   /* over the 84 still held: PORT is back by now */
      const int over = crossings(0);
      note_off(p, 0, 84); note_off(p, 0, 36);
      render(p, 0, 36, 0);
      CHECK(over > 3 * crossings(0), "ONLY LEGATO: a note over a held one glides: %d crossings, %d played alone", over, crossings(0));
      done(p);
   }
   {  /* one pattern for all six */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + PAT_NUMBER, 5);
      set(p, OWN + PAT_BANK, 2);
      set(p, OWN + PAT_NOW, 1);
      for (int t = 0; t < TRACKS; ++t)
         CHECK(get(p, T(t, NUMBER)) == 5 && get(p, T(t, BANK)) == 2 && get(p, T(t, PAT_CHANGE)) == 1, "SUPER's pattern is track %d's: %g %g", t + 1, get(p, T(t, BANK)), get(p, T(t, NUMBER)));
      set(p, T(3, NUMBER), 2);
      CHECK(get(p, OWN + PAT_NUMBER) == 2, "a track's own pattern moved is SUPER's: %g", get(p, OWN + PAT_NUMBER));
      for (int t = 0; t < TRACKS; ++t) CHECK(get(p, T(t, NUMBER)) == 2, "and track %d's: %g", t + 1, get(p, T(t, NUMBER)));
      set(p, OWN + PAT_LINK, 0);
      set(p, T(3, NUMBER), 7);
      CHECK(get(p, T(3, NUMBER)) == 7 && get(p, T(0, NUMBER)) == 2 && get(p, OWN + PAT_NUMBER) == 2, "PER TRACK: each its own: %g %g", get(p, T(3, NUMBER)), get(p, T(0, NUMBER)));
      set(p, OWN + PAT_LINK, 1);
      for (int t = 0; t < TRACKS; ++t) CHECK(get(p, T(t, NUMBER)) == 2, "ALL TRACKS again: SUPER's, not track 4's, goes to track %d: %g", t + 1, get(p, T(t, NUMBER)));
      set(p, OWN + PAT_LINK, 0);
      set(p, OWN + PAT_NUMBER, 11);
      CHECK(get(p, T(3, NUMBER)) == 2 && get(p, OWN + PAT_NUMBER) == 11, "PER TRACK: SUPER's moves no track: %g", get(p, T(3, NUMBER)));
      set(p, OWN + PAT_LINK, 1);
      for (int t = 0; t < TRACKS; ++t) CHECK(get(p, T(t, NUMBER)) == 11, "ALL TRACKS again: SUPER's goes to track %d: %g", t + 1, get(p, T(t, NUMBER)));
      set(p, OWN + PAT_NUMBER, 0);
      set(p, OWN + PAT_BANK, 0);
      set(p, OWN + PAT_NOW, 0);
      set(p, OWN + PAT_LINK, 0);
      load_pattern(p, 12);
      render(p, 0, -1, 0);
      CHECK(length_of_track_2(p) == 16, "PER TRACK: track 2 keeps its pattern's length: %d", length_of_track_2(p));
      set(p, OWN + PAT_LINK, 1);
      render(p, 0, -1, 0);
      CHECK(length_of_track_2(p) == 12, "ALL TRACKS: the pattern's length is track 1's on track 2: %d", length_of_track_2(p));
      done(p);
   }
   {  /* Linked pattern change. A01 is silent. A02 has a note only on step 1,
       * swung by half a step on tracks 1, 3 and 5. At 120 BPM one clock is 918.75 frames. */
      enum { FASTER, SLOWER, LATE, SOURCE };
      for (int test = FASTER; test <= SOURCE; ++test) {
         const clap_plugin_t *p = create(44100);
         set(p, OWN + ROUTING, 2);
         set(p, OWN + AUTO, 0);
         uint8_t b[MX_PATTERN_SIZE];
         mx_pattern_clear(b);
         b[XP_LENGTH] = 2;
         b[XP_SPEED] = test == SLOWER;
         pat_send(p, 0, b);
         mx_pattern_clear(b);
         b[XP_SPEED] = test == FASTER || test == LATE;
         b[XP_AMOUNT + 3] = 25;
         for (int t = 0; t < TRACKS; ++t) {
            set(p, O(t, MACHINE), 0);
            set(p, T(t, AMP_DEC), 127);
            mx_put_mask(b + XP_AMP + 8*t, 1);
            mx_put_mask(b + XP_FILT + 8*t, 1);
            mx_put_mask(b + XP_LFO + 8*t, 1);
            mx_put_mask(b + XP_NONE + 8*t, 1);
            mx_put_mask(b + XP_SWING + 8*t, t % 2 == 0);
            b[XP_PITCH + 64*t] = 60;
         }
         if (test == SOURCE) {
            set(p, OWN + EDIT, 4);
            b[XP_TR_TRACK + 4] = 12;
         }
         pat_send(p, 1, b);
         p->reset(p);
         const Change change[] = {{128, OWN + POLY, test == SOURCE}, {test == LATE ? 8192 : 256, OWN + PAT_NUMBER, 1}, {-1, 0, 0}};
         playing = 1;
         render_changes(p, 0, -1, 0, change);
         playing = 0;
         if (test == FASTER)   /* 1X to 2X. The three-clock delay lands on step 2, which has no note. */
            CHECK(loud() == 0x2a, "swung tracks skip step 1, outputs %x", loud());
         else if (test == SOURCE)   /* Enter POLY with track 5 as source before asking for A02. */
            CHECK(get(p, OWN + TR_TRACK + 4) == 76 && loud(), "track 5 plays with A02 transpose %g", get(p, OWN + TR_TRACK + 4));
         else for (int t = 0; t < TRACKS; ++t) {
            if (test == SLOWER)   /* 2X to 1X. The delay is still half of three clocks. */
               CHECK((energy(t, 5800, 6650) > 1e-4) == t % 2 && energy(t, 7150, 8050) > 1e-4, "track %d at clock 6 or 7.5", t + 1);
            else   /* Queued after A01's final step, which already armed all six tracks without swing. */
               CHECK(energy(t, 11350, 12100) > 1e-4, "late request, track %d starts at clock 12", t + 1);
         }
         done(p);
      }
   }
   {  /* Mute a held step, skip the next note and open the track between steps.
       * It waits for step 3. Step 4 is a note-off. */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, O(0, MACHINE), 0);
      set(p, T(0, AMP_DEC), 127);
      set(p, T(0, AMP_REL), 0);
      uint8_t b[MX_PATTERN_SIZE];
      mx_pattern_clear(b);
      mx_put_mask(b + XP_AMP, 7);
      mx_put_mask(b + XP_FILT, 7);
      mx_put_mask(b + XP_LFO, 7);
      mx_put_mask(b + XP_NONE, 7);
      mx_put_mask(b + XP_OFF, 8);
      memset(b + XP_PITCH, 60, 3);
      pat_send(p, 0, b);
      set(p, OWN + MUTE, 1);
      p->reset(p);
      set(p, OWN + MUTE, 0);   /* flushed before clock 0, with no control frame yet */
      const Change change[] = {{2048, OWN + MUTE, 1}, {8192, OWN + MUTE, 0}, {-1, 0, 0}};
      playing = 1;
      render_changes(p, 0, -1, 0, change);
      playing = 0;
      CHECK(energy(0, 250, 1900) > 1e-4 && energy(0, 4000, 10800) < 1e-6, "mute releases step 1, no replay of step 2");
      CHECK(energy(0, 11500, 16000) > 1e-4 && tail(0) < 1e-5, "step 3 plays, step 4 releases");
      done(p);
   }
   {  /* TRANSPOSE */
      const clap_plugin_t *p = create(44100), *q = create(44100);
      static float plain[FRAMES], other[FRAMES];
      for (int i = 0; i < 2; ++i) { const clap_plugin_t *x = i ? q : p; set(x, OWN + ROUTING, 2); set(x, OWN + AUTO, 0); set(x, T(0, AMP_DEC), 127); set(x, T(0, AMP_REL), 0); set(x, T(1, AMP_DEC), 127); }
      render(p, 0, 60, 0);
      memcpy(plain, out[0], sizeof plain);
      note_off(p, 0, 60);
      render(p, 1, 60, 0);
      memcpy(other, out[1], sizeof other);
      set(q, OWN + TR_TRACK + 0, 64 + 12);
      render(q, 0, 48, 0);
      CHECK(!memcmp(plain, out[0], sizeof plain), "track 1 at +12 plays C3 as C4");
      set(q, OWN + TR_TRACK + 0, 64 - 2);
      note_off(q, 0, 48);   /* the key goes as the note it began as, and only then the new transpose is taken */
      render(q, 0, -1, 0);
      CHECK(tail(0) < 1e-6, "a transpose changed under a held key leaves no note hanging: %g", tail(0));
      q->reset(q);
      set(q, OWN + TR, 64 + 5);
      set(q, OWN + TR_SCALE + 0, 1);
      set(q, OWN + TR_TRACK + 0, 64);
      render(q, 0, 60, 0);
      CHECK(!memcmp(plain, out[0], sizeof plain), "FIX: the pattern's transpose leaves track 1 alone");
      note_off(q, 0, 60);
      render(q, 1, 55, 0);
      CHECK(!memcmp(other, out[1], sizeof other), "and moves track 2: G3 as C4");
      q->reset(q);
      set(q, OWN + TR, 64);
      set(q, OWN + TR_SCALE + 0, 2);
      set(q, OWN + TR_TRACK + 0, 64 + 1);
      render(q, 0, 60, 0);
      CHECK(!memcmp(plain, out[0], sizeof plain), "MAJ in C: C4 at +1 is C#4, off the scale, and plays as C4");
      q->reset(q);
      set(q, OWN + TR_KEY + 0, 1);
      render(q, 0, 60, 0);
      CHECK(memcmp(plain, out[0], sizeof plain), "MAJ in C#: C#4 is on the scale and stays");
      q->reset(q);
      set(q, OWN + TR_SCALE + 0, 3);
      set(q, OWN + TR_KEY + 0, 9);
      set(q, OWN + TR_TRACK + 0, 64 + 1);
      render(q, 0, 60, 0);
      CHECK(!memcmp(plain, out[0], sizeof plain), "MIN in A is C major's notes: C#4 plays as C4");
      q->reset(q);
      set(q, OWN + TR_SCALE + 0, 0);
      set(q, OWN + TR_TRACK + 0, 64 + 63);
      render(q, 0, 100, 0);
      CHECK(rms(0) < 1e-9, "a note transposed past G9 is not played: %g", rms(0));
      /* the settings are the pattern's */
      set(q, OWN + PAT_NUMBER, 3);
      CHECK(get(q, OWN + TR_TRACK + 0) == 64 && get(q, OWN + TR_KEY + 0) == 0, "another pattern has its own transposes: %g", get(q, OWN + TR_TRACK + 0));
      set(q, OWN + TR_TRACK + 0, 64 + 12);
      set(q, OWN + PAT_NUMBER, 0);
      CHECK(get(q, OWN + TR_TRACK + 0) == 64 + 63 && get(q, OWN + TR_KEY + 0) == 9, "and the first one its own again: %g", get(q, OWN + TR_TRACK + 0));
      set(q, OWN + PAT_NUMBER, 3);
      q->reset(q);
      render(q, 0, 48, 0);
      CHECK(!memcmp(plain, out[0], sizeof plain), "pattern A04's +12 plays C3 as C4");
      done(p);
      done(q);
      /* a step's pitch alone is transposed too */
      p = create(44100);
      q = create(44100);
      for (int i = 0; i < 2; ++i) { const clap_plugin_t *x = i ? q : p; set(x, OWN + ROUTING, 2); set(x, T(0, AMP_DEC), 127); }
      load_notes(p, 16, 60, 67);
      load_notes(q, 16, 48, 55);
      set(q, OWN + TR_TRACK + 0, 64 + 12);
      playing = 1;
      render(p, 0, -1, 0);
      memcpy(plain, out[0], sizeof plain);
      CHECK(crossings(0) > 0 && rms(0) > 1e-3, "the pattern sounds");
      render(q, 0, -1, 0);
      playing = 0;
      CHECK(!memcmp(plain, out[0], sizeof plain), "C3 then G3 alone at +12 sound as C4 then G4 alone");
      done(p);
      done(q);
      /* in POLY every voice takes the poly track's transpose */
      p = create(44100);
      q = create(44100);
      static float six[6][FRAMES];
      set(p, T(0, AMP_DEC), 127);   /* a note that hangs is heard */
      set(q, T(0, AMP_DEC), 127);
      set(p, OWN + POLY, 1);
      set(q, OWN + POLY, 1);
      set(q, OWN + TR_TRACK + 0, 64 + 12);
      render(p, 0, 60, 0);
      memcpy(six, out, sizeof six);
      CHECK(loud(), "POLY sounds");
      render(q, 0, 48, 0);
      CHECK(!memcmp(six, out, sizeof six), "POLY: the voice plays C3 as C4 at the poly track's +12");
      note_off(q, 0, 48);
      note_off(p, 0, 60);
      render(q, 0, -1, 0);
      render(p, 0, -1, 0);
      set(q, OWN + TR_TRACK + 0, 64);
      render(p, 0, 72, 0);   /* a note neither has played: the allocator picks alike */
      memcpy(six, out, sizeof six);
      render(q, 0, 72, 0);
      CHECK(!memcmp(six, out, sizeof six), "POLY: a transpose taken back is taken back on the next voice too");
      note_off(q, 0, 72);
      set(q, T(0, AMP_REL), 0);
      render(q, 0, -1, 0);
      render(q, 0, -1, 0);
      CHECK(!loud(), "and its note-off finds the voice: outputs %x", loud());
      done(p);
      done(q);
   }
   {  /* KIT ASSIGN's joystick: the bend, controllers 1 and 2 */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, OWN + MULTI_CH, 8);
      for (int t = 0; t < TRACKS; ++t) { set(p, T(t, AMP_DEC), 127); set(p, T(t, AMP_REL), 0); }
      render(p, 0, 60, 0);
      render(p, 0, -1, 0);
      const int plain = periods(0);
      const double level = rms(0);
      midi_now(p, 0xe0, 127, 127);
      render(p, 0, -1, 0);
      CHECK(periods(0) > 1.10 * plain && periods(0) < 1.15 * plain, "the bend all the way right is a whole tone up: %d periods for %d", periods(0), plain);
      midi_now(p, 0xe0, 0, 0);
      render(p, 0, -1, 0);
      CHECK(periods(0) < 0.91 * plain && periods(0) > 0.87 * plain, "all the way left, MIRR on, a whole tone down: %d periods for %d", periods(0), plain);
      midi_now(p, 0xe0, 0, 64);
      render(p, 0, -1, 0);
      CHECK(abs(periods(0) - plain) <= 2, "and none at the centre: %d periods for %d", periods(0), plain);
      set(p, T(0, BEND), 3);
      CHECK(get(p, OWN + JOY + 1) == 3, "a track's BEND is JOY R's first DEST: %g", get(p, OWN + JOY + 1));
      midi_now(p, 0xe0, 127, 127);
      render(p, 0, -1, 0);
      CHECK(periods(0) > 1.98 * plain && periods(0) < 2.04 * plain, "at 1OCT the bend is an octave: %d periods for %d", periods(0), plain);
      set(p, OWN + JOY + 1, 1);
      CHECK(get(p, T(0, BEND)) == 1, "and JOY R's first DEST is the track's BEND: %g", get(p, T(0, BEND)));
      midi_now(p, 0xe0, 0, 64);
      set(p, OWN + JOY + 18 + 2, 64);   /* JOY D's first row adds nothing: controller 1 is not the stick down */
      midi_now(p, 0xb0, 1, 127);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 0.8 * level, "controller 1 is the stick up: it closes the filter's width: %g of %g", rms(0), level);
      midi_now(p, 0xb0, 1, 0);
      midi_now(p, 0xb0, 2, 127);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 0.9 * level, "controller 2 is the stick down, whose row adds nothing now: %g of %g", rms(0), level);
      midi_now(p, 0xb0, 2, 0);
      midi_now(p, 0xb0, 1, 0);
      set(p, OWN + JOY + 12 + 0, 2);   /* JOY U's first row: AMP, VOL, down by 60 */
      set(p, OWN + JOY + 12 + 1, 5);
      set(p, OWN + JOY + 12 + 2, 64 - 60);
      midi_now(p, 0xb0, 1, 127);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 0.3 * level, "JOY U aimed at VOL turns it down: %g of %g", rms(0), level);
      midi_now(p, 0xb0, 1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 0.9 * level, "and back: %g of %g", rms(0), level);
      note_off(p, 0, 60);
      render(p, 2, 60, 0);
      render(p, 2, -1, 0);
      const int third = periods(2);
      midi_now(p, 0xe0, 127, 127);
      render(p, 2, -1, 0);
      CHECK(abs(periods(2) - third) <= 2, "a bend on track 1's channel leaves track 3 alone: %d periods for %d", periods(2), third);
      midi_now(p, 0xe7, 127, 127);
      render(p, 2, -1, 0);
      CHECK(periods(2) > 1.10 * third, "a bend on MULTI TRIG's channel bends every track: %d periods for %d", periods(2), third);
      done(p);
   }
   {  /* SWING: every second step later by the pattern's amount */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      load_pattern(p, 16);
      set(p, T(0, AMP_DEC), 20);
      playing = 1;
      render(p, 0, -1, 0);
      const double there = energy(0, 5700, 8600), after = energy(0, 8950, 11000);   /* step 2 starts at frame 5512, 0.6 of a step later at 8820 */
      /* Compare step 3 directly with its unswung attack after the tail
       * of step 2 has ended. Its phase need not match step 2's. */
      float third[1800];
      memcpy(third, out[0] + 11200, sizeof third);
      CHECK(energy(0, 11200, 13000) > 0.001, "missing reference for step 3");
      set(p, OWN + SWING, 30);
      p->reset(p);
      render(p, 0, -1, 0);
      CHECK(energy(0, 5700, 8600) < 0.5 * there, "at 80%% step 2 is not there on time: %g of %g", energy(0, 5700, 8600), there);
      CHECK(energy(0, 8950, 11000) > 2 * after, "it comes 0.6 of a step later: %g for %g", energy(0, 8950, 11000), after);
      CHECK(!memcmp(third, out[0] + 11200, sizeof third), "swing changed step 3");
      set(p, OWN + SWING, 0);
      p->reset(p);
      render(p, 0, -1, 0);
      CHECK(fabs(energy(0, 5700, 8600) - there) < 1e-9 * there, "and at 50%% all is as it was: %g for %g", energy(0, 5700, 8600), there);
      playing = 0;
      done(p);
   }
   {  /* slide: a lock on a step of the slide track moves to the value the parameter is next locked to */
      const clap_plugin_t *p = create(44100), *q = create(44100);
      const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
      vol_locks = 1;
      for (int i = 0; i < 2; ++i) {
         const clap_plugin_t *x = i ? q : p;
         set(x, OWN + ROUTING, 2);
         set(x, T(0, AMP_DEC), 127);
         load_notes(x, 16, 60, 61);   /* one note, held */
      }
      vol_locks = 0;
      {  /* q: steps 1 and 2 of track 1 in pattern A01's slide track; VOL is locked on step 1, not on 2 */
         Buffer a = {0};
         clap_ostream_t os = {&a, buf_write};
         clap_istream_t is = {&a, buf_read};
         CHECK(state->save(q, &os), "save");
         a.data[8 + 8 * OWNED + 2 + 20 + 8 * TRACKS] = 3;
         CHECK(state->load(q, &is), "load a slide track");
         free(a.data);
      }
      playing = 1;
      render(p, 0, -1, 0);
      const double low = energy(0, 6000, 16000), top = energy(0, 17500, 21500), second = energy(0, 6000, 9000);
      render(q, 0, -1, 0);
      playing = 0;
      CHECK(top > 20 * low * 4000 / 10000, "without a slide VOL jumps at step 4: %g then %g", low, top);
      CHECK(energy(0, 6000, 16000) > 5 * low, "with one it rises on the way there: %g for %g", energy(0, 6000, 16000), low);
      CHECK(energy(0, 12000, 16000) > 2 * energy(0, 6000, 10000), "and keeps rising: %g then %g", energy(0, 6000, 10000), energy(0, 12000, 16000));
      CHECK(energy(0, 6000, 9000) > 15 * second, "through step 2, which is in the slide track but does not lock VOL: %g for %g", energy(0, 6000, 9000), second);
      CHECK(fabs(energy(0, 17500, 21500) - top) < 0.2 * top, "to the same value at step 4: %g for %g", energy(0, 17500, 21500), top);
      done(p);
      done(q);
   }
   system_midi();
   host_swing();
   transport_changes();
   joy_routes(false);
   joy_routes(true);
   repeated_keys();
   kit_boundary(44100, 127);
   kit_boundary(48000, 4096);
   kit_boundary(96000, 31);
   kit_locks();
   transport_chord();
   arp_clock_test();
   {  /* the arpeggiators */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, T(0, AMP_DEC), 127);
      set(p, T(0, AMP_REL), 0);
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      const int held = periods(0);   /* the newest key, G4, for half a second: 196 periods */
      CHECK(held > 185 && held < 205, "three keys held, no arpeggiator: the newest sounds: %d periods", held);
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67);
      render(p, 0, -1, 0);
      set(p, OWN + ARP + 0, 1);   /* KEY */
      set(p, OWN + ARP + 2, 1);   /* UP */
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      CHECK(periods(0) > 135 && periods(0) < 175, "KEY, UP: C4, E4 and G4 in turn, a 16th each: %d periods", periods(0));
      set(p, OWN + ARP + 4, 1);   /* two octaves */
      render(p, 0, -1, 0);
      const int two = periods(0);
      CHECK(two > 180, "RNGE 2: the octave above in turn: %d periods", two);
      set(p, OWN + ARP + 4, 0);
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-6, "KEY: the keys gone, it stops: %g", rms(0));
      {  /* 0.14.4: in POLY the arpeggiator takes the keys as ever and plays into the voices (before, the key went past it and sounded as one held note) */
         set(p, OWN + POLY, 1);
         set(p, OWN + ARP + 4, 1);   /* two octaves: one key is two notes in turn, each on the next voice */
         render(p, 0, -1, 0);
         note_now(p, 0, 60, 1);
         render(p, 0, -1, 0);
         int voices = 0;
         for (int b = loud(); b; b >>= 1) voices += b & 1;
         CHECK(voices >= 2, "POLY, KEY, two octaves, one key held: its two notes play on voices in turn: outputs %x", loud());
         note_off(p, 0, 60);
         render(p, 0, -1, 0);
         render(p, 0, -1, 0);
         CHECK(loud() == 0, "POLY: the key gone, the arpeggiator stops: outputs %x", loud());
         set(p, OWN + ARP + 4, 0);
         set(p, OWN + POLY, 0);
         render(p, 0, -1, 0);
      }
      set(p, OWN + ARP + 0, 2);   /* SID */
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 1e-3 && periods(0) > 135 && periods(0) < 175, "SID: the keys gone, it plays on: %g, %d periods", rms(0), periods(0));
      note_now(p, 0, 72, 1);
      note_off(p, 0, 72);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-6, "SID: one key stops it: %g", rms(0));
      set(p, OWN + ARP + 0, 1);
      set(p, OWN + ARP + 6, 0);   /* TRIG AMP off: only the first note trigs */
      set(p, T(0, AMP_DEC), 30);
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      CHECK(head(0) > 1e-3 && tail(0) < 0.02 * head(0), "TRIG AMP off: the notes after the first do not trig: %g then %g", head(0), tail(0));
      const double untrigged = energy(0, 16537, 22050);   /* the fourth step */
      set(p, OWN + ARP + 6, 1);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(energy(0, 16537, 22050) > 10 * untrigged, "TRIG AMP on: every note trigs: %g for %g", energy(0, 16537, 22050), untrigged);
      CHECK(bursts(0) >= 3 && bursts(0) <= 5, "a note every 16th: four in half a second at 120: %d", bursts(0));
      set(p, OWN + ARP + 6, 0);
      set(p, T(0, AMP_DEC), 127);
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67);
      render(p, 0, -1, 0);
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 1e-3 && periods(0) > 140 && periods(0) < 175, "TRIG AMP off: the one note's pitch goes through the chord: %d periods", periods(0));
      set(p, OWN + ARP + 6, 1);
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67);
      set(p, T(0, AMP_DEC), 127);
      /* the settings are the pattern's */
      set(p, OWN + PAT_NUMBER, 3);
      CHECK(get(p, OWN + ARP + 0) == 0 && get(p, OWN + ARP + 2) == 0, "another pattern has its own arpeggiator: MODE %g", get(p, OWN + ARP + 0));
      note_now(p, 0, 60, 1);
      note_off(p, 0, 60);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-6, "there, with its arpeggiator off, a key is a key again and ends when let go: %g", rms(0));
      set(p, OWN + ARP + 0, 2);   /* SID in pattern A04 */
      set(p, OWN + PAT_NUMBER, 0);
      CHECK(get(p, OWN + ARP + 0) == 1 && get(p, OWN + ARP + 2) == 1, "and the first its own again: MODE %g", get(p, OWN + ARP + 0));
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 1e-3, "the cycle plays: %g", rms(0));
      set(p, OWN + PAT_NUMBER, 3);   /* another pattern: the cycle falls silent until a note takes that pattern's arpeggiator, as on the unit */
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-6, "a pattern change silences the cycle: %g", rms(0));
      note_now(p, 0, 72, 1);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 1e-3, "and the next key starts the new pattern's: %g", rms(0));
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67); note_off(p, 0, 72);
      render(p, 0, -1, 0);
      {  /* 0.14.5: a step's chord is what the track's arpeggiator plays out of POLY too (before, only the step's own note):
            C3 with G3 and C4 over it has more periods in the half second than C3 alone */
         static uint8_t b[MX_PATTERN_SIZE];
         int count[2] = {0, 0};
         for (int chord = 1; chord >= 0; --chord) {
            pat_of(p, 6, b);
            for (int m = 0; m < 4; ++m) b[(m < 3 ? 0x30 * m : XP_NONE) + 7] = 1;   /* a note on step 1 */
            b[XP_PITCH] = 48;
            b[XP_CHORD + 7] = (uint8_t)chord;
            b[0x554] = (uint8_t)(2 * chord);
            b[0x17f8] = 55 << 1; b[0x17f9] = 0; b[0x17fa] = 60 << 1; b[0x17fb] = 0;
            pat_send(p, 6, b);
            command(p, MX_LOAD_PATTERN, 6);
            set(p, OWN + ARP + 0, 1);
            set(p, OWN + ARP + 1, 2);
            playing = 1;
            render(p, 0, -1, 0);
            playing = 0;
            count[chord] = periods(0);
            render(p, 0, -1, 0);
         }
         CHECK(count[0] > 40 && count[1] > count[0] * 5 / 4, "a chord on the step is heard in the arpeggio: %d periods with it, %d without", count[1], count[0]);
      }
      set(p, OWN + PAT_NUMBER, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-6, "all keys gone, silence: %g", rms(0));
      {  /* the rhythm and offset track from a state: every step an octave up */
         Buffer a = {0};
         clap_ostream_t os = {&a, buf_write};
         clap_istream_t is = {&a, buf_read};
         CHECK(state->save(p, &os), "save");
         memset(a.data + 8 + 8 * OWNED + 2 + SCENE - 16 * TRACKS, 64 + 12, 16);
         CHECK(state->load(p, &is), "load a rhythm track");
         free(a.data);
      }
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      CHECK(periods(0) > 270 && periods(0) < 400, "offsets of +12: the same an octave up: %d periods", periods(0));
      done(p);
   }
   {  /* the mutes */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, OWN + MULTI_CH, 8);
      for (int t = 0; t < TRACKS; ++t) { set(p, T(t, AMP_DEC), 127); set(p, T(t, AMP_REL), 0); }
      render(p, 0, 60, 0);
      CHECK(tail(0) > 1e-3, "a held key sounds: %g", tail(0));
      midi_now(p, 0xb0, 3, 127);
      CHECK(get(p, OWN + MUTE + 0) == 1, "controller 3 on a track's channel mutes it: %g", get(p, OWN + MUTE + 0));
      render(p, 0, -1, 0);
      CHECK(tail(0) < 1e-5, "muting a track releases its envelope: %g", tail(0));
      midi_now(p, 0xb0, 3, 0);
      CHECK(get(p, OWN + MUTE + 0) == 0, "and at 0 opens it: %g", get(p, OWN + MUTE + 0));
      set(p, OWN + MUTE + 0, 1);
      render(p, 0, 62, 0);
      CHECK(tail(0) > 1e-3, "a muted track still plays its own channel's notes: %g", tail(0));
      note_off(p, 0, 60); note_off(p, 0, 62);
      render(p, 0, -1, 0);
      set(p, OWN + MUTE + 2, 1);
      render(p, 7, 60, 0);
      CHECK(loud() == 0x3a, "MULTI TRIG plays the tracks that are not muted: outputs %x", loud());
      note_off(p, 7, 60);
      set(p, OWN + MUTE + 0, 0);
      set(p, OWN + MUTE + 2, 0);
      render(p, 7, 60, 0);
      CHECK(loud() == 0x3f, "and all six once they are open: outputs %x", loud());
      note_off(p, 7, 60);
      render(p, 0, -1, 0);
      load_pattern(p, 16);
      set(p, T(0, AMP_DEC), 40);
      playing = 1;
      render(p, 0, -1, 0);
      const double plays = rms(0);
      CHECK(plays > 1e-3 && loud() == 0x01, "track 1's pattern plays: %g, outputs %x", plays, loud());
      set(p, OWN + MUTE + 0, 1);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-3 * plays, "a muted track's pattern plays nothing: %g of %g", rms(0), plays);
      set(p, OWN + MUTE + 0, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 0.5 * plays, "and plays again once open: %g of %g", rms(0), plays);
      playing = 0;
      done(p);
   }
   {  /* POLY: the track shown plays on all six, a voice a track */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, OWN + EDIT, 1);
      set(p, T(1, AMP_DEC), 127);
      set(p, OWN + POLY, 1);
      render(p, 1, 60, 0);
      note_now(p, 1, 64, 1);
      note_now(p, 1, 67, 1);
      render(p, 1, -1, 0);
      CHECK(loud() == 0x38, "three notes on track 2's channel are voices 6, 5 and 4: outputs %x", loud());
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 0, "another track's channel plays nothing: outputs %x", loud());
      set(p, T(0, AMP_REL), 0);
      set(p, OWN + EDIT, 0);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x20, "the poly track follows the track shown: outputs %x", loud());
      note_off(p, 0, 60);
      render(p, 0, -1, 0);
      set(p, OWN + POLY, 0);
      render(p, 0, -1, 0);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x01, "POLY off: track 1 alone again: outputs %x", loud());
      render(p, 3, 60, 0);
      CHECK(loud() & 0x08, "and track 4: outputs %x", loud());
      done(p);
   }
   {  /* A source change while playing keeps each physical voice and the sound
       * already on it. New notes take the new source. Releases can arrive on
       * the original channel even after a second switch, including POLY off. */
      const clap_plugin_t *p = create(44100), *q = create(44100);
      for (int i = 0; i < 2; ++i) {
         const clap_plugin_t *x = i ? q : p;
         set(x, OWN + ROUTING, 2);
         set(x, OWN + AUTO, 0);
         for (int t = 0; t < TRACKS; ++t) {
            set(x, O(t, MACHINE), 0);
            set(x, T(t, AMP_DEC), 127);
            set(x, T(t, AMP_REL), 0);
         }
         set(x, T(3, LEVEL), 60);
         set(x, OWN + EDIT, 1);
         set(x, OWN + POLY, 1);
         render(x, 1, 60, 0);
      }
      static float held[FRAMES];
      render(q, 1, -1, 0);
      memcpy(held, out[5], sizeof held);
      set(p, OWN + EDIT, 3);
      render(p, 3, -1, 0);
      CHECK(loud() == 0x20 && !memcmp(held, out[5], sizeof held), "POLY source change interrupted voice 6: %x", loud());
      render(p, 3, 67, 0);
      CHECK(loud() == 0x30 && rms(4) < 0.3 * rms(5), "voice 5 missed the new source level: %g, %g", rms(4), rms(5));
      note_off(p, 1, 60);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(loud() == 0x10, "release on the former source channel: %x", loud());
      set(p, OWN + EDIT, 0);
      set(p, OWN + POLY, 0);
      render(p, 0, 72, 0);
      CHECK(loud() == 0x11, "POLY off interrupted the held voice: %x", loud());
      note_off(p, 3, 67);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(loud() == 1, "POLY release after returning to mono: %x", loud());
      set(p, OWN + POLY, 1);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(!loud(), "entering POLY kept a mono note: %x", loud());
      render(p, 0, 72, 0);
      CHECK(loud(), "the first press of a key held on entry was lost");
      /* A mono key on the same physical track can share a pitch with the
       * held POLY key. Neither release should cut off the other. */
      for (int first = 0; first < 2; ++first) {
         set(p, OWN + EDIT, 1);
         set(p, OWN + POLY, 1);
         set(p, OWN + TR_TRACK + 5, 71);   /* +7 when the last shared key goes */
         p->reset(p);
         render(p, 1, 60, 0);
         set(p, OWN + POLY, 0);
         render(p, 5, 60, 0);
         note_off(p, first ? 1 : 5, 60);
         render(p, 0, -1, 0);
         CHECK(tail(5) > 1e-3, "overlapping POLY and mono notes cut short, order %d", first);
         note_off(p, first ? 5 : 1, 60);
         render(p, 0, -1, 0);
         CHECK(tail(5) < 1e-4, "overlapping POLY and mono notes stuck, order %d", first);
      }
      set(p, OWN + AUTO, 9);
      set(p, OWN + POLY, 1);
      p->reset(p);
      render(p, 1, 60, 0);
      set(p, OWN + POLY, 0);
      render(p, 8, 60, 0);
      note_off(p, 1, 60);
      note_off(p, 8, 60);
      render(p, 0, -1, 0);
      CHECK(tail(1) < 1e-4 && tail(5) < 1e-4, "POLY release lost an AUTO TRACK note-off");
      done(p);
      done(q);
   }
   {  /* Per-voice PORTAMENTO on the first POLY note, then the physical
       * track's LEGATO AMP setting with that key held through POLY off. */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, O(5, MACHINE), 0);
      set(p, T(0, AMP_DEC), 127);
      set(p, T(0, AMP_PORT), 100);
      int glide[2];
      for (int always = 0; always <= 1; ++always) {
         set(p, OWN + POLY, 0);
         set(p, OWN + PORTA + 5, always);
         set(p, OWN + PORTA, !always);
         p->reset(p);
         render(p, 5, 36, 0);
         set(p, OWN + POLY, 1);
         render(p, 0, 84, 0);
         glide[always] = crossings(5);
      }
      CHECK(glide[0] > 3 * glide[1] && glide[0] > 100, "PORT on voice 6: %d crossings, %d ALWAYS", glide[0], glide[1]);
      set(p, T(0, AMP_PORT), 0);
      set(p, T(0, AMP_DEC), 30);
      set(p, T(5, AMP_DEC), 30);
      set(p, OWN + LEGATO + 5, 0);
      p->reset(p);
      render(p, 0, 60, 0);
      const double first = head(5);
      set(p, OWN + POLY, 0);
      render(p, 5, 65, 0);
      CHECK(first > 1e-3 && head(5) < 0.02 * first, "voice 6 retriggered over a held POLY note: %g, %g", first, head(5));
      set(p, OWN + LEGATO + 5, 1);
      render(p, 5, 67, 0);
      CHECK(head(5) > 0.5 * first, "voice 6 missed the next trigger: %g", head(5));
      done(p);
   }
   {  /* Live POLY keeps FX open, including after a host reset. Switching
       * back to an instrument alone must not start a note. */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + EDIT, 1);
      for (int t = 0; t < TRACKS; ++t) {
         set(p, O(t, MACHINE), 0);
         set(p, T(t, AMP_REL), 0);
      }
      set(p, O(1, MACHINE), THRU);
      set(p, O(1, INPUT), 3);
      playing = 1;
      render(p, 0, -1, 1);
      set(p, OWN + POLY, 1);
      render(p, 0, -1, 1);
      for (int t = 0; t < TRACKS; ++t) CHECK(tail(t) > 1e-3, "POLY closed THRU on voice %d", t + 1);
      p->reset(p);
      render(p, 0, -1, 1);
      for (int t = 0; t < TRACKS; ++t) CHECK(tail(t) > 1e-3, "reset closed THRU on voice %d", t + 1);
      set(p, OWN + EDIT, 2);
      render(p, 0, -1, 1);
      for (int t = 0; t < TRACKS; ++t) CHECK(tail(t) < 1e-4, "THRU left a note on voice %d", t + 1);
      playing = 0;
      done(p);
   }
   {  /* A step continues on its voice after EDIT TRACK and ends on STOP. */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, O(0, MACHINE), 0);
      set(p, O(1, MACHINE), 0);
      set(p, T(0, AMP_DEC), 127);
      set(p, T(0, AMP_REL), 0);
      set(p, OWN + POLY, 1);
      load_notes(p, 16, 60, 67);
      playing = 1;
      render(p, 0, -1, 0);
      set(p, OWN + EDIT, 1);
      render(p, 0, -1, 0);
      CHECK(loud() == 0x20, "POLY source change cut a sustained step: %x", loud());
      playing = 0;
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(!loud(), "STOP left a note on a previous POLY source: %x", loud());
      done(p);
   }
   {  /* POLY with an arpeggiator four octaves wide: from key 120 its notes pass 127, which the plug-in drops (before 0.14.2 they
       * wrote past the held keys' table, which the sanitizers catch) */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, T(0, AMP_DEC), 127);
      set(p, OWN + POLY, 1);
      set(p, OWN + ARP + 0, 1);   /* KEY */
      set(p, OWN + ARP + 2, 1);   /* UP */
      set(p, OWN + ARP + 4, 3);   /* four octaves */
      note_now(p, 0, 120, 1);
      playing = 1;
      for (int i = 0; i < 4; ++i) render(p, 0, -1, 0);
      CHECK(loud(), "POLY, the arpeggiator on key 120: it plays");
      playing = 0;
      note_off(p, 0, 120);
      render(p, 0, -1, 0);   /* the release too (what an arpeggiator does in POLY is not built: see the README) */
      done(p);
   }
   {  /* a machine change leaves the track running: an effect assigned passes the input at once, with no note */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      render(p, 0, 60, 0);
      set(p, O(0, MACHINE), THRU);
      render(p, 0, -1, 0);
      CHECK(tail(0) < 1e-5, "THRU on track 1, no input: the instrument is gone: %g", tail(0));
      render(p, 0, -1, 1);
      CHECK((loud() & 1) && tail(0) > 1e-3, "and it passes the input: outputs %x, %g", loud(), tail(0));
      set(p, O(0, MACHINE), SAW);
      render(p, 0, -1, 1);
      const double early = tail(0);
      render(p, 0, -1, 1);
      render(p, 0, -1, 1);
      CHECK(tail(0) < 0.2 * early, "an instrument again: the input is gone, and the envelope that was open falls: %g then %g", early, tail(0));
      render(p, 0, 60, 0);
      CHECK(loud() & 1, "and it plays: outputs %x", loud());
      done(p);
   }
   {  /* the kit memory and SysEx */
      const clap_plugin_t *p = create(44100);
      uint8_t k[MX_KIT_SIZE], got[MX_KIT_SIZE];
      set(p, OWN + AUTO, 0);
      kit_of(p, 9, k);
      CHECK(k[0] == 0xff && k[0x0b] == 90 && k[0x1c1] == 1 && k[0x11 + 8 + 2] == 64 && k[0x2b8] == 60, "nothing in the memory yet: a new kit");
      memcpy(k, "TEST", 5);
      k[0x1c1] = 4; k[0x0b] = 55; k[0x11] = 77; k[0x11 + 32 + 1] = 100;                 /* track 1: SAW, level 55, UNIL 77, LFO1 DEST the raw 100 */
      k[0x1c1 + 1] = 40; k[0x0b + 1] = 80; k[0x11 + 72] = 99; k[0x11 + 72 + 8 + 2] = 101;   /* track 2: a machine the unit has not */
      k[0x1c1 + 2] = 13; k[0x1c7 + 2] = 2 | 0x08; k[0x1cf] = (uint8_t)(k[0x1cf] | 2 << 4);    /* track 3: REVERB on CD, reading BUS CD */
      k[0x2aa] &= (uint8_t)~8; k[0x2ad + 4] = 2; k[0x2ac] &= (uint8_t)~32; k[0x2b3 + 1] &= (uint8_t)~1;
      k[0x2b6] = 3; k[0x2b7] = 5; k[0x2b8] = 50; k[0x2b9] = 4;
      for (int t = 0; t < TRACKS; ++t) k[0x11 + 72 * t + 64] = 20;
      k[0x1d2 + 36 + 5] = 2; k[0x21a + 36 + 5] = 6; k[0x262 + 36 + 5] = (uint8_t)-30;   /* track 4's JOY U, second row */
      k[0x1d2 + 36 + 8] = 4; k[0x21a + 36 + 8] = 1; k[0x262 + 36 + 8] = 12;             /* and its VEL, first row */
      k[0x1d1] = 1 << 3;
      kit_send(p, 9, k);
      CHECK(get(p, T(0, 0)) != 77 && get(p, O(0, MACHINE)) == SAW - 0, "a kit received is in the memory, not played");
      kit_of(p, 9, got);
      CHECK(!memcmp(k, got, MX_KIT_SIZE), "and comes back byte for byte");
      info_rescans = 0;
      command(p, MX_LOAD_KIT, 9);
      CHECK(info_rescans, "a kit loaded: the host reads the parameters again");
      CHECK(get(p, O(0, MACHINE)) == SAW && get(p, T(0, LEVEL)) == 55 && get(p, T(0, 0)) == 77 && get(p, T(0, 33)) == 6, "track 1 of the kit: UNIL %g, LFO1 DEST %g", get(p, T(0, 0)), get(p, T(0, 33)));
      CHECK(get(p, O(1, MACHINE)) == 0 && get(p, T(1, LEVEL)) == 0 && get(p, T(1, 0)) == 0 && get(p, T(1, 10)) == 101, "an unknown machine's track loads empty: machine %g, level %g, DEC %g", get(p, O(1, MACHINE)), get(p, T(1, LEVEL)), get(p, T(1, 10)));
      CHECK(get(p, O(2, MACHINE)) == 9 && get(p, O(2, INPUT)) == 5 && get(p, O(2, OUT_AB)) == 0 && get(p, O(2, OUT_CD)) == 1, "track 3: REVERB on CD from BUS CD: input %g", get(p, O(2, INPUT)));
      CHECK(get(p, T(3, 57)) == 0 && get(p, T(2, 57)) == 1 && get(p, OWN + TRIG_POS + 4) == 3 && get(p, OWN + PORTA + 5) == 0 && get(p, OWN + PORTA + 4) == 1
            && get(p, OWN + LEGATO + TRACKS) == 0 && get(p, OWN + LEGATO) == 1, "LP KEY, TRIG POS, KIT > TRIG of the kit");
      CHECK(get(p, OWN + MULTI_MODE) == 0 && get(p, OWN + SPLIT_KEY) == 50 && get(p, OWN + SPLIT_TRACK) == 4 && get(p, OWN + MENV_ATK) == 20, "MULTI TRIG of the kit (SEQ TRNSP is ALL TRK here): %g", get(p, OWN + MULTI_MODE));
      CHECK(get(p, OWN + JOY + JOY_PER * 3 + 15) == 2 && get(p, OWN + JOY + JOY_PER * 3 + 16) == 6 && get(p, OWN + JOY + JOY_PER * 3 + 17) == 64 - 30
            && get(p, T(3, 66)) == 4 && get(p, T(3, 67)) == 1 && get(p, T(3, 68)) == 64 + 12 && get(p, OWN + JOY + JOY_PER * 3 + 25) == 1 && get(p, OWN + JOY + JOY_PER * 2 + 25) == 0,
            "KIT ASSIGN of the kit: %g %g %g", get(p, OWN + JOY + JOY_PER * 3 + 15), get(p, OWN + JOY + JOY_PER * 3 + 16), get(p, OWN + JOY + JOY_PER * 3 + 17));
      p->reset(p);   /* a machine changed on a running track lets what the old one left in the filter through; not here */
      render(p, 0, 60, 0);
      CHECK(loud() == 3, "the kit plays: track 1 on AB, nothing on the bus track 3 reads: outputs %x", loud());
      p->reset(p);
      render(p, 1, 60, 0);
      CHECK(loud() == 0, "track 2 is empty: outputs %x", loud());
      command(p, MX_SAVE_KIT, 10);
      kit_of(p, 10, got);
      CHECK(!memcmp(k, got, MX_KIT_SIZE), "saved with nothing moved: the kit as it came, the unknown machine, SEQ TRNSP and TIMING with it");
      set(p, T(1, LEVEL), 100);   /* the empty track put to use: it is GND SIN in the kit now */
      set(p, T(0, 33), 2);
      set(p, OWN + MENV_ATK, 21);
      set(p, O(2, INPUT), 1);
      command(p, MX_SAVE_KIT, 10);
      kit_of(p, 10, got);
      CHECK(got[0x1c1 + 1] == 1 && got[0x0b + 1] == 100 && got[0x11 + 72] == 0 && got[0x11 + 32 + 1] == 32 && got[0x11 + 72 * 5 + 64] == 21 && got[0x1c7 + 2] == (2 | 0x50) && !(got[0x1cf] >> 4 & 3),
            "what moved is written: machine %d, level %d, LFO1 DEST %d, input %x", got[0x1c1 + 1], got[0x0b + 1], got[0x11 + 32 + 1], got[0x1c7 + 2]);
      got[0x1c1 + 1] = k[0x1c1 + 1]; got[0x0b + 1] = k[0x0b + 1]; got[0x11 + 72] = k[0x11 + 72]; got[0x11 + 32 + 1] = k[0x11 + 32 + 1]; got[0x1c7 + 2] = k[0x1c7 + 2]; got[0x1cf] = k[0x1cf];
      for (int t = 0; t < TRACKS; ++t) got[0x11 + 72 * t + 64] = 20;
      CHECK(!memcmp(k, got, MX_KIT_SIZE), "and nothing else");
      /* refused: a wrong checksum, a wrong length, another version, a cut message, an empty place to load */
      static uint8_t msg[MX_MESSAGE(MX_KIT_SIZE)], runs[2 * MX_KIT_SIZE];
      memset(k + 0x0b, 1, 6);
      const int n = mx_dump(MX_KIT, MX_KIT_VERSION, 9, k, MX_KIT_SIZE, msg, runs);
      for (int bad = 0; bad < 4; ++bad) {
         static uint8_t m[sizeof msg];
         memcpy(m, msg, sizeof m);
         if (bad == 0) m[n - 4] ^= 1;
         if (bad == 1) m[n - 2] ^= 1;
         if (bad == 2) m[7] = 3;
         if (bad == 3) m[n - 9] = 0xf7;
         sysex(p, m, bad == 3 ? n - 8 : n);
         kit_of(p, 9, got);
         CHECK(got[0x0b] == 55, "a bad dump %d taken", bad);
      }
      command(p, MX_LOAD_KIT, 77);
      CHECK(get(p, T(0, LEVEL)) == 55, "an empty place loaded");
      sysex(p, msg, n);
      command(p, MX_LOAD_KIT, 9);
      p->reset(p);   /* else the level gets there by the knobs' slew */
      render(p, 0, 60, 0);
      CHECK(get(p, T(0, LEVEL)) == 1 && rms(0) < 1e-4, "the same kit at level 1: track 1's level %g, output %g", get(p, T(0, LEVEL)), rms(0));
      done(p);
   }
   {  /* A dump can hold more chord notes than the panel can add, and
       * mask bits and stored notes need not correspond one for one. */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
      static uint8_t b[MX_PATTERN_SIZE], got[MX_PATTERN_SIZE];
      set(p, OWN + ROUTING, 2);
      set(p, T(0, AMP_DEC), 127);
      pat_of(p, 0, b);
      for (int m = 0; m < 4; ++m) b[(m < 3 ? 0x30 * m : XP_NONE) + 7] = 1;
      b[XP_PITCH] = 48;
      b[XP_ARP_MODE] = 1;
      b[XP_ARP_SPEED] = 1;
      b[XP_CHORD + 7] = 5;   /* step 3 has a bit but no notes */
      b[XP_CHORDS] = 9;
      for (int i = 0; i < 9; ++i) {
         b[XP_CHORD_LIST + 2*i] = (uint8_t)(2 * (i < 5 ? 49+i : 79+i));
         b[XP_CHORD_LIST + 2*i+1] = (uint8_t)(i < 7 ? 0 : i == 7 ? 3 : 1);
      }
      b[XP_LOCKS-2] = 0x31;   /* unused count bytes with no assigned slots */
      b[XP_LOCKS-1] = 0x12;
      pat_send(p, 0, b);
      pat_of(p, 0, got);
      CHECK(!memcmp(b, got, sizeof b), "the long chord, unused entries and empty slot count survive a request");
      Buffer a = {0};
      clap_ostream_t os = {&a, buf_write};
      clap_istream_t is = {&a, buf_read};
      CHECK(state->save(p, &os), "save a long chord");
      got[XP_CHORDS] = 5;
      pat_send(p, 0, got);
      p->reset(p);
      playing = 1;
      render(p, 0, -1, 0);
      const int short_chord = periods(0);
      playing = 0;
      render(p, 0, -1, 0);
      CHECK(state->load(p, &is), "restore a long chord");
      free(a.data);
      set(p, OWN + SWING, 13);
      b[XP_AMOUNT + 3] = 13;
      pat_of(p, 0, got);
      CHECK(!memcmp(b, got, sizeof b), "recall and an unrelated SWING edit preserved the chord list");
      p->reset(p);
      playing = 1;
      render(p, 0, -1, 0);
      /* At SPD 1 and 120 bpm, each high note replaces about six cycles
       * of a low note with about 44. One high note alone must fail. */
      CHECK(short_chord > 40 && periods(0) > short_chord + 60,
            "ARP after recall plays both high notes past the first five: %d vs %d periods", periods(0), short_chord);
      playing = 0;
      done(p);
   }
   {  /* a pattern's SysEx dump */
      const clap_plugin_t *p = create(44100);
      static uint8_t b[MX_PATTERN_SIZE], got[MX_PATTERN_SIZE], kit[MX_KIT_SIZE], msg[MX_MESSAGE(MX_PATTERN_SIZE)];
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      pat_of(p, 5, b);
      CHECK(b[XP_LENGTH] == 16 && b[XP_PITCH] == 0xff && b[XP_LOCKS] == 0xff && b[XP_SWING + 7] == 0xaa && b[XP_ARP_SPEED] == 5 && b[XP_MIDI_SWING + 7] == 0xaa && !b[XP_AMP + 7],
            "a pattern never touched is a cleared one");
      for (int m = 0; m < 4; ++m) b[(m < 3 ? 0x30 * m : XP_NONE) + 6] = b[(m < 3 ? 0x30 * m : XP_NONE) + 7] = 0x55;   /* track 1: a note on every second step */
      for (int i = 0; i < 16; i += 2) b[XP_PITCH + i] = 60;
      b[XP_SLOTS + 1] = 1 << 5;        /* its VOL locked, slot 0: 0 on step 3, the render's second note */
      b[XP_LOCKS + 2] = 0;
      b[XP_LOCKS - 1] = 1;             /* one slot taken, as the unit counts them at +0x556 */
      b[XP_ARP_PLAY + 3] = 2 | 12 << 3; /* track 4's OJMP 12: four bits */
      b[XP_KIT] = 9;
      b[XP_TR_TRACK] = 12;
      b[XP_AMOUNT + 3] = 20;
      b[XP_ARP_STEPS + 3] = 70;
      b[0xc0 + 3] = 0x77;              /* something on a MIDI track */
      pat_send(p, 5, b);
      pat_of(p, 5, got);
      CHECK(!memcmp(b, got, MX_PATTERN_SIZE), "a pattern received comes back byte for byte");
      got[XP_LOCKS - 1] = 0;
      pat_send(p, 5, got);
      pat_of(p, 5, got);
      CHECK(got[XP_LOCKS - 1] == 1, "the count of lock slots taken is written (+0x556): %d", got[XP_LOCKS - 1]);
      command(p, MX_LOAD_PATTERN, 5);
      CHECK(get(p, OWN + PAT_BANK) == 0 && get(p, OWN + PAT_NUMBER) == 5 && get(p, T(3, NUMBER)) == 5, "LOAD PATTERN: number %g", get(p, OWN + PAT_NUMBER));
      set(p, OWN + SPLIT_KEY, 60);   /* a flush: the parameters show the pattern's settings */
      CHECK(get(p, OWN + TR_TRACK) == 64 + 12 && get(p, OWN + SWING) == 20, "its TRANSPOSE and swing: %g %g", get(p, OWN + TR_TRACK), get(p, OWN + SWING));
      set(p, T(0, AMP_DEC), 20);
      playing = 1;
      render(p, 0, -1, 0);
      CHECK(loud() == 1 && energy(0, 0, 8000) > 100 * energy(0, 12000, 20000), "it plays on track 1, the first note and not the locked second: outputs %x, %g then %g", loud(), energy(0, 0, 8000), energy(0, 12000, 20000));
      const double whole = rms(0);
      CHECK(get(p, OWN + ARP + ARP_PER * 3 + 3) == 12, "OJMP has four bits: %g", get(p, OWN + ARP + ARP_PER * 3 + 3));
      b[XP_LOCKS + 2] = 127;   /* the second note heard, */
      pat_send(p, 5, b);
      p->reset(p);
      render(p, 0, -1, 0);
      const double second = energy(0, 12000, 20000);
      p->reset(p);
      render(p, 0, 60, 0);   /* and with a key from outside held on the track: the sequencer's notes wait (0x2c02aa) */
      CHECK(second > 1e-4 && energy(0, 12000, 20000) < second / 100, "a key held on the track: its sequencer sends nothing: %g, was %g", energy(0, 12000, 20000), second);
      note_off(p, 0, 60);
      b[XP_LOCKS + 2] = 0;
      b[XP_LOCKS] = 0;   /* VOL 0 on the first note too */
      b[XP_TR_TRACK] = 5;
      pat_send(p, 5, b);
      set(p, OWN + SPLIT_KEY, 60);
      CHECK(get(p, OWN + TR_TRACK) == 64 + 5, "a dump of the pattern playing: the parameters show its settings: %g", get(p, OWN + TR_TRACK));
      p->reset(p);
      render(p, 0, -1, 0);
      CHECK(rms(0) < whole / 20, "with every note's VOL locked at 0 it is silent: %g of %g", rms(0), whole);
      playing = 0;
      /* its kit: nothing there yet, so the kit stayed; once kit 10 is in the memory, the pattern beginning brings it */
      CHECK(get(p, T(0, LEVEL)) == 127, "no kit 10 yet: the kit stays");
      kit_of(p, 9, kit);
      kit[0x1c1] = 4; kit[0x0b] = 44;
      kit_send(p, 9, kit);
      command(p, MX_LOAD_PATTERN, 0);
      command(p, MX_LOAD_PATTERN, 0);
      CHECK(get(p, T(0, LEVEL)) == 127, "pattern A01 names no kit");
      command(p, MX_LOAD_PATTERN, 5);
      command(p, MX_LOAD_PATTERN, 5);
      CHECK(get(p, T(0, LEVEL)) == 44, "the pattern brings its kit: track 1's level %g", get(p, T(0, LEVEL)));
      set(p, T(0, LEVEL), 99);
      command(p, MX_LOAD_PATTERN, 0);
      command(p, MX_LOAD_PATTERN, 0);
      CHECK(get(p, T(0, LEVEL)) == 99, "a pattern with no kit leaves the kit as it is played");
      kit[0x0b] = 61;
      kit_send(p, 12, kit);
      b[XP_KIT] = 12;
      pat_send(p, 0, b);   /* a dump of the pattern playing brings its kit at once, as on the unit */
      command(p, MX_KIT_ASK, 0);
      CHECK(get(p, T(0, LEVEL)) == 61, "a dump of the pattern playing brings its kit: %g", get(p, T(0, LEVEL)));
      b[XP_KIT] = 9;
      /* Refuse unsupported versions and bad checksums without replacing the pattern. */
      b[XP_LENGTH] = 32;
      for (int v = 1; v <= 7; v += 6) {
         sysex(p, msg, pat_make(5, v, b, msg));
         pat_of(p, 5, got);
         CHECK(got[XP_LENGTH] == 16, "a pattern of version %d taken", v);
      }
      for (int v = 4; v <= 6; v += 2) {
         const int n = pat_make(5, v, b, msg);
         msg[n - 4] ^= 1;
         sysex(p, msg, n);
         pat_of(p, 5, got);
         CHECK(got[XP_LENGTH] == 16, "version %d with a wrong checksum taken", v);
      }
      /* A chord on the first step of both lists. A request always returns version 6. */
      for (int v = 2; v <= 6; ++v) {
         mx_pattern_clear(b);
         b[XP_LENGTH] = 32;
         b[XP_TR_SCALE] = b[0x440] = 2;
         b[XP_TR_KEY] = b[0x446] = 3;
         b[XP_AMP + 7] = b[XP_CHORD + 7] = b[0xc0 + 7] = 1;
         b[XP_PITCH] = 60;
         b[XP_CHORD_LIST] = 64 * 2;
         b[XP_CHORD_LIST + 2] = 67 * 2;
         b[0x14d8] = 50 * 2;
         b[0x14da] = 57 * 2;
         b[v == 2 ? XP_CHORDS + 1 : XP_CHORDS] = 2;
         b[v == 2 ? XP_CHORDS : 0x553] = 2;
         sysex(p, msg, pat_make(127, v, b, msg));
         pat_of(p, 127, got);
         CHECK(got[XP_LENGTH] == 32 && got[XP_TR_KEY] == (v < 6 ? 9 : 3) && got[0x446] == got[XP_TR_KEY], "version %d keys", v);
         CHECK(got[XP_CHORDS] == 2 && got[XP_PITCH] == (v <= 4 ? 67 : 60) && got[XP_CHORD_LIST] == 128 &&
               got[XP_CHORD_LIST + 2] == (v <= 4 ? 120 : 134) && got[XP_ARP_PLAY] == (v <= 4 ? 8 : 0), "version %d chord", v);
         CHECK(got[0x553] == 2 && got[0x14d8] == (v <= 4 ? 114 : 100) && got[0x14da] == (v <= 4 ? 100 : 114) &&
               got[XP_MIDI_ARP] == (v <= 4 ? 8 : 0), "version %d MIDI chord", v);
      }
      done(p);
   }
   {  /* VO-6 on a track: its knobs' names, and it speaks */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
      clap_param_info_t pi;
      char text[64];
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, O(1, MACHINE), VO6);
      info(p, T(1, 4), &pi);
      CHECK(!strcmp(pi.name, "2 CONS") && params->value_to_text(p, T(1, 4), 64, text, sizeof text) && !strcmp(text, "N"), "VO-6 on track 2: %s at 64 reads %s", pi.name, text);
      CHECK(params->value_to_text(p, O(1, MACHINE), VO6, text, sizeof text) && !strcmp(text, "VO-6"), "its name in the list: %s", text);
      set(p, T(1, AMP_DEC), 127);
      render(p, 1, 48, 0);
      CHECK(loud() == 2 && tail(1) > 1e-3, "it speaks on its own output: outputs %x, %g", loud(), tail(1));
      done(p);
   }
   {  /* SID and the DigiPRO machines: their names, their lists' texts, and each sounds */
      static const char *const name[5] = {"SID 6581", "DPRO WAVE", "DPRO BBOX", "DPRO DDRW", "DPRO DENS"};
      const clap_plugin_t *p = create(44100);
      const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
      clap_param_info_t pi;
      char text[64];
      double v = 0;
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      for (int m = SID; m <= DENS; ++m) {
         set(p, O(1, MACHINE), m);
         CHECK(params->value_to_text(p, O(1, MACHINE), m, text, sizeof text) && !strcmp(text, name[m - SID]), "machine %d in the list: %s", m, text);
         set(p, T(1, AMP_DEC), 127);
         p->reset(p);
         render(p, 1, 48, 0);
         CHECK(loud() == 2 && (m == BBOX || tail(1) > 1e-4), "%s sounds on its own output: outputs %x, %g", name[m - SID], loud(), tail(1));   /* the drum of BBOX has ended by then */
      }
      set(p, O(1, MACHINE), SID);
      info(p, T(1, 3), &pi);
      CHECK(!strcmp(pi.name, "2 WAVE") && get(p, T(1, 2)) == 96 && get(p, T(1, 6)) == 64, "SID's knobs: %s, PWRS %g, MFRQ %g", pi.name, get(p, T(1, 2)), get(p, T(1, 6)));
      CHECK(params->value_to_text(p, T(1, 3), 25, text, sizeof text) && !strcmp(text, "TRI") && params->value_to_text(p, T(1, 3), 26, text, sizeof text) && !strcmp(text, "SAW")
            && params->value_to_text(p, T(1, 3), 127, text, sizeof text) && !strcmp(text, "NOIS"), "SID's WAVE reads as the unit's list: %s", text);
      CHECK(params->value_to_text(p, T(1, 4), 96, text, sizeof text) && !strcmp(text, "R+S") && params->value_to_text(p, T(1, 5), 64, text, sizeof text) && !strcmp(text, "PRCH")
            && params->value_to_text(p, T(1, 2), 96, text, sizeof text) && !strcmp(text, "ON"), "MOD, MSRC and PWRS too: %s", text);
      CHECK(params->text_to_value(p, T(1, 3), "MIX", &v) && v == 77 && params->text_to_value(p, T(1, 4), "sync", &v) && v == 64, "a list's entry typed: %g", v);
      set(p, O(1, MACHINE), DDRW);
      CHECK(params->value_to_text(p, T(1, 0), 2, text, sizeof text) && !strcmp(text, "HSIN") && params->value_to_text(p, T(1, 2), 127, text, sizeof text) && !strcmp(text, "FEM]"), "DDRW's waves by the Digibank's names: %s", text);
      set(p, O(1, MACHINE), WAVE);
      CHECK(params->value_to_text(p, T(1, 0), 127, text, sizeof text) && !strcmp(text, "S32") && params->value_to_text(p, T(1, 4), 43, text, sizeof text) && !strcmp(text, "SFRQ"), "WAVE's lists: %s", text);
      /* SID on track 2 following track 1's pitch (MSRC PRCH, MOD SYNC): another note on track 1 changes track 2's sound */
      set(p, O(1, MACHINE), SID);
      set(p, T(1, 4), 64); set(p, T(1, 5), 64); set(p, T(1, AMP_DEC), 127);
      double heard[2];
      for (int k = 0; k < 2; ++k) {
         p->reset(p);
         note_now(p, 0, 36 + 19 * k, 1);
         render(p, 1, 48, 0);
         heard[k] = tail(1);
      }
      CHECK(heard[0] > 1e-4 && heard[1] > 1e-4 && fabs(heard[0] - heard[1]) > 1e-6, "SID synced to the track before it: %g and %g", heard[0], heard[1]);
      done(p);
   }
   {  /* 0.24.0: a user's DigiPRO waveform over MIDI, as Mono Extra's 0.12.0. Its dump is taken into the Digibank's place, DDRW
         plays and names it, the state keeps it (as version 14; with none it stays 13), and it goes out again as the same bytes */
      enum { PACKED = 2044 * 3 / 7 * 8, WHOLE = 14 + PACKED + 5 };
      static uint8_t w[2044 * 3], msg[WHOLE];
      static const uint8_t head[10] = {0xf0, 0x00, 0x20, 0x3c, 0x03, 0x00, 0x5d, 1, 1, 5};   /* place 6 */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
      const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
      char text[64];
      int at = 0;
      unsigned sum = 0;
      for (int len = 1024; len >= 4; len /= 2) for (int i = 0; i < len; ++i, ++at) w[3 * at] = i < len / 2 ? 0x30 : 0xd0;   /* a square, at each of the ten levels */
      memcpy(msg, head, 10);
      memcpy(msg + 10, "TEST", 4);
      for (int i = 0; i < 2044 * 3; i += 7) {
         uint8_t *g = msg + 14 + i / 7 * 8;
         g[0] = 0;
         for (int j = 0; j < 7; ++j) { g[0] |= (uint8_t)((w[i + j] >> 7) << (6 - j)); g[1 + j] = w[i + j] & 0x7f; }
      }
      for (int i = 10; i < 14 + PACKED; ++i) sum += msg[i];
      msg[14 + PACKED] = (uint8_t)(sum >> 7 & 0x7f); msg[15 + PACKED] = (uint8_t)(sum & 0x7f);
      msg[16 + PACKED] = 0x1b69 >> 7; msg[17 + PACKED] = 0x1b69 & 0x7f; msg[18 + PACKED] = 0xf7;
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, O(0, MACHINE), DDRW);
      set(p, T(0, 0), 2 * 5);   /* WAV1: the sixth place */
      set(p, T(0, 1), 0);       /* MIX: the first voice alone */
      set(p, T(0, AMP_DEC), 127);
      note_now(p, 0, 60, 1);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      const double factory = rms(0);
      Buffer a = {0}, b = {0};
      clap_ostream_t os = {&a, buf_write}, os2 = {&b, buf_write};
      clap_istream_t is = {&b, buf_read};
      CHECK(params->value_to_text(p, T(0, 0), 2 * 5, text, sizeof text) && strcmp(text, "TEST"), "the factory's wave in place 6: %s", text);
      CHECK(!command(p, 0x5e, 5), "no answer for a place with the factory's wave");
      CHECK(state->save(p, &os) && a.size > 8 && a.data[7] == 13, "with no waveform the state stays version 13: %d", a.size > 8 ? a.data[7] : -1);
      sysex(p, msg, WHOLE);
      CHECK(params->value_to_text(p, T(0, 0), 2 * 5, text, sizeof text) && !strcmp(text, "TEST"), "the place reads its name: %s", text);
      CHECK(params->value_to_text(p, T(0, 0), 2 * 4, text, sizeof text) && strcmp(text, "TEST"), "the place before it does not: %s", text);
      render(p, 0, -1, 0);
      const double own = rms(0);
      CHECK(own > 1e-3 && fabs(own - factory) > 0.05 * factory, "DDRW plays the user's wave: rms %g, the factory's %g", own, factory);
      CHECK(command(p, 0x5e, 5) == WHOLE && !memcmp(answer, msg, WHOLE), "asked for: the dump as it came, %d bytes", answered);
      msg[20] ^= 1;   /* damaged: refused, the place keeps what it had */
      memcpy(msg + 10, "BADX", 4);
      sysex(p, msg, WHOLE);
      CHECK(params->value_to_text(p, T(0, 0), 2 * 5, text, sizeof text) && !strcmp(text, "TEST"), "a damaged dump is refused: %s", text);
      memcpy(msg + 10, "TEST", 4);
      msg[20] ^= 1;
      CHECK(state->save(p, &os2) && b.size > 8 && b.data[7] == 14, "with one the state is version 14: %d", b.size > 8 ? b.data[7] : -1);
      const clap_plugin_t *q = create(44100);
      const clap_plugin_state_t *qs = q->get_extension(q, CLAP_EXT_STATE);
      const clap_plugin_params_t *qp = q->get_extension(q, CLAP_EXT_PARAMS);
      CHECK(qs->load(q, &is) && qp->value_to_text(q, T(0, 0), 2 * 5, text, sizeof text) && !strcmp(text, "TEST"), "the state brings the waveform: %s", text);
      CHECK(command(q, 0x5e, 5) == WHOLE && !memcmp(answer, msg, WHOLE), "the same bytes from the instance that loaded it");
      const clap_plugin_t *f = create(44100);   /* the same settings from the state saved before the import */
      const clap_plugin_state_t *fs = f->get_extension(f, CLAP_EXT_STATE);
      clap_istream_t before = {&a, buf_read};
      CHECK(fs->load(f, &before), "the version 13 state");
      render(q, 0, 60, 0);
      const double user = rms(0);
      render(f, 0, 60, 0);
      CHECK(user > 1e-3 && fabs(user - rms(0)) > 0.05 * rms(0), "the instance that loaded it plays it: rms %g, the factory's %g", user, rms(0));
      done(f);
      b.pos = 0;
      b.data[7] = 15;
      const uint8_t extended = 1;
      buf_write(&os2, &extended, 1);
      CHECK(qs->load(q, &is) && command(q, 0x5e, 5) == WHOLE && !memcmp(answer, msg, WHOLE), "version 15 with a waveform");
      b.pos = 0;
      b.data[7] = 14;
      --b.size;
      a.pos = 0;
      clap_istream_t old = {&a, buf_read};
      CHECK(qs->load(q, &old) && qp->value_to_text(q, T(0, 0), 2 * 5, text, sizeof text) && strcmp(text, "TEST") && !command(q, 0x5e, 5), "a version 13 state brings the factory's back: %s", text);
      b.size -= 7;   /* a state cut inside the waveforms is no state */
      CHECK(!qs->load(q, &is), "a state cut short is refused");
      free(a.data);
      free(b.data);
      done(q);
      done(p);
   }
   {  /* GND GND makes no sound; the unit's machine numbers of a kit are these machines */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, O(1, MACHINE), 21);
      render(p, 1, 48, 0);
      CHECK(loud() == 0, "GND GND is silent: outputs %x", loud());
      done(p);
   }
   pitch_timing();
   ring_timing();
   slide_lists();
   slide_across_patterns();
   for (int t = 0; t < TRACKS; ++t) {
      const int transfer = t < 2 ? 32 : t == 2 ? 16 : -5;   /* bus delay minus ADC offset */
      timing_test(44100, 67, t, transfer, false);
      timing_test(48000, 161, t, transfer, false);
      timing_test(96000, 321, t, transfer, false);
   }
   timing_test(44100, 67, 0, 16, true);   /* 6xMONO takes B's previous block */
   {  /* another rate */
      const clap_plugin_t *p = create(48000);
      const clap_plugin_latency_t *latency = p->get_extension(p, CLAP_EXT_LATENCY);
      CHECK(latency->get(p) == 161, "latency at 48 kHz: %u", latency->get(p));
      render(p, 2, 48, 0);
      CHECK(loud() == 3, "48 kHz: outputs %x", loud());
      done(p);
   }
   entry->deinit();
   CHECK(clean_settings(), "clean temporary settings");
   puts("PASS: the parameters, channels, outputs, NEIBOR, input, machines, MULTI TRIG, MULTI ENV, TRIG POS, KIT > TRIG, the pattern, TRANSPOSE, the joystick, swing, slide, the arpeggiators, the mutes, POLY, the kit memory, kit and pattern SysEx, user DigiPRO waveforms, state and rates");
   return 0;
}
