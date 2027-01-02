/* mono_track_super.h - Mono Track SUPER: six tracks on the unit's two DSP kernels.
 *
 * Part of mono_track_clap.c (included there). Each track is a whole Mono Track
 * (a Plugin: its parameters, sequencer, patterns, editor model), created here
 * and never given to the host. This file keeps the six, gives each a machine,
 * and runs their block words through the kernels of mono_six.h, which add what
 * lies between tracks: NEIBOR, the mix buses, AB=MIX and 6xMONO.
 *
 * Parameter ids: track t's parameter i is t x 256 + i; SUPER's own start at
 * 6 x 256. Notes go where the unit's note handler sends them (mono_six_host.h):
 * by MIDI channel 1-6, on the auto track channel to the track shown, on the
 * MULTI TRIG channel to all six or to a side of the keyboard, and on by TRIG
 * POS. POLY gives the six tracks to the voices of the track shown. The editor
 * is the one of the track EDIT TRACK names.
 * SPDX-License-Identifier: GPL-3.0-only */

_Static_assert(SU_TRACKS == 2 * MK_TRACKS, "six tracks (mono_track_ui.h has SUPER's own parameters' numbers)");
enum { SU_STRIDE = 256, SU_OWN = SU_TRACKS * SU_STRIDE };
enum { SU_KITS = MT_KITS, SU_NO_KIT = 0xff, SU_SYSEX = 1 << 18, SU_SYSEX_OUT = MX_MESSAGE(MX_PATTERN_SIZE) };
/* A pattern's settings that are not a track's steps, one byte each: TRANSPOSE's nineteen in the parameters' order, then
 * the swing amount, then the arpeggiators' nine a track. A pattern's record in a state: the first twenty, the six tracks'
 * swing masks, their slide masks, the arpeggiators' settings, and their rhythm and offset tracks of 16 bytes. */
enum { SU_SCENE_V10 = SU_JOY - SU_TR + 1, SU_SCENE = SU_SCENE_V10 + SU_ARP_PER * SU_TRACKS,
       SU_RECORD_V9 = SU_SCENE_V10 + 8 * SU_TRACKS, SU_RECORD_V10 = SU_RECORD_V9 + 8 * SU_TRACKS,
       SU_RECORD = SU_RECORD_V10 + SU_ARP_PER * SU_TRACKS + 16 * SU_TRACKS };
static int su_scene_param(int i) { return i < SU_JOY - SU_TR ? SU_TR + i : i < SU_SCENE_V10 ? SU_SWING : SU_ARP + i - SU_SCENE_V10; }   /* a pattern's settings that are not a track's steps: one byte each, in the parameters' order */
enum { SU_PARAMS_V1 = SU_AUTO, SU_PARAMS_V2 = SU_MULTI_CH, SU_PARAMS_V3 = SU_PORTA, SU_PARAMS_V4 = SU_MUTE, SU_PARAMS_V5 = SU_PAT_BANK, SU_PARAMS_V6 = SU_TR, SU_PARAMS_V7 = SU_JOY, SU_PARAMS_V8 = SU_SWING, SU_PARAMS_V10 = SU_ARP };   /* Mono Track 0.24.0 had no AUTO TRACK CH; Mono Super 0.1.0 nothing after it; 0.2.0 no KIT > TRIG; 0.4.0 no mutes; 0.5.0 no pattern of its own */
static const char *const su_own[SU_JOY - SU_ROUTING] = {"ROUTING", "EDIT TRACK", "AUTO TRACK CH", "MULTI TRIG CH", "MULTI MODE", "SPLIT KEY",
   "SPLIT TRACK", "MULTI ENV ATK", "MULTI ENV DEC", "MULTI ENV SUS", "MULTI ENV REL", "POLY",
   "1 TRIG POS", "2 TRIG POS", "3 TRIG POS", "4 TRIG POS", "5 TRIG POS", "6 TRIG POS",
   "1 PORTAMENTO", "2 PORTAMENTO", "3 PORTAMENTO", "4 PORTAMENTO", "5 PORTAMENTO", "6 PORTAMENTO",
   "1 LEGATO AMP", "2 LEGATO AMP", "3 LEGATO AMP", "4 LEGATO AMP", "5 LEGATO AMP", "6 LEGATO AMP",
   "1 LEGATO FILT", "2 LEGATO FILT", "3 LEGATO FILT", "4 LEGATO FILT", "5 LEGATO FILT", "6 LEGATO FILT",
   "1 LEGATO LFO", "2 LEGATO LFO", "3 LEGATO LFO", "4 LEGATO LFO", "5 LEGATO LFO", "6 LEGATO LFO",
   "1 MUTE", "2 MUTE", "3 MUTE", "4 MUTE", "5 MUTE", "6 MUTE", "PATTERN BANK", "PATTERN NUMBER", "PATTERN CHANGE", "PATTERNS",
   "PATTERN TRANSPOSE", "1 TRANSPOSE", "2 TRANSPOSE", "3 TRANSPOSE", "4 TRANSPOSE", "5 TRANSPOSE", "6 TRANSPOSE",
   "1 SCALE", "2 SCALE", "3 SCALE", "4 SCALE", "5 SCALE", "6 SCALE", "1 KEY", "2 KEY", "3 KEY", "4 KEY", "5 KEY", "6 KEY"};
static const unsigned char su_own_hi[SU_JOY - SU_ROUTING] = {2, SU_TRACKS - 1, 16, 16, 1, 127, SU_TRACKS - 1, 127, 127, 127, 127, 1, 6, 6, 6, 6, 6, 6,
   1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 7, 15, 1, 1,
   127, 127, 127, 127, 127, 127, 127, 3, 3, 3, 3, 3, 3, 11, 11, 11, 11, 11, 11};
static const unsigned char su_own_def[SU_JOY - SU_ROUTING] = {0, 0, 1, 7, 0, 60, 3, 0, 0, 127, 127, 0, 0, 0, 0, 0, 0, 0,   /* the unit's kit and channels, but AUTO TRACK CH */
   1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   /* PORTAMENTO ALWAYS, every legato trig on */
   0, 0, 0, 0, 0, 0, 0, 0, 0, 1,   /* no mute; pattern A01, a change at the end, one pattern for all six */
   64, 64, 64, 64, 64, 64, 64, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};   /* no transpose (64 is 0), SCALE ---, KEY C */
/* A joystick parameter's place in its track's 26: 0-23 a row's PAGE, DEST or ADD (source x 6 + row x 3 + which), 24 and 25 MIRR. */
static int su_joy(int k) { return k >= SU_JOY && k < SU_SWING ? (k - SU_JOY) % SU_JOY_PER : -1; }
/* An arpeggiator parameter's place in its track's nine, A_MODE.., the three trig switches from A_TRIG. */
static int su_arp(int k) { return k >= SU_ARP ? (k - SU_ARP) % SU_ARP_PER : -1; }
/* Shown one more than kept: SPD (the clock's period), RNGE (octaves), LEN (steps). */
static bool su_plus1(int k) { return su_arp(k) == A_SPD || su_arp(k) == A_RNGE || su_arp(k) == A_LEN; }
static bool su_signed(int k) { return (k >= SU_TR && k < SU_TR_SCALE) || (su_joy(k) >= 0 && su_joy(k) < SU_JOY_MIRR && su_joy(k) % 3 == 2); }   /* a transpose, a row's ADD: 64 is 0 */
static bool su_number(int k) { return k == SU_SPLIT_KEY || (k >= SU_MENV && k < SU_MENV + 4) || su_signed(k) || k == SU_SWING || su_plus1(k) || su_arp(k) == A_OJMP; }
/* A new kit's joystick rows (0x251aa0): the bend a whole tone each way, up closes the filter's width, down opens its base. */
static const unsigned char su_joy_def[SU_JOY_PER] = {0, 1, 64 + 63, 0, 0, 64,  0, 1, 64 - 63, 0, 0, 64,  3, 1, 64 - 63, 0, 0, 64,  3, 0, 64 + 63, 0, 0, 64,  1, 0};
static const char *const su_input[7] = {"NEIBOR", "INP A", "INP B", "INP A+B", "BUS AB", "BUS CD", "BUS EF"};
static const char *const su_routing[3] = {"NORMAL", "AB=MIX", "6xMONO"};
static const char *const su_per[SU_PER] = {"MACHINE", "OUT AB", "OUT CD", "OUT EF", "INPUT"};
static const unsigned char su_first[SU_TRACKS] = {MT_SAW, MT_PULS, MT_ENS, MT_STAT, MT_PAR, MT_DYN};

enum { SU_TRANSFER = 2 * MT_FRAMES };
typedef struct {
   Voice *voice;
   VoiceInit init;
   bool frame_start;
   uint8_t extended;
   int16_t tracking[2];
} SuTrackBlock;

typedef struct {
   SuTrackBlock track[SU_TRACKS];
   int32_t w[SU_TRACKS][MT_WORDS];
} SuBlock;

typedef struct {
   SuTrackBlock track;
   int32_t w[MT_WORDS];
} SuPending;

/* What SUPER COPY copies of a track: its steps in a pattern with what the pattern keeps for it, and its machine. */
typedef struct {
   uint64_t mask[UI_MASKS], swing, slide;
   uint8_t pitch[MT_STEPS], chord[MT_STEPS][UI_CHORD_MAX];
   int8_t lock[MT_STEPS][MT_LOCKS];
   MtListStep list[MT_STEPS];
   int8_t transpose[3], arp[SU_ARP_PER], rhythm[64];   /* TRACK transpose, SCALE, KEY; the arpeggiator and its rhythm track */
} SuSeq;
typedef struct { double machine, page[P_LEVEL], assign[12], joy[SU_JOY_PER], trig[5]; } SuMachine;   /* trig: PORTAMENTO, LEGATO AMP FILT LFO, TRIG POS */

typedef struct {
   _Atomic uint64_t value[SU_PARAMS];
   _Atomic uint64_t env[5];          /* six kit bytes each for MULTI ENV's ADSR and transpose PORT */
   _Atomic uint8_t own_flag[SU_PARAMS];   /* the editor's moves of SUPER's own parameters, as a track's ui_flag */
#ifdef MT_VST3
   double outgoing[SU_PARAMS];       /* editor and main-thread dispatcher */
#endif
   _Atomic bool own_any;              /* one of them is set */
   bool own_open[SU_PARAMS];          /* its gesture is open at the host (the thread that flushes) */
   _Atomic int8_t scene[UI_PATTERNS][SU_SCENE];   /* each pattern's TRANSPOSE settings and swing amount, as the unit keeps them in the pattern */
   _Atomic bool written[SU_PARAMS];
   _Atomic bool scene_written[UI_PATTERNS][SU_SCENE];
} SuControls;

typedef struct {
   int8_t lock[SU_TRACKS][UI_PATTERNS][MT_STEPS][MT_LOCKS];
   uint8_t list_byte[SU_TRACKS][UI_PATTERNS][3][5][UI_STEPS];
   uint8_t speed[SU_TRACKS][UI_PATTERNS];
   uint8_t kit, image[MX_KIT_SIZE];
} SuOther;

/* Mono input ownership is per channel and raw key. Remember the destinations
 * of overlapping presses, including the split and mutes at note-on. */
typedef struct { uint16_t count; uint8_t route[SU_TRACKS]; } SuInput;

/* The manager's monitor is separate from all six voices and their outputs.
 * The UI sends only a slot and octave. No preview state belongs in a project. */
enum { SU_WAVE_SIZE = 2048 * 3, SU_PREVIEW_STOP = -1 };
typedef struct {
   _Atomic int request;
   _Atomic bool sounding, offline, clear;
   int next, age, left, fade, pos;
   MonoDdrw voice;
   ms_acc freq;
   int32_t block[MT_FRAMES];
   uint8_t words[SU_WAVE_SIZE];
   const uint8_t *bank[MT_WAVE_SLOTS];
   Resampler down;   /* shares the output converter's coefficients, with its own history */
} SuPreview;

typedef struct {
   clap_plugin_t plugin;
   const clap_host_t *host;
   Plugin *track[SU_TRACKS];
   SuControls controls[2];
   _Atomic uint8_t primary;           /* slot owning the pre-0.29 automation IDs */
   _Atomic bool idle_info, pending_bank;   /* other machine changed, or inactive automation to preserve */
   SuOther *other;                    /* inactive pattern locks, main thread */
   _Atomic int16_t tracking[SU_TRACKS][2];
   _Atomic uint8_t extended;          /* experimental ranges, saved only in the project or preset */
   _Atomic bool changing_ranges;      /* publishing the converted controls */
   _Atomic bool changed;              /* a machine or EDIT TRACK changed: the host rescans, the editor follows */
   _Atomic uint32_t meter[SU_TRACKS][2];   /* each track's largest output sample since the editor last looked */
   /* main thread */
   int shown;                         /* the track whose editor is open */
   int scale_page;                    /* last SCALE page chosen in this window, shared by all tracks */
   int next_setup;                    /* JOY or ARP to reopen on the next track, per instance */
   int grid_cursor;                   /* framed pattern while the grid is open. Never saved */
   bool gui, hidden;                  /* hidden: the host hid the editor and has not shown it since */
   void *parent;
   /* audio thread */
   bool active, direct;
   uint32_t latency;
   uint64_t captured, rendered;
   uint8_t frame_ranges;             /* one encoding for a whole control frame */
   SuBlock *pipe;                    /* control frames held through FIR and input lookahead */
   uint32_t pipe_size;
   SuPending late[2];                /* the staggered transfers to tracks 3 and 4 */
   int pos;
   MonoSix six;
   MonoSixHost cpu;                   /* where a note goes */
   int8_t pos_set[SU_TRACKS];         /* TRIG POS as the handler has it, to see a parameter move */
   int8_t trig_set[4][SU_TRACKS];     /* and PORTAMENTO and the three LEGATO TRIG MODES */
   bool mute_set[SU_TRACKS];          /* and the mutes */
   const M6Msg *msg;                  /* the handler's message being handed to a track, with what the track's list made of it */
   double pat_seen[3];                /* PATTERN BANK, NUMBER and CHANGE as last given to the tracks */
   uint8_t scale[2][UI_PATTERNS];     /* each pattern's length and speed as last given to them, 0xff not yet */
   _Atomic uint8_t pat_told;          /* which of the three a track's own moved: the host is told SUPER's new value */
   _Atomic bool stale;                /* the tracks' own were moved here: the host reads the values again */
   _Atomic bool pat_fresh;            /* a state was loaded: SUPER's pattern and track 1's lengths are the ones to give */
   _Atomic bool scale_fresh;          /* a pattern was received or pasted: its lengths as the tracks have them are the ones to keep */
   _Atomic bool scene_fresh;          /* and the playing pattern's settings the ones to show */
   bool linked;                       /* PATTERNS as it was at the last look */
   MtJoy joy[SU_TRACKS];              /* the joystick as each track has it (in POLY: each voice's place) */
   int8_t joy_set[SU_TRACKS][SU_JOY_PER];   /* the joystick's rows and MIRR as last looked at */
   _Atomic bool joy_fresh;            /* a state was loaded: they are the ones to go by */
   _Atomic uint64_t swing[UI_PATTERNS][SU_TRACKS];   /* and each track's swing mask, a bit a step */
   _Atomic uint64_t slide[UI_PATTERNS][SU_TRACKS];   /* and its slide mask */
   _Atomic int8_t rhythm[UI_PATTERNS][SU_TRACKS][64];   /* and its arpeggiator's rhythm and offset track: -1 a rest, else the offset + 64 */
   double arp_clock;                  /* the MIDI clock the arpeggiators last ran (playing), or the part of one gone by (stopped) */
   unsigned after_arp;                /* timers due twice on a clock wait for its arpeggiators */
   bool arp_playing, arp_wrap;        /* a queued pattern waits until the outgoing arpeggiators have run */
   bool timeline, loop_due;
   double expected_beat, last_step;   /* position expected at the next host sample, in beats */
   int scene_at;                      /* the pattern whose settings the parameters show, -1 none yet */
   double scene_seen[SU_SCENE];       /* and the parameters as last taken */
   bool poly;                         /* the six tracks are the voices of track poly_track */
   int poly_track;
   uint8_t poly_channel[128];         /* input channel + 1 of each external POLY key, through layout changes */
   SuInput input[16][128];
   M6Routes routes;
   int32_t adc[2 * M6_INPUT];       /* interleaved stereo, starting at track 1 */
   double out[3][2][MT_FRAMES];
   Resampler up, down[3];
   /* The main thread writes slots. Audio only reads them on a pattern change.
    * No locks or callbacks are needed for ordinary control frames. */
   _Atomic unsigned kit_revision;     /* odd during publication, even for a stable selection */
   _Atomic uint8_t kit_source;        /* selected slot until the editor needs its own working image */
   _Atomic bool kit_loaded;
   uint8_t kit_base[SU_TRACKS][P_LEVEL+1];   /* before any edits after LOAD */
   uint8_t kit[SU_KITS][MX_KIT_SIZE]; /* the kits as the unit keeps them, byte for byte */
   uint8_t kit_has[SU_KITS];          /* the ones that were saved or received */
   uint8_t kit_now[MX_KIT_SIZE];      /* the image the parameters were last loaded from or saved to: what no parameter says stays in it */
   _Atomic uint8_t kit_at;            /* and its number */
   uint8_t *pat_raw[UI_PATTERNS];     /* a pattern's image as it was received: what there is no place for here (the MIDI tracks) goes back out with it */
   _Atomic uint8_t pat_kit[UI_PATTERNS];   /* each pattern's kit, as the unit's pattern names one; SU_NO_KIT: none, the kit stays */
   _Atomic bool pat_midi[UI_PATTERNS]; /* the three stored MIDI masks used by the empty-pattern test */
   _Atomic int pat_played;            /* last pattern considered for its kit */
   bool kit_wrap;                     /* a queued change, as opposed to a direct selection */
   uint64_t kit_env[5];               /* MULTI ENV fields when the kit was selected */
   /* the copied pattern's part that is not a track's (main thread; each track's own is in its MtUi.pat_clip) */
   bool clip_full;
   int8_t clip_scene[SU_SCENE], clip_rhythm[SU_TRACKS][64];
   uint64_t clip_swing[SU_TRACKS], clip_slide[SU_TRACKS];
   uint8_t clip_kit, *clip_raw;
   /* SUPER COPY's clipboards (main thread): TRACK is seq[0] with machine[0], MELODY seq[1], MACHINE machine[1] */
   SuSeq cp_seq[2];
   SuMachine cp_machine[2];
   int8_t cp_from[MT_CP_KINDS];   /* the track each came from, -1 none */
   /* SysEx on its way to the main thread (the audio thread writes at sx_head) and messages on their way out */
   uint8_t sx_in[SU_SYSEX];
   _Atomic uint32_t sx_head, sx_tail;
   uint8_t sx_out[SU_SYSEX_OUT];      /* main thread writes, audio thread sends: one message at a time */
   _Atomic uint32_t sx_out_size;      /* 0: none waiting */
   /* Two images per used slot. The main thread writes the image outside
    * play_wave. Audio takes all changed pointers together between buffers. */
   const uint8_t *wave[MT_WAVE_SLOTS], *play_wave[MT_WAVE_SLOTS];
   uint8_t *wave_mem[MT_WAVE_SLOTS];
   char wave_name[MT_WAVE_SLOTS][4];
   _Atomic bool wave_busy, wave_pending;
   MtWaveBrowser browser;    /* transient selection, never in the saved bank */
   SuPreview preview;
#ifdef MT_DIAGNOSTICS
   MtDiagnostics diag;
#endif
} Super;
#ifdef MT_DIAGNOSTICS
#include "mono_timing.h"
MtDiagnostics *mt_diag_track(const clap_plugin_t *track) {
   Super *u = ((Plugin *)track->plugin_data)->super;
   return u ? &u->diag : NULL;
}
MtDiagnostics *mt_diag_instrument(const clap_plugin_t *instrument) {
   return &((Super *)instrument->plugin_data)->diag;
}
#endif

/* Only the controls and allocator change owners. Keep the CPU and DSP state,
 * including the delay, on the same six physical tracks throughout playback. */
static Voice *allocated_voice(Plugin *s, int v) {
   return s->super && s->poly ? &((Super *)s->super)->track[v]->voice[0] : &s->voice[v];
}

#ifdef MT_CHECK   /* the lab's firmware comparison sees every block of the six */
void (*mt_super_hook)(const int32_t words[SU_TRACKS][MT_WORDS], const int32_t *adc, const int32_t bus[3][MK_BUS]);
#endif

static int su_slot(const Super *u) { return atomic_load_explicit(&u->extended, memory_order_relaxed) != XR_NORMAL; }
static int su_offset(const Super *u, int slot) { return slot == atomic_load(&u->primary) ? 0 : SU_ALT; }
/* IDs, including the offset of a gesture, stay put while the switch moves.
 * A pre-0.29 project keeps its original automation in the saved mode. */
static int su_decode(const Super *u, clap_id *id) {
   const int alt = *id >= SU_ALT;
   if (alt) *id -= SU_ALT;
   if (*id >= SU_OWN ? *id - SU_OWN >= SU_PARAMS : *id % SU_STRIDE >= NPARAM) return -1;
   return atomic_load(&u->primary) ^ alt;
}
static double su_at(const Super *u, int slot, int k) {
   return bits_to(atomic_load_explicit(&u->controls[slot].value[k], memory_order_relaxed));
}
static double su_value(const Super *u, int k) { return su_at(u, su_slot(u), k); }
/* An imported kit can contain a different MULTI ENV on every track.
 * One DSP uses track 1's ADSR, the other track 4's. The panel displays
 * track 1 and broadcasts just the knob that moved. Pack a field into
 * one atomic so audio never needs to read the main thread's kit image. */
static uint64_t su_env_repeat(int value) { return UINT64_C(0x010101010101) * (unsigned)value; }

static int su_env_byte(uint64_t field, int t) {
   const uint8_t x = (uint8_t)(field >> (8*t));
   return x > 127 ? 127 : x;
}

static uint64_t su_env_field(const Super *u, int slot, int i) {
   const uint64_t field = atomic_load_explicit(&u->controls[slot].env[i], memory_order_relaxed);
   if (i == 4) return field;
   /* Older states can store a knob edit separately from the original kit. */
   const int x = (int)lrint(su_at(u, slot, SU_MENV + i));
   return su_env_byte(field, 0) == x ? field : su_env_repeat(x);
}
/* The next selection can land before this note reaches the DSP. Keep
 * the machine and MULTI ENV from the same kit as its SYN and LEVEL. */
static void su_reload_kit(Plugin *s, Voice *v) {
   const Super *u = s->super;
   v->sounding = s->machine;
   /* Reload replaces earlier step targets. Only the locks still queued
    * for this frame run after the load (0x2483b6). In POLY the other
    * physical voices can still be using the source's earlier targets. */
   if (v == &s->voice[0])
      for (int id = 0; id < MT_LOCKS; ++id) if (s->queue[id] == QUEUE_NONE)
         atomic_store_explicit(&s->ui.active[id], -1, memory_order_relaxed);
   for (int i = 0; i < 5; ++i)
      v->env[i] = (uint8_t)su_env_byte(su_env_field(u, su_slot(u), i), v->index);
}

static void su_env_load(Super *u, int slot, const uint8_t *kit) {
   for (int i = 0; i < 5; ++i) {
      uint64_t field = 0;
      if (kit) for (int t = 0; t < SU_TRACKS; ++t)
         field |= (uint64_t)kit[XK_PAGES + XK_PER*t + 64 + i] << (8*t);
      atomic_store(&u->controls[slot].env[i], field);
   }
}

static void su_env_save(const Super *u, int slot, uint8_t *kit) {
   for (int i = 0; i < 5; ++i) {
      const uint64_t field = su_env_field(u, slot, i);
      for (int t = 0; t < SU_TRACKS; ++t)
         kit[XK_PAGES + XK_PER*t + 64 + i] = (uint8_t)(field >> (8*t));
   }
}

static void su_own_edit(Super *u, int slot, int k, double x) {
   if (k >= SU_MENV && k < SU_MENV + 4 && lrint(su_at(u, slot, k)) != lrint(x))
      atomic_store_explicit(&u->controls[slot].env[k - SU_MENV], su_env_repeat((int)lrint(x)), memory_order_relaxed);
   atomic_store_explicit(&u->controls[slot].value[k], to_bits(x), memory_order_relaxed);
}

static double su_hi(int k) {
   const int j = su_joy(k);
   if (k == SU_SWING) return 30;   /* 50% to 80% */
   if (k >= SU_ARP) { static const unsigned char hi[SU_ARP_PER] = {3, 95, 4, 15 /* OJMP's four bits (seen on the unit) */, 8, 15, 1, 1, 1}; return hi[su_arp(k)]; }
   if (j >= 0) return j >= SU_JOY_MIRR ? 1 : j % 3 == 0 ? 8 : j % 3 == 1 ? 7 : 127;
   return k >= SU_ROUTING ? su_own_hi[k - SU_ROUTING] : k % SU_PER == SU_MACHINE ? MT_MACHINES - 1 : k % SU_PER == SU_INPUT ? 6 : 1;
}
static double su_def(int k) {
   if (k == SU_SWING) return 0;
   if (k >= SU_ARP) { static const unsigned char def[SU_ARP_PER] = {0, 5, 0, 0, 0, 7, 1, 1, 1}; return def[su_arp(k)]; }   /* a cleared pattern's: off, 16ths, eight steps */
   if (k >= SU_JOY) return su_joy_def[su_joy(k)];
   if (k >= SU_ROUTING) return su_own_def[k - SU_ROUTING];   /* AUTO TRACK CH 1: what a host sends unless told otherwise */
   return k % SU_PER == SU_MACHINE ? su_first[k / SU_PER] : k % SU_PER == SU_OUT_AB ? 1 : k % SU_PER == SU_INPUT ? 3 : 0;
}

/* EDIT KIT (0x21499e, 0x24144e): plain confirmation resets all seven pages, FUNCTION resets SYN alone.
 * The editor can reset the machine already selected. Repeated host values leave it alone. */
typedef enum { MACHINE_HOST, MACHINE_ALL, MACHINE_SYN } MachineInit;
static bool su_select_machine(Plugin *s, int m) {
   if (m == s->machine) return false;
   s->machine = m;
   atomic_store_explicit(&s->start_note, start_of(m, 7), memory_order_relaxed);
   return true;
}
static bool assign_machine(Plugin *s, int slot, int m, MachineInit init) {
   MtKnobs *bank = &s->knobs[slot];
   atomic_store(&bank->machine, m);
   const bool changed = su_select_machine(s, m);
   if (!changed && init == MACHINE_HOST) return false;
   atomic_store(&s->assigned, true);
   bool edited = changed;
   const int end = init == MACHINE_SYN ? P_AMP : P_LEVEL;
   for (int id = 0; id < end; ++id) {
      /* A full editor reset gives FX the unit's envelope. Host automation retains Super's open FX defaults. */
      const double v = init == MACHINE_ALL && id >= P_AMP && id < P_FILT ? knob_def[0][id - P_AMP] : current_default(bank, id);
      edited = edited || knob_at(bank, id) != v;
      atomic_store_explicit(&bank->value[id], to_bits(v), memory_order_relaxed);
      atomic_store_explicit(&s->ui.active[id], -1, memory_order_relaxed);
   }
   return edited;
}

static void su_remotes_changed(Super *u) {
   const clap_host_remote_controls_t *hr = u->host->get_extension ? u->host->get_extension(u->host, CLAP_EXT_REMOTE_CONTROLS) : NULL;
   if (hr && hr->changed) hr->changed(u->host);
}
static void su_refresh_editor(Super *u) {
   atomic_store(&u->changed, true);   /* rescan the parameters and rebuild the editor on the next main-thread callback */
   if (u->host->request_callback) u->host->request_callback(u->host);
}
static bool su_pick_machine(Super *u, int slot, int t, double x, MachineInit init) {
   const int k = SU_PER * t + SU_MACHINE;
   const bool moved = su_at(u, slot, k) != x;
   atomic_store_explicit(&u->controls[slot].value[k], to_bits(x), memory_order_relaxed);
   return assign_machine(u->track[t], slot, (int)lrint(x), init) || moved;
}
static void su_pattern_sync(Super *u);
static void su_scene_sync(Super *u);
static void su_set_at(Super *u, int slot, int k, double x) {
   x = clamp(x, 0, su_hi(k));
   if (k < SU_ROUTING && k % SU_PER == SU_MACHINE) {
      if (su_pick_machine(u, slot, k / SU_PER, x, MACHINE_HOST)) su_refresh_editor(u);
      return;
   }
   if (k >= SU_TR) su_scene_sync(u);   /* first what a load or another pattern put there: the move is of that */
   su_own_edit(u, slot, k, x);
   /* Changing speed also changes the loop length. JOY ADD follows PAGE and DEST. */
   const int j = su_joy(k);
   if (su_arp(k) == A_SPD || (j >= 0 && j < SU_JOY_MIRR && j % 3 != 2))
      atomic_store_explicit(&u->track[0]->text_due, true, memory_order_relaxed);
   if (k >= SU_PAT_BANK && k < SU_TR) su_pattern_sync(u);
   if (k >= SU_PAT_BANK) su_scene_sync(u);   /* a setting moved, or another pattern's are the ones to show */
   if (k == SU_EDIT) su_refresh_editor(u);
}

static void su_set(Super *u, int k, double x) { su_set_at(u, su_slot(u), k, x); }

/* Word 37's bits that are not the track's own: the buses it goes to, an FX machine's input, the unit's routing mode. */
static uint32_t su_route(const Super *u, int t) {
   static const uint32_t input[7] = {MK_AUX_IN, MK_AUX_IN | MK_ADC_L, MK_AUX_IN | MK_ADC_R, MK_AUX_IN | MK_ADC_L | MK_ADC_R,
      MK_BUS_IN | MK_BUS_AB, MK_BUS_IN | MK_BUS_CD, MK_BUS_IN | MK_BUS_EF};
   const int mode = (int)lrint(su_value(u, SU_ROUTING));
   uint32_t r = mode == 1 ? MK_AB_MIX : mode == 2 ? MK_6_MONO : 0;
   if (MT_FX(u->track[t]->machine)) r |= input[(int)lrint(su_value(u, SU_PER * t + SU_INPUT))];
   for (int b = 0; b < 3; ++b)
      if (su_value(u, SU_PER * t + SU_OUT_AB + b) >= 0.5) r |= 1u << b;
   return r;
}

/* ---- the kit: the unit's 0x2ba bytes and the parameters -----------------------------------------------------------
 * The parameters are the kit being played, as the unit's current kit is. Its 128 kits in memory are kept in the unit's
 * own layout (mono_six_sysex.h), so a dump from the unit goes in and out byte for byte; LOAD puts one into the
 * parameters and SAVE the parameters into one. What a kit holds that Mono Super has no parameter for (its name, the
 * MIDI tracks' page, TIMING, MULTI MODE's two sequencer modes) stays in the image the parameters came from and goes
 * back out with them: a byte is written only when its parameter no longer says what the byte says.
 * A track whose machine is not one of the unit's loads empty: GND SIN at level 0,
 * with the kit's other pages. Saved untouched, it is the kit's machine again.
 * The controls show the new kit at selection. Its sounding targets are taken separately by each physical track. */
/* A new kit, as the unit makes it (0x24333a). */
static const uint8_t su_kit_pages[9][8] = {{0, 0, 0, 0, 0, 0, 0, 64}, {0, 0, 64, 64, 64, 64, 64, 0}, {0, 127, 0, 0, 0, 32, 64, 64}, {64, 64, 0, 64, 64, 28, 0, 127},
      {0, 64, 0, 0, 1, 64, 0, 0}, {0, 64, 0, 0, 1, 64, 0, 0}, {0, 64, 0, 0, 1, 64, 0, 0}, {6, 100, 64, 0, 0, 0, 0, 0}, {0, 0, 127, 127, 0, 0, 0, 0}};
static void su_kit_new(uint8_t *b) {
   static const int8_t row[6][2][3] = {{{0, 1, 63}}, {{0, 1, -63}}, {{3, 1, -63}}, {{3, 0, 63}}, {{2, 5, 0}}, {{1, 0, 0}}};
   memset(b, 0, MX_KIT_SIZE);
   b[XK_NAME] = 0xff;
   for (int t = 0; t < SU_TRACKS; ++t) {
      b[XK_LEVEL + t] = 90;
      memcpy(b + XK_PAGES + XK_PER * t, su_kit_pages, sizeof su_kit_pages);
      b[XK_MACHINE + t] = b[XK_ROUTE + t] = 1;
      b[XK_TRIG_POS + t] = 0xff;
      for (int i = 0; i < 12; ++i) {
         b[XK_ROW_PAGE + 12 * t + i] = (uint8_t)row[i / 2][i % 2][0];
         b[XK_ROW_DEST + 12 * t + i] = (uint8_t)row[i / 2][i % 2][1];
         b[XK_ROW_ADD + 12 * t + i] = (uint8_t)row[i / 2][i % 2][2];
      }
   }
   b[XK_BUS_SEL + 1] = 1;
   b[XK_MIRR] = b[XK_LP_KEY] = b[XK_HP_KEY] = b[XK_PORTA] = b[XK_LEGATO] = b[XK_LEGATO + 1] = b[XK_LEGATO + 2] = 0x3f;
   b[XK_SPLIT_KEY] = 60;
   b[XK_SPLIT_TRACK] = 3;
}
typedef struct { Super *u; uint8_t *b; bool load; } SuKit;
/* Audio only reads slots, and publishes the selected number and controls
 * together. File and project snapshots read without delaying the first
 * step. Only a writer needs exclusive access. Never call the host here. */
static bool su_kit_try(Super *u, unsigned revision) {
   return !(revision & 1) && atomic_compare_exchange_strong(&u->kit_revision, &revision, revision + 1);
}
/* Main thread only. Detach the working image before overwriting a slot. */
static void su_kit_enter(Super *u) {
   while (!su_kit_try(u, atomic_load(&u->kit_revision))) {}
   const unsigned src = atomic_exchange(&u->kit_source, SU_NO_KIT);
   if (src < SU_KITS) memcpy(u->kit_now, u->kit[src], MX_KIT_SIZE);
}
static void su_kit_leave(Super *u) { atomic_fetch_add(&u->kit_revision, 1); }
/* The slot images and kit_now are written only by this thread. Audio can
 * change which one applies. Retry if the controls changed kits mid-copy. */
static unsigned su_kit_snapshot(const Super *u, uint8_t *image) {
   unsigned revision;
   do revision = atomic_load(&u->kit_revision); while (revision & 1);
   const unsigned src = atomic_load(&u->kit_source);
   memcpy(image, src < SU_KITS ? u->kit[src] : u->kit_now, MX_KIT_SIZE);
   return revision;
}
static void su_kit_lists(Plugin *s, int slot, const uint8_t *page) {
   for (int l = 0; l < 3; ++l)
      for (int k = 0; k < 5; ++k)
         atomic_store_explicit(&s->knobs[slot].kit_list[l][k], page[8*l+k], memory_order_relaxed);
}
/* A parameter (a track's, or with t < 0 one of SUPER's own) against what the image says for it, v. Loading, the parameter
 * takes v. Saving, true when the parameter says otherwise, and *now what it says: the caller writes that. */
static bool kit_par(SuKit *k, int t, int id, int v, int *now) {
   const double x = clamp(v, 0, t < 0 ? su_hi(id) : hi_of(id));
   if (k->load) {
      if (t < 0) atomic_store_explicit(&k->u->controls[su_slot(k->u)].value[id], to_bits(x), memory_order_relaxed); else set_value(k->u->track[t], id, x);
      return false;
   }
   *now = (int)lrint(t < 0 ? su_value(k->u, id) : value(k->u->track[t], id));
   return *now != (int)x;
}
static void kit_bit(SuKit *k, int t, int id, int at, int bit) {
   int x;
   if (kit_par(k, t, id, k->b[at] >> bit & 1, &x)) k->b[at] = (uint8_t)((k->b[at] & ~(1 << bit)) | (x ? 1 << bit : 0));
}
static void kit_byte(SuKit *k, int t, int id, int at) {
   int x;
   if (kit_par(k, t, id, k->b[at], &x)) k->b[at] = (uint8_t)x;
}
static void kit_row(SuKit *k, int t, int id, int at) {   /* a KIT ASSIGN row: PAGE, DEST, ADD (the parameter is ADD + 64) */
   int x;
   kit_byte(k, t, id, XK_ROW_PAGE + at);
   kit_byte(k, t, id + 1, XK_ROW_DEST + at);
   if (kit_par(k, t, id + 2, (int8_t)k->b[XK_ROW_ADD + at] + 64, &x)) k->b[XK_ROW_ADD + at] = (uint8_t)(x - 64);
}
static void su_kit_walk(Super *u, uint8_t *b, bool load) {
   static const uint8_t input[7] = {MK_AUX_IN, MK_AUX_IN | MK_ADC_L, MK_AUX_IN | MK_ADC_R, MK_AUX_IN | MK_ADC_L | MK_ADC_R, MK_BUS_IN, MK_BUS_IN, MK_BUS_IN};
   SuKit k = {u, b, load};
   int x;
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      int m = -1;
      for (int i = 0; i < MT_MACHINES; ++i) if (mk_unit_machine[i] == b[XK_MACHINE + t]) m = i;
      const bool none = m < 0;   /* a machine not built here: the track empty */
      if (load) {
         atomic_store_explicit(&u->controls[su_slot(u)].value[SU_PER * t + SU_MACHINE], to_bits(none ? MT_SIN : m), memory_order_relaxed);
         atomic_store(&s->knobs[su_slot(u)].machine, none ? MT_SIN : m);
         su_select_machine(s, none ? MT_SIN : m);
         atomic_store(&s->assigned, false);
         su_kit_lists(s, su_slot(u), b + XK_PAGES + XK_PER*t + P_LFO);
         for (int id = 0; none && id < P_AMP; ++id) set_value(s, id, def_of(MT_SIN, id));
      } else if (s->machine != (none ? MT_SIN : m)) b[XK_MACHINE + t] = mk_unit_machine[m = s->machine];
      const bool kept = none && m < 0 && (load || value(s, P_LEVEL) == 0);   /* empty and left so: its machine's page and level stay the kit's */
      if (none && m < 0 && !kept) b[XK_MACHINE + t] = mk_unit_machine[MT_SIN];   /* put to use: it is the GND SIN that plays */
      for (int id = kept ? P_AMP : 0; id < P_LEVEL; ++id) {
         const int at = XK_PAGES + XK_PER * t + id, n = id >= P_LFO ? lfo_size[(id - P_LFO) % 8] : 0;   /* an LFO's lists: the kit has the raw value */
         if (kit_par(&k, t, id, n ? b[at] * n >> 7 : b[at], &x)) b[at] = (uint8_t)(n ? lfo_raw((id - P_LFO) % 8, x) : x);
      }
      if (kept && load) set_value(s, P_LEVEL, 0); else if (!kept) kit_byte(&k, t, P_LEVEL, XK_LEVEL + t);
      kit_bit(&k, t, P_LPKEY, XK_LP_KEY, t);
      kit_bit(&k, t, P_HPKEY, XK_HP_KEY, t);
      for (int src = 0; src < MT_SOURCES; ++src)
         for (int slot = 0; slot < 2; ++slot)
            if (src < 4) kit_row(&k, -1, SU_JOY + SU_JOY_PER * t + 6 * src + 3 * slot, 12 * t + 2 * src + slot);
            else kit_row(&k, t, P_ASSIGN + 6 * (src - 4) + 3 * slot, 12 * t + 2 * src + slot);
      if (load) set_value(s, P_BEND, su_value(u, SU_JOY + SU_JOY_PER * t + 1));   /* the same by another name */
      for (int i = 0; i < 2; ++i) kit_bit(&k, -1, SU_JOY + SU_JOY_PER * t + SU_JOY_MIRR + i, XK_MIRR + i, t);
      for (int i = 0; i < 3; ++i) kit_bit(&k, -1, SU_PER * t + SU_OUT_AB + i, XK_ROUTE + t, i);
      /* what an FX track reads: the routing byte's flags, and for a bus the two bits that name it */
      const int r = b[XK_ROUTE + t], sel = (b[XK_BUS_SEL] << 8 | b[XK_BUS_SEL + 1]) >> 2 * t & 3;
      const int in = r & MK_BUS_IN ? (sel ? 3 + sel : 0) : r & MK_AUX_IN ? (r >> 6 & 3) : 0;
      if (kit_par(&k, -1, SU_PER * t + SU_INPUT, in, &x)) {
         const int word = ((b[XK_BUS_SEL] << 8 | b[XK_BUS_SEL + 1]) & ~(3 << 2 * t)) | (x > 3 ? x - 3 : 0) << 2 * t;
         b[XK_ROUTE + t] = (uint8_t)((r & 7) | input[x]);
         b[XK_BUS_SEL] = (uint8_t)(word >> 8);
         b[XK_BUS_SEL + 1] = (uint8_t)word;
      }
      kit_bit(&k, -1, SU_PORTA + t, XK_PORTA, t);
      for (int i = 0; i < 3; ++i) kit_bit(&k, -1, SU_LEGATO + SU_TRACKS * i + t, XK_LEGATO + i, t);
      if (kit_par(&k, -1, SU_TRIG_POS + t, b[XK_TRIG_POS + t] < SU_TRACKS ? b[XK_TRIG_POS + t] + 1 : 0, &x)) b[XK_TRIG_POS + t] = (uint8_t)(x - 1);   /* 0xff: none; a MIDI track: none here */
   }
   if (kit_par(&k, -1, SU_MULTI_MODE, b[XK_MODE] == 1, &x)) b[XK_MODE] = (uint8_t)x;   /* SEQ START and SEQ TRNSP are not built: ALL TRK */
   kit_byte(&k, -1, SU_SPLIT_KEY, XK_SPLIT_KEY);
   kit_byte(&k, -1, SU_SPLIT_TRACK, XK_SPLIT_TRACK);
   if (load) {
      for (int i = 0; i < 4; ++i) kit_byte(&k, -1, SU_MENV + i, XK_PAGES + 64 + i);
      su_env_load(u, su_slot(u), b);
   } else su_env_save(u, su_slot(u), b);
}
/* Main thread with the working copy held. Resolve the current slot and
 * its values together, even if a pattern changes during file export. */
static void su_kit_prepare(Super *u, uint8_t *image) {
   unsigned revision;
   do {
      revision = su_kit_snapshot(u, image);
      su_kit_walk(u, image, false);
   } while (!su_kit_try(u, revision));
}
static void su_kit_store(Super *u, int n, const uint8_t *image) {
   memcpy(u->kit_now, image, MX_KIT_SIZE);
   atomic_store(&u->kit_source, SU_NO_KIT);
   for (int t = 0; t < SU_TRACKS; ++t)
      su_kit_lists(u->track[t], su_slot(u), image + XK_PAGES + XK_PER*t + P_LFO);
   memcpy(u->kit[n], image, MX_KIT_SIZE);
   u->kit_has[n] = 1;
   u->kit_at = (uint8_t)n;
}
static void su_kit_save(Super *u, int n) {
   uint8_t image[MX_KIT_SIZE];
   su_kit_prepare(u, image);
   su_kit_store(u, n, image);
   su_kit_leave(u);
}
/* Only bounded copies and parameter writes. Both direct selection and
 * automatic pattern changes use the same decoder. */
static void su_kit_take(Super *u, int n) {
   uint8_t image[MX_KIT_SIZE];
   memcpy(image, u->kit[n], sizeof image);
   atomic_store(&u->kit_source, (uint8_t)n);
   su_kit_walk(u, image, true);
   for (int t = 0; t < SU_TRACKS; ++t)
      for (int id = 0; id <= P_LEVEL; ++id) u->kit_base[t][id] = (uint8_t)value(u->track[t], id);
   u->kit_at = (uint8_t)n;
   atomic_store(&u->joy_fresh, true);
   atomic_store(&u->kit_loaded, true);
}
/* Manual load on the main thread. The voices read the change on audio. */
static bool su_kit_load(Super *u, int n) {
   if (!u->kit_has[n]) return false;
   su_kit_enter(u);
   su_kit_take(u, n);
   atomic_store(&u->pat_played, atomic_load(&u->track[0]->ui.cur));
   su_kit_leave(u);
   su_refresh_editor(u);
   return true;
}
/* The kit memory or the kit being played changed with no parameter event: an undo step where the host has undo (Bitwig
 * rebuilds a crashed plug-in from those), else the state is dirty. */
static void su_state_changed(Super *u, const char *what) {
#ifndef MT_CHECK   /* the lab's build has no host to tell */
   const Plugin *s = u->track[0];
   const clap_host_undo_t *h = host_undo(s);
   if (h) h->change_made(u->host, what, NULL, 0, false); else mark_dirty(s);
#else
   (void)u; (void)what;
#endif
}
/* ---- a pattern: the unit's 0x1978 bytes and the six tracks' pattern k ---------------------------------------------
 * Taken: each track's trigs (AMP, FILT, LFO, NOTE OFF, trigless), pitches, chord notes (where the chord mask has the
 * step), parameter locks of the seven pages (an LFO's lists as entries), its swing and slide tracks and its
 * arpeggiator with the rhythm track; the pattern's length and speed for all six, TRANSPOSE's settings, the swing
 * amount, and its kit. The MIDI tracks' part has no place here: it stays in the image kept (pat_raw). */
static const int su_mask_at[UI_MASKS] = {XP_AMP, XP_FILT, XP_LFO, XP_OFF, XP_NONE};
static int su_lock_of(int id, int byte) {   /* a lock's value of a slot's byte: -1 none */
   const int n = id >= P_LFO ? lfo_size[(id - P_LFO) % 8] : 0;
   return byte > 127 ? -1 : n ? byte * n >> 7 : byte;
}
/* The image has up to 62 shared lock slots, including the MIDI
 * tracks. The audio thread sees a separate copy of the list positions
 * so the editor can replace or free an image during playback. */
enum { SU_LISTS = 3 * 5, SU_LIST_ROWS = SU_TRACKS * SU_LISTS };
static void su_list_slots(const uint8_t *b, const uint8_t *row[SU_LIST_ROWS]) {
   int slot = 0;
   for (int t = 0; t < SU_TRACKS; ++t)
      for (int id = 0; id < 64; ++id) {
         const int has = b && (b[XP_SLOTS + 8*t + id/8] >> (id%8) & 1);
         if (id >= P_LFO && id < P_LEVEL && lfo_size[(id-P_LFO)%8]) {
            const int j = t*SU_LISTS + 5*((id-P_LFO)/8) + (id-P_LFO)%8;
            row[j] = has && slot < XP_LOCK_SLOTS ? b + XP_LOCKS + UI_STEPS*slot : NULL;
         }
         slot += has;
      }
}
/* A SysEx writer can reserve a slot filled entirely with FF. The OS
 * still takes the occupied-page branch for a slide crossing into this
 * pattern. Remember only these reservations, never a normal erased lock.
 * The original image owns them, so they need no new saved state. */
static void su_empty_slots(Super *u, int k, const uint8_t *b) {
   bool midi = false;
   if (b) for (int t = 0; t < SU_TRACKS; ++t)
      midi |= (mx_mask(b + 0xc0 + 8*t) | mx_mask(b + 0xf0 + 8*t) | mx_mask(b + 0x180 + 8*t)) != 0;
   atomic_store(&u->pat_midi[k], midi);
   int slot = 0;
   for (int t = 0; t < SU_TRACKS; ++t) {
      uint64_t empty = 0;
      for (int id = 0; b && id < 64 && slot < XP_LOCK_SLOTS; ++id) {
         if (!(b[XP_SLOTS + 8*t + id/8] >> (id%8) & 1)) continue;
         const uint8_t *row = b + XP_LOCKS + UI_STEPS*slot++;
         if (id >= UI_LOCKS) continue;
         int st = 0;
         while (st < UI_STEPS && row[st] == 0xff) ++st;
         if (st == UI_STEPS) empty |= UINT64_C(1) << id;
      }
      atomic_store_explicit(&u->track[t]->ui.pat[k].empty_slots, empty, memory_order_relaxed);
   }
}
static uint8_t su_position(const uint8_t *row, int step) {
   return row && row[step] <= 127 ? row[step] : 0;
}
static void su_list_bytes(Super *u, int k) {
   const uint8_t *slot[SU_LIST_ROWS];
   su_list_slots(u->pat_raw[k], slot);
   for (int j = 0; j < SU_LIST_ROWS; ++j) {
      _Atomic uint8_t *row = u->track[j/SU_LISTS]->list_byte[k][j%SU_LISTS/5][j%5];
      for (int st = 0; st < UI_STEPS; ++st)
         atomic_store_explicit(row+st, su_position(slot[j], st), memory_order_relaxed);
   }
}
/* The unit stops looking for a chord as soon as the list passes its
 * (step, track). Older dumps can also have entries without a mask bit,
 * bits without notes, and more notes than the panel lets you enter. */
static int su_image_chord(const uint8_t *b, int t, int step, uint8_t *notes) {
   if (!b || !(mx_mask(b + XP_CHORD + 8*t) >> step & 1)) return 0;
   int n = 0;
   for (int i = 0; i < b[XP_CHORDS] && i < XP_CHORD_MAX; ++i) {
      const int e = b[XP_CHORD_LIST + 2*i] << 8 | b[XP_CHORD_LIST + 2*i+1];
      const int st = e & 63, track = e >> 6 & 7;
      if (st > step || (st == step && track > t)) break;
      if (st == step && track == t && n < UI_CHORD_MAX) notes[n++] = (uint8_t)(e >> 9);
   }
   return n;
}
/* Leave the complete original chord encoding alone for unrelated edits.
 * After a chord edit, write the playable notes in the OS's search order. */
static void su_give_chords(const Super *u, int k, uint8_t *b, MtPatternReport *report) {
   uint8_t list[2*XP_CHORD_MAX], notes[UI_CHORD_MAX], old[UI_CHORD_MAX];
   uint64_t mask[SU_TRACKS] = {0};
   bool changed = false;
   int count = 0;
   for (int st = 0; st < UI_STEPS; ++st)
      for (int t = 0; t < SU_TRACKS; ++t) {
         const int n = mt_ui_chord(&u->track[t]->ui.pat[k], st, notes);
         if (!changed) changed = n != su_image_chord(b, t, st, old) || memcmp(notes, old, (size_t)n);
         for (int i = 0; i < n; ++i) {
            const int e = st | t << 6 | notes[i] << 9;
            if (report) {
               const int at = report->notes++ - XP_CHORD_MAX;
               if (!at) report->omitted = malloc(UI_STEPS * SU_TRACKS * UI_CHORD_MAX * sizeof *report->omitted);
               if (at >= 0 && report->omitted) report->omitted[at] = (uint16_t)e;
            }
            if (count == XP_CHORD_MAX) continue;
            mask[t] |= 1ull << st;
            list[2*count] = (uint8_t)(e >> 8);
            list[2*count++ + 1] = (uint8_t)e;
         }
      }
   if (!changed) return;
   for (int t = 0; t < SU_TRACKS; ++t) mx_put_mask(b + XP_CHORD + 8*t, mask[t]);
   b[XP_CHORDS] = (uint8_t)count;
   memcpy(b + XP_CHORD_LIST, list, (size_t)count * 2);
}
static void su_pat_take(Super *u, int k, const uint8_t *b) {
   su_empty_slots(u, k, b);
   const int length = b[XP_LENGTH] < 2 ? 2 : b[XP_LENGTH] > UI_STEPS ? UI_STEPS : b[XP_LENGTH];
   int slot = 0;
   for (int t = 0; t < SU_TRACKS; ++t) {
      MtPattern *q = &u->track[t]->ui.pat[k];
      for (int m = 0; m < UI_MASKS; ++m) atomic_store_explicit(&q->mask[m], mx_mask(b + su_mask_at[m] + 8 * t), memory_order_relaxed);
      atomic_store_explicit(&q->length, (int8_t)length, memory_order_relaxed);
      atomic_store_explicit(&q->speed, (int8_t)(b[XP_SPEED] & 3), memory_order_relaxed);
      for (int i = 0; i < UI_STEPS; ++i) {
         atomic_store_explicit(&q->pitch[i], b[XP_PITCH + 64 * t + i] < 128 ? b[XP_PITCH + 64 * t + i] : UI_NO_PITCH, memory_order_relaxed);
         uint8_t notes[UI_CHORD_MAX];
         const int n = su_image_chord(b, t, i, notes);
         mt_ui_set_chord(q, i, notes, n);
      }
      for (int id = 0; id < 64; ++id) {   /* eight pages: the eighth is the MIDI track's, and still takes its slots */
         const bool has = b[XP_SLOTS + 8 * t + id / 8] >> id % 8 & 1;
         for (int i = 0; i < UI_STEPS && id < UI_LOCKS; ++i)
            atomic_store_explicit(&q->lock[i][id], (int8_t)(has && slot < XP_LOCK_SLOTS ? su_lock_of(id, b[XP_LOCKS + 64 * slot + i]) : -1), memory_order_relaxed);
         slot += has;
      }
      atomic_store_explicit(&u->swing[k][t], mx_mask(b + XP_SWING + 8 * t), memory_order_relaxed);
      atomic_store_explicit(&u->slide[k][t], mx_mask(b + XP_SLIDE + 8 * t), memory_order_relaxed);
      for (int i = 16; i < 64; ++i) atomic_store(&u->rhythm[k][t][i],64);
      for (int i = 0; i < 16; ++i) atomic_store_explicit(&u->rhythm[k][t][i], (int8_t)(b[XP_ARP_STEPS + 16 * t + i] > 127 ? -1 : b[XP_ARP_STEPS + 16 * t + i]), memory_order_relaxed);
      int8_t *a = (int8_t[SU_ARP_PER]){0}, play = (int8_t)(b[XP_ARP_PLAY + t] & 7);
      a[A_MODE] = (int8_t)(b[XP_ARP_MODE + t] & 3);
      a[A_SPD] = (int8_t)(b[XP_ARP_SPEED + t] > 95 ? 95 : b[XP_ARP_SPEED + t]);
      a[A_PLAY] = (int8_t)(play > 4 ? 4 : play);
      a[A_OJMP] = (int8_t)(b[XP_ARP_PLAY + t] >> 3 & 15);
      a[A_RNGE] = (int8_t)(b[XP_ARP_RANGE + t] > 8 ? 8 : b[XP_ARP_RANGE + t]);
      a[A_LEN] = (int8_t)(b[XP_ARP_LENGTH + t] < 1 ? 0 : b[XP_ARP_LENGTH + t] > 16 ? 15 : b[XP_ARP_LENGTH + t] - 1);
      for (int i = 0; i < 3; ++i) a[A_TRIG + i] = (int8_t)(b[XP_ARP_TRIGS + t] >> i & 1);
      for (int i = 0; i < SU_ARP_PER; ++i) atomic_store_explicit(&u->controls[su_slot(u)].scene[k][SU_SCENE_V10 + SU_ARP_PER * t + i], a[i], memory_order_relaxed);
      const int tr = (int8_t)b[XP_TR_TRACK + t];
      atomic_store_explicit(&u->controls[su_slot(u)].scene[k][1 + t], (int8_t)(tr < -64 ? -64 : tr > 63 ? 63 : tr), memory_order_relaxed);
      atomic_store_explicit(&u->controls[su_slot(u)].scene[k][1 + SU_TRACKS + t], (int8_t)(b[XP_TR_SCALE + t] & 3), memory_order_relaxed);
      atomic_store_explicit(&u->controls[su_slot(u)].scene[k][1 + 2 * SU_TRACKS + t], (int8_t)(b[XP_TR_KEY + t] > 11 ? 11 : b[XP_TR_KEY + t]), memory_order_relaxed);
      if (k == atomic_load_explicit(&u->track[t]->ui.cur, memory_order_relaxed))
         atomic_store_explicit(&u->track[t]->pattern_loaded, true, memory_order_relaxed);   /* the locks sounding are stale */
   }
   const int tr = (int8_t)b[XP_TR], amount = b[XP_AMOUNT + 3];
   atomic_store_explicit(&u->controls[su_slot(u)].scene[k][0], (int8_t)(tr < -64 ? -64 : tr > 63 ? 63 : tr), memory_order_relaxed);
   atomic_store_explicit(&u->controls[su_slot(u)].scene[k][SU_SCENE_V10 - 1], (int8_t)(b[XP_AMOUNT] || b[XP_AMOUNT + 1] || b[XP_AMOUNT + 2] || amount > 30 ? 30 : amount), memory_order_relaxed);
   atomic_store_explicit(&u->pat_kit[k], b[XP_KIT] < SU_KITS ? b[XP_KIT] : SU_NO_KIT, memory_order_relaxed);
   atomic_store(&u->scale_fresh, true);   /* the tracks' lengths are the ones to keep; the parameters show the pattern's settings */
   /* Receiving a different slot leaves the running arpeggiators and any queued change alone. */
   if (k == atomic_load_explicit(&u->track[0]->ui.cur, memory_order_relaxed)) atomic_store(&u->scene_fresh, true);
}
/* Every hardware pattern names a kit. Use the playing kit for an unlinked pattern, including in a bulk file. */
static int su_pat_kit(const Super *u, int k) {
   const int kit = atomic_load_explicit(&u->pat_kit[k], memory_order_relaxed);
   return kit < SU_KITS ? kit : u->kit_at;
}
/* The reverse, into an image that holds what the pattern was received as, or a cleared pattern. A lock's byte stays as
 * it was while it still says the lock's value (an LFO's list keeps the raw value the unit had); the MIDI tracks' locks
 * keep their slots. The unit has 62 slots for all six tracks: of more locked parameters the last are left out. The
 * length and speed are track 1's. */
static void su_fill_pattern(const Super *u, int k, uint8_t *b, MtPatternReport *report) {
   static uint8_t was[XP_LOCK_SLOTS * 64];   /* main thread only */
   static int8_t at[SU_TRACKS * 64];        /* each parameter's old slot, -1 none */
   int slot = 0;
   memcpy(was, b + XP_LOCKS, sizeof was);
   for (int i = 0; i < SU_TRACKS * 64; ++i) {
      const bool has = b[XP_SLOTS + i / 8] >> i % 8 & 1;
      at[i] = (int8_t)(has && slot < XP_LOCK_SLOTS ? slot : -1);
      slot += has;
   }
   memset(b + XP_SLOTS, 0, SU_TRACKS * 8);
   const bool had_slots = slot != 0;
   if (had_slots) memset(b + XP_LOCKS, 0xff, sizeof was);
   slot = 0;
   for (int t = 0; t < SU_TRACKS; ++t) {
      const MtPattern *q = &u->track[t]->ui.pat[k];
      for (int m = 0; m < UI_MASKS; ++m) mx_put_mask(b + su_mask_at[m] + 8 * t, atomic_load_explicit(&q->mask[m], memory_order_relaxed));
      for (int i = 0; i < UI_STEPS; ++i) {
         b[XP_PITCH + 64 * t + i] = atomic_load_explicit(&q->pitch[i], memory_order_relaxed);
      }
      mx_put_mask(b + XP_SWING + 8 * t, atomic_load_explicit(&u->swing[k][t], memory_order_relaxed));
      mx_put_mask(b + XP_SLIDE + 8 * t, atomic_load_explicit(&u->slide[k][t], memory_order_relaxed));
      const uint64_t empty = atomic_load_explicit(&q->empty_slots, memory_order_relaxed);
      for (int id = 0; id < 64; ++id) {
         const int old = at[64 * t + id];
         bool written = false;
         for (int i = 0; i < UI_STEPS && id < UI_LOCKS; ++i) written |= atomic_load_explicit(&q->lock[i][id], memory_order_relaxed) >= 0;
         const bool has = written || (old >= 0 && (id >= UI_LOCKS || (empty >> id & 1)));
         if (!has) continue;
         if (report) ++report->locks;
         if (slot >= XP_LOCK_SLOTS) {
            if (report) {
               report->dropped[t] |= UINT64_C(1) << id;
               if (!written) {
                  bool empty_row = true;
                  if (id >= UI_LOCKS && old >= 0)
                     for (int i = 0; i < UI_STEPS; ++i) if (was[64*old+i] != 0xff) { empty_row = false; break; }
                  if (empty_row) report->reserved[t] |= UINT64_C(1) << id;
               }
            }
            continue;
         }
         b[XP_SLOTS + 8 * t + id / 8] |= (uint8_t)(1 << id % 8);
         for (int i = 0; i < UI_STEPS; ++i) {
            const int v = id < UI_LOCKS ? atomic_load_explicit(&q->lock[i][id], memory_order_relaxed) : -1, n = id >= P_LFO && id < UI_LOCKS ? lfo_size[(id - P_LFO) % 8] : 0;
            uint8_t *byte = b + XP_LOCKS + 64 * slot + i;
            if (n && v >= 0) *byte = (uint8_t)lock_byte(u->track[t], k, i, id, v);
            else if (old >= 0 && (id >= UI_LOCKS || su_lock_of(id, was[64 * old + i]) == v)) *byte = was[64 * old + i];
            else *byte = (uint8_t)(v < 0 ? 0xff : v);
         }
         ++slot;
      }
      const _Atomic int8_t *a = u->controls[su_slot(u)].scene[k] + SU_SCENE_V10 + SU_ARP_PER * t;
      if (report) {
         report->length[t] = pat_length(q);
         report->speed[t] = pat_speed(q);
         for (int i = 16; i < 64; ++i) if (atomic_load(&u->rhythm[k][t][i]) != 64) report->rhythm |= 1u << t;
      }
      b[XP_ARP_MODE + t] = (uint8_t)atomic_load_explicit(&a[A_MODE], memory_order_relaxed);
      b[XP_ARP_SPEED + t] = (uint8_t)atomic_load_explicit(&a[A_SPD], memory_order_relaxed);
      b[XP_ARP_PLAY + t] = (uint8_t)(atomic_load_explicit(&a[A_PLAY], memory_order_relaxed) | atomic_load_explicit(&a[A_OJMP], memory_order_relaxed) << 3);
      b[XP_ARP_RANGE + t] = (uint8_t)atomic_load_explicit(&a[A_RNGE], memory_order_relaxed);
      b[XP_ARP_LENGTH + t] = (uint8_t)(atomic_load_explicit(&a[A_LEN], memory_order_relaxed) + 1);
      b[XP_ARP_TRIGS + t] = (uint8_t)(atomic_load_explicit(&a[A_TRIG], memory_order_relaxed) | atomic_load_explicit(&a[A_TRIG + 1], memory_order_relaxed) << 1 | atomic_load_explicit(&a[A_TRIG + 2], memory_order_relaxed) << 2);
      for (int i = 0; i < 16; ++i) b[XP_ARP_STEPS + 16 * t + i] = (uint8_t)atomic_load_explicit(&u->rhythm[k][t][i], memory_order_relaxed);
      b[XP_TR_TRACK + t] = (uint8_t)atomic_load_explicit(&u->controls[su_slot(u)].scene[k][1 + t], memory_order_relaxed);
      b[XP_TR_SCALE + t] = (uint8_t)atomic_load_explicit(&u->controls[su_slot(u)].scene[k][1 + SU_TRACKS + t], memory_order_relaxed);
      b[XP_TR_KEY + t] = (uint8_t)atomic_load_explicit(&u->controls[su_slot(u)].scene[k][1 + 2 * SU_TRACKS + t], memory_order_relaxed);
   }
   su_give_chords(u, k, b, report);
   b[XP_LENGTH] = (uint8_t)(report ? report->length[0] : pat_length(&u->track[0]->ui.pat[k]));
   b[XP_SPEED] = (uint8_t)(report ? report->speed[0] : pat_speed(&u->track[0]->ui.pat[k]));
   if (b[XP_SPEED] > 3) b[XP_SPEED] = 0;
   b[XP_TR] = (uint8_t)atomic_load_explicit(&u->controls[su_slot(u)].scene[k][0], memory_order_relaxed);
   memset(b + XP_AMOUNT, 0, 3);
   b[XP_AMOUNT + 3] = (uint8_t)atomic_load_explicit(&u->controls[su_slot(u)].scene[k][SU_SCENE_V10 - 1], memory_order_relaxed);
   /* Some factory dumps have residual bytes even though there are no
    * slot bits at all. Preserve them until a lock is actually written. */
   if (slot || had_slots) {
      b[XP_LOCKS - 1] = (uint8_t)slot;
      if (!had_slots) memset(b + XP_LOCKS + 64*slot, 0xff, sizeof was - (size_t)64*slot);
   }
   b[XP_KIT] = (uint8_t)(report ? report->kit : su_pat_kit(u, k));
}
static void su_pat_give(const Super *u, int k, uint8_t *b) { su_fill_pattern(u, k, b, NULL); }
/* Pattern k as its image: what it was received as, or a cleared pattern, with the pattern as it is now. */
static void su_pat_image(const Super *u, int k, uint8_t *b) {
   if (u->pat_raw[k]) memcpy(b, u->pat_raw[k], MX_PATTERN_SIZE); else mx_pattern_clear(b);
   su_pat_give(u, k, b);
}
/* MIDI replies and files use the same dumps. Scratch space belongs to the main thread. */
static int su_dump_pattern(const Super *u, int k, uint8_t *out) {
   static uint8_t mem[MX_PATTERN_SIZE], runs[2 * MX_PATTERN_SIZE];
   su_pat_image(u, k, mem);
   return mx_dump(MX_PATTERN, MX_PATTERN_VERSION, k, mem, MX_PATTERN_SIZE, out, runs);
}
static int su_dump_kit(const Super *u, int k, uint8_t *out) {
   static uint8_t empty[MX_KIT_SIZE], runs[2 * MX_KIT_SIZE];
   if (!u->kit_has[k]) su_kit_new(empty);
   return mx_dump(MX_KIT, MX_KIT_VERSION, k, u->kit_has[k] ? u->kit[k] : empty, MX_KIT_SIZE, out, runs);
}

/* A DigiPRO waveform's dump (the receiver 0x245366, the sender 0x246a94), as Mono Extra's: the head, 0x5d, version 1,
 * revision 1, the place 0-63, a name of four, 2044 words of three bytes packed seven to eight (a byte of high bits, the
 * first's the highest, then the seven low parts), a checksum of the name and the packed bytes over fourteen bits, the length
 * 0x1b69, 0xf7. The words are what the DSPs get: the wave's 1024 samples and its nine band-limited copies, which the sender
 * made: the plug-in computes none, as the unit. */
enum { MX_WAVE = 0x5d, MX_WAVE_ASK = 0x5e, MX_WAVE_BYTES = 2044 * 3, MX_WAVE_PACKED = MX_WAVE_BYTES / 7 * 8, MX_WAVE_MESSAGE = 14 + MX_WAVE_PACKED + 5 };
_Static_assert((int)MX_WAVE_MESSAGE <= SU_SYSEX_OUT, "a waveform's dump goes through the SysEx queues");
_Static_assert((int)MX_WAVE_MESSAGE == MT_WAVE_DUMP, "the editor has room for a waveform");
static bool su_wave_ok(const uint8_t *msg, int n) {
   unsigned sum = 0;
   if (n != MX_WAVE_MESSAGE || msg[7] != 1 || msg[8] != 1 || msg[9] >= 64) return false;
   for (int i = 10; i < 14 + MX_WAVE_PACKED; ++i) sum += msg[i];
   const uint8_t *end = msg + 14 + MX_WAVE_PACKED;
   return (sum & 0x3fff) == (unsigned)(end[0] << 7 | end[1]) && (end[2] << 7 | end[3]) == 0x1b69;
}
static bool su_wave_reserve(Super *u, int k) {
   if (!u->wave_mem[k]) u->wave_mem[k] = calloc(2, SU_WAVE_SIZE);
   return u->wave_mem[k] != NULL;
}
static void su_wave_enter(Super *u) {
   while (atomic_exchange_explicit(&u->wave_busy, true, memory_order_acquire)) {}
}
static void su_wave_leave(Super *u) {
   atomic_store_explicit(&u->wave_pending, true, memory_order_release);
   atomic_store_explicit(&u->wave_busy, false, memory_order_release);
}
/* Audio tries once. While the editor is writing, keep the previous bank
 * for the whole buffer. No allocation, waiting or waveform copies here. */
static void su_wave_sync(Super *u) {
   if (!atomic_load_explicit(&u->wave_pending, memory_order_acquire)) return;
   if (atomic_exchange_explicit(&u->wave_busy, true, memory_order_acquire)) return;
   memcpy(u->play_wave, u->wave, sizeof u->wave);
   atomic_store_explicit(&u->wave_pending, false, memory_order_relaxed);
   atomic_store_explicit(&u->wave_busy, false, memory_order_release);
}
/* Between enter and leave. Only the audio view pins an image. An erased
 * slot keeps both buffers until destruction. The last four words stay zero. */
static void su_wave_write(Super *u, int k, const char *name, const uint8_t *words) {
   uint8_t *dst = u->wave_mem[k];
   if (dst == u->play_wave[k]) dst += SU_WAVE_SIZE;
   memcpy(dst, words, MX_WAVE_BYTES);
   memcpy(u->wave_name[k], name, 4);
   u->wave[k] = dst;
}
static bool su_wave_put(Super *u, int k, const char *name, const uint8_t *words) {
   if (!su_wave_reserve(u, k)) return false;
   su_wave_enter(u);
   su_wave_write(u, k, name, words);
   su_wave_leave(u);
   return true;
}
static void su_wave_unpack(const uint8_t *msg, uint8_t *w) {
   for (const uint8_t *r = msg + 14; r < msg + 14 + MX_WAVE_PACKED; r += 8)
      for (int j = 0; j < 7; ++j) *w++ = (uint8_t)(r[1 + j] | (r[0] << (1 + j) & 0x80));
}
static bool su_wave_take(Super *u, const uint8_t *msg, int n) {
   uint8_t words[MX_WAVE_BYTES];
   if (!su_wave_ok(msg, n)) return false;
   su_wave_unpack(msg, words);
   if (!su_wave_put(u, msg[9], (const char *)msg + 10, words)) return false;
   su_refresh_editor(u);   /* the knobs that name the place read its name now */
   return true;
}
static int su_wave_dump(const Super *u, int k, uint8_t *out) {
   static const uint8_t head[7] = {0xf0, 0x00, 0x20, 0x3c, 0x03, 0x00, MX_WAVE};
   unsigned sum = 0;
   uint8_t *w = out + 14;
   memcpy(out, head, 7);
   out[7] = out[8] = 1;
   out[9] = (uint8_t)k;
   for (int i = 0; i < 4; ++i) out[10 + i] = (uint8_t)u->wave_name[k][i] & 0x7f;
   for (const uint8_t *r = u->wave[k]; r < u->wave[k] + MX_WAVE_BYTES; r += 7, w += 8) {
      w[0] = 0;
      for (int j = 0; j < 7; ++j) { w[0] |= (uint8_t)((r[j] >> 7) << (6 - j)); w[1 + j] = r[j] & 0x7f; }
   }
   for (int i = 10; i < 14 + MX_WAVE_PACKED; ++i) sum += out[i];
   w[0] = (uint8_t)(sum >> 7 & 0x7f); w[1] = (uint8_t)(sum & 0x7f);
   w[2] = 0x1b69 >> 7; w[3] = 0x1b69 & 0x7f;
   w[4] = 0xf7;
   return MX_WAVE_MESSAGE;
}

#include "mono_digipro.h"

/* MIDI messages reach this receiver on the main thread. A kit dump updates its slot.
 * Files are reviewed separately. Both convert older patterns in the stored image
 * so MIDI tracks and the six playing tracks use the same version. */
static bool su_sysex(Super *u, const uint8_t *msg, int n) {
   int version, number;
   switch (mx_id(msg, n)) {
   case MX_PATTERN: {   /* into the six tracks' pattern of that number; the one playing brings its kit, as on the unit (0x24982e) */
      static uint8_t in[MX_PATTERN_SIZE];
      const int size = mx_open(msg, n, &version, &number, in, MX_PATTERN_SIZE);
      if (size < 0 || version < 2 || version > MX_PATTERN_VERSION || number >= UI_PATTERNS) return false;
      if (!u->pat_raw[number]) {
         uint8_t *base = malloc(MX_PATTERN_SIZE);
         if (!base) return false;
         su_pat_image(u, number, base);   /* a shorter dump leaves the rest as it is */
         u->pat_raw[number] = base;
      }
      memcpy(u->pat_raw[number], in, (size_t)size);
      if (version < MX_PATTERN_VERSION) mx_pattern_upgrade(u->pat_raw[number], version);
      su_list_bytes(u, number);
      su_pat_take(u, number, u->pat_raw[number]);
      const int kit = atomic_load_explicit(&u->pat_kit[number], memory_order_relaxed);
      if (number == atomic_load_explicit(&u->track[0]->ui.cur, memory_order_relaxed) && kit != SU_NO_KIT && kit != u->kit_at) su_kit_load(u, kit);
#ifndef MT_CHECK
      if (u->gui) mt_gui_loaded(u->track[u->shown]->gui);
#endif
      return true;
   }
   case MX_PATTERN_ASK:
      if (n != 9 || msg[7] >= UI_PATTERNS || atomic_load(&u->sx_out_size)) return false;
      atomic_store(&u->sx_out_size, (uint32_t)su_dump_pattern(u, msg[7], u->sx_out));
      return true;
   case MX_LOAD_PATTERN:   /* the pattern to play, as PATTERN BANK and NUMBER set it */
      if (n != 9 || msg[7] >= UI_PATTERNS) return false;
      su_set(u, SU_PAT_BANK, msg[7] / 16);
      su_set(u, SU_PAT_NUMBER, msg[7] % 16);
      atomic_store(&u->stale, true);
      if (u->host->request_callback) u->host->request_callback(u->host);
      return true;
   case MX_KIT: {
      uint8_t mem[MX_KIT_SIZE];
      const int size = mx_open(msg, n, &version, &number, mem, MX_KIT_SIZE);
      if (size < 0 || version != MX_KIT_VERSION || number >= SU_KITS) return false;
      su_kit_enter(u);
      memcpy(u->kit[number], mem, (size_t)size);   /* a shorter one leaves the rest, as the unit's copy does */
      if (!u->kit_has[number] && size < MX_KIT_SIZE) { su_kit_new(mem); memcpy(u->kit[number] + size, mem + size, (size_t)(MX_KIT_SIZE - size)); }
      u->kit_has[number] = 1;   /* the kit being played stays as it is until it is loaded, as on the unit */
      su_kit_leave(u);
      return true;
   }
   case MX_LOAD_KIT: return n == 9 && msg[7] < SU_KITS && su_kit_load(u, msg[7]);
   case MX_SAVE_KIT:
      if (n != 9 || msg[7] >= SU_KITS) return false;
      su_kit_save(u, msg[7]);
      return true;
   case MX_KIT_ASK:
      if (n != 9 || msg[7] >= SU_KITS || atomic_load(&u->sx_out_size)) return false;   /* one answer at a time */
      atomic_store(&u->sx_out_size, (uint32_t)su_dump_kit(u, msg[7], u->sx_out));
      return true;
   case MX_WAVE: return su_wave_take(u, msg, n);
   case MX_WAVE_ASK:   /* only a user's waveform is sent, as on the unit */
      if (n != 9 || msg[7] >= 64 || !u->wave[msg[7]] || atomic_load(&u->sx_out_size)) return false;
      atomic_store(&u->sx_out_size, (uint32_t)su_wave_dump(u, msg[7], u->sx_out));
      return true;
   default: return false;
   }
}

/* A SysEx message from the host, on the audio thread: kept for the main thread, which has the kit memory. One that does
 * not fit while others wait is dropped. */
static void su_sysex_in(Super *u, const uint8_t *b, uint32_t n) {
   const uint32_t head = atomic_load_explicit(&u->sx_head, memory_order_relaxed), tail = atomic_load_explicit(&u->sx_tail, memory_order_acquire);
   if (!b || n < 8 || n > SU_SYSEX_OUT || n + 4 > SU_SYSEX - (head - tail)) return;
   for (uint32_t i = 0; i < 4; ++i) u->sx_in[(head + i) % SU_SYSEX] = (uint8_t)(n >> (8 * i));
   for (uint32_t i = 0; i < n; ++i) u->sx_in[(head + 4 + i) % SU_SYSEX] = b[i];
   atomic_store_explicit(&u->sx_head, head + 4 + n, memory_order_release);
   if (u->host->request_callback) u->host->request_callback(u->host);
}
static void su_sysex_drain(Super *u) {   /* main thread */
   static uint8_t msg[SU_SYSEX_OUT];
   for (;;) {
      const uint32_t tail = atomic_load_explicit(&u->sx_tail, memory_order_relaxed);
      if (tail == atomic_load_explicit(&u->sx_head, memory_order_acquire)) return;
      uint32_t n = 0;
      for (uint32_t i = 0; i < 4; ++i) n |= (uint32_t)u->sx_in[(tail + i) % SU_SYSEX] << (8 * i);
      for (uint32_t i = 0; i < n; ++i) msg[i] = u->sx_in[(tail + 4 + i) % SU_SYSEX];
      atomic_store_explicit(&u->sx_tail, tail + 4 + n, memory_order_release);
      const int id = mx_id(msg, (int)n);
      if (su_sysex(u, msg, (int)n) && id != MX_KIT_ASK && id != MX_PATTERN_ASK && id != MX_WAVE_ASK) su_state_changed(u, "SysEx");
   }
}

static void su_deliver(Super *u, const M6Msg *m, int n);
/* An ARP mode change can consume the release of a key that sounded
 * directly. Leave the running list alone. At a stop, seek or edit, no
 * note may outlive its last possible owner. SID can own a whole chord
 * after key-up, and POLY keys can still be held after leaving POLY. */
static void su_release_idle(Super *u, int t) {
   MonoSixHost *c = &u->cpu;
   if (u->poly || c->carried[t] || (!c->count[t] && !c->keys[t]) || u->routes.live[t] ||
       u->track[t]->seq_nheld || c->arp[t].sounding || c->arp[t].count) return;
   c->keys[t] = 0;
   M6Msg m[128];
   int n = 0;
   for (int k = 0; k < 128; ++k) if (c->in[t][k]) {
      c->held[t][k] = 0;
      n = m6_put(c, m, n, 0, t, k, 0, M6_SRC_SEQ, k);
   }
   su_deliver(u, m, n);
}
/* What the note handler is set to: the channels (base 1, as the unit's first), MULTI TRIG's mode and split, the track shown. */
static void su_cpu_sync(Super *u) {
   MonoSixHost *c = &u->cpu;
   c->base = 0;
   c->auto_first = 1;
   c->multi_ch = (int)lrint(su_value(u, SU_MULTI_CH)) - 1;
   c->auto_ch = (int)lrint(su_value(u, SU_AUTO)) - 1;
   c->mode = (int)lrint(su_value(u, SU_MULTI_MODE));
   c->split_key = (int)lrint(su_value(u, SU_SPLIT_KEY));
   c->split_track = (int)lrint(su_value(u, SU_SPLIT_TRACK));
   c->shown = (int)lrint(su_value(u, SU_EDIT));
   for (int t = 0; t < SU_TRACKS; ++t) {   /* TRIG POS through the unit's setter, in track order as a kit load does it */
      for (int k = 0; k < 4; ++k) {   /* KIT > TRIG through its setters, PORTAMENTO first */
         const int on = su_value(u, SU_PORTA + SU_TRACKS * k + t) >= 0.5;
         if (on == u->trig_set[k][t]) continue;
         u->trig_set[k][t] = (int8_t)on;
         if (k) m6_legato(c, t, k - 1, on); else m6_portamento(c, t, on);
      }
      const int pos = (int)lrint(su_value(u, SU_TRIG_POS + t)) - 1;
      if (pos != u->pos_set[t]) {
         u->pos_set[t] = (int8_t)pos;
         m6_trig_pos(c, t, pos);
      }
      const bool mute = su_value(u, SU_MUTE + t) >= 0.5;
      if (mute != u->mute_set[t]) {   /* through the unit's setter: muting ends the sequencer's notes, or releases the envelope */
         M6Msg m[M6_OUT];
         u->mute_set[t] = mute;
         su_deliver(u, m, m6_mute(c, t, mute, m, 0));
      }
   }
}

/* A queued change (0x23a646) checks all 64 steps, including the three
 * MIDI masks kept in the image. OFF, chord, swing and slide alone do
 * not count. A direct selection (0x233dc0) skips this test. */
static bool su_pat_used(const Super *u, int k) {
   if (atomic_load(&u->pat_midi[k])) return true;
   for (int t = 0; t < SU_TRACKS; ++t) {
      const MtPattern *p = &u->track[t]->ui.pat[k];
      for (int j = 0; j < UI_MASKS; ++j)
         if (j != UI_OFF && atomic_load_explicit(&p->mask[j], memory_order_relaxed)) return true;
   }
   return false;
}

/* 0x2495ac changes the selection and routing immediately. The raw sound
 * targets in each physical track still belong to its last note. A knob
 * edit or lock can replace an individual target before the next note.
 * Keep Super's live effects open even in a kit with no notes for them. */
static void su_arm_kit(Super *u) {
   _Static_assert(P_LEVEL + 6 < 64, "one bit per control and MULTI ENV field");
   for (int i = 0; i < 5; ++i) u->kit_env[i] = su_env_field(u, su_slot(u), i);
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      for (int id = 0; id <= P_LEVEL; ++id) s->before[id] = u->kit_base[t][id];
      Voice *v = &s->voice[0];
      const int src = u->poly ? u->poly_track : t;
      const bool fx = MT_FX(u->track[src]->machine);
      v->kit_wait = v->settled && !fx && !MT_FX(v->sounding);
      v->reload = v->kit_wait;
      v->keep = v->kit_wait ? (UINT64_C(1) << (P_LEVEL + 6)) - 1 : 0;
      /* Slides have already moved on the outgoing clock, even when it
       * ends the pattern. Send that last target with the held sound. */
      for (int id = 0; id < MT_LOCKS; ++id) {
         if (!v->kit_wait) atomic_store_explicit(&s->ui.active[id], -1, memory_order_relaxed);
         else if (atomic_load_explicit(&s->ui.active[id], memory_order_relaxed) >= 0)
            v->keep &= ~(UINT64_C(1) << id);
      }
      v->reload_lfo = 0;
      if (v->settled && MT_FX(v->machine) && !fx && !u->cpu.count[t])
         v->pending = PEND_OFF;
   }
   /* Re-run the setters, including ONLY LEGATO with a key already held. */
   memset(u->trig_set, -1, sizeof u->trig_set);
   memset(u->pos_set, -1, sizeof u->pos_set);
}
/* Audio only. Do not rely on an editor or a main-thread callback between
 * the last clock and the first note. No allocation, waiting or file I/O. */
static void su_follow_kit(Super *u) {
   const int k = u->track[0]->seq.pat;
   const bool change = !u->arp_wrap && k != atomic_load(&u->pat_played);
   if ((!change && !atomic_load(&u->kit_loaded)) || atomic_load(&u->changing_ranges)) return;
   if (!su_kit_try(u, atomic_load(&u->kit_revision))) return;
   if (atomic_load(&u->changing_ranges)) { su_kit_leave(u); return; }
   bool refresh = false;
   if (change && k != atomic_load(&u->pat_played)) {
      const uint8_t n = atomic_load(&u->pat_kit[k]);
      if (n < SU_KITS && n != u->kit_at) {
         if (u->kit_wrap && !su_pat_used(u, k)) {
            uint8_t old = n;
            atomic_compare_exchange_strong(&u->pat_kit[k], &old, atomic_load(&u->kit_at));
         } else if (u->kit_has[n]) {
            su_kit_take(u, n);
            refresh = true;
         }
      }
      atomic_store(&u->pat_played, k);
   }
   if (!u->arp_wrap) u->kit_wrap = false;
   const bool loaded = atomic_exchange(&u->kit_loaded, false);
   if (loaded) su_arm_kit(u);
   su_kit_leave(u);
   if (loaded) su_cpu_sync(u);
   if (refresh) su_refresh_editor(u);
}
static void su_placed(void *super, Plugin *s) {
   Super *u = super;
   if (s != u->track[0]) return;
   u->arp_wrap = u->kit_wrap = false;
   su_follow_kit(u);
   if (u->scene_at != s->seq.pat) su_scene_sync(u);
}

/* PATTERNS at ALL TRACKS. The unit has one pattern for its six tracks, with one length and speed, and one playhead. Here
 * each track has its sequencer, and the six stay one by being given the same: SUPER's PATTERN BANK, NUMBER and CHANGE
 * go into every track's own three, and the length and speed of the pattern playing and of the one waiting are made the
 * same on all six. A track's own of these moved elsewhere (its editor's grid, SCALE row, or the host) is taken as the
 * move: it becomes SUPER's and all six tracks'. A pattern's length and speed not seen yet are track 1's.
 * At PER TRACK nothing is done: each track keeps its own, as up to 0.5.0. */
static void su_pattern_sync(Super *u) {
   const bool on = su_value(u, SU_PAT_LINK) >= 0.5;
   if (atomic_exchange(&u->pat_fresh, false) || (on && !u->linked)) {   /* SUPER's go to the tracks, whatever they hold */
      for (int i = 0; i < 3; ++i) u->pat_seen[i] = -1;
      memset(u->scale, 0xff, sizeof u->scale);
   }
   if (atomic_exchange(&u->scale_fresh, false)) memset(u->scale, 0xff, sizeof u->scale);
   u->linked = on;
   if (!on) return;
   static const int id[3] = {P_BANK, P_NUMBER, P_PAT_NOW};
   bool moved = false;
   for (int i = 0; i < 3; ++i) {
      double g = su_value(u, SU_PAT_BANK + i);
      if (g == u->pat_seen[i])
         for (int t = 0; t < SU_TRACKS; ++t) {
            const double v = value(u->track[t], id[i]);
            if (v == g) continue;
            g = v;
            atomic_store_explicit(&u->controls[su_slot(u)].value[SU_PAT_BANK + i], to_bits(g), memory_order_relaxed);
            atomic_fetch_or(&u->pat_told, (uint8_t)(1u << i));
            break;
         }
      u->pat_seen[i] = g;
      for (int t = 0; t < SU_TRACKS; ++t)
         if (value(u->track[t], id[i]) != g) { set_value(u->track[t], id[i], g); moved = true; }
   }
   if (moved) {
      for (int t = 0; t < SU_TRACKS; ++t) seq_pattern(u->track[t]);
      atomic_store(&u->stale, true);
      if (u->host->request_callback) u->host->request_callback(u->host);
   }
   for (int j = 0; j < 2; ++j) {
      const int k = j ? u->track[0]->seq.next : u->track[0]->seq.pat;
      for (int f = 0; f < 2; ++f) {
         int g = u->scale[f][k];
         for (int t = 0; t < SU_TRACKS; ++t) {
            const MtPattern *q = &u->track[t]->ui.pat[k];
            const int v = f ? pat_speed(q) : pat_length(q);
            if (v != g) { g = v; break; }
         }
         if (g == u->scale[f][k]) continue;   /* all agreed: don't write back over a new editor change */
         u->scale[f][k] = (uint8_t)g;
         for (int t = 0; t < SU_TRACKS; ++t) {
            MtPattern *q = &u->track[t]->ui.pat[k];
            if (f) { if (pat_speed(q) != g) atomic_store_explicit(&q->speed, (int8_t)g, memory_order_relaxed); }
            else if (pat_length(q) != g) atomic_store_explicit(&q->length, (int8_t)g, memory_order_relaxed);
         }
      }
   }
}

/* KIT ASSIGN's joystick settings of track t, looked at once a frame. A track's own BEND is the DEST of JOY R's first row
 * by another name (the range of the bend, while that row's PAGE is PTCH): whichever of the two moved is the other's.
 * A row of JOY R or JOY U set with its MIRR on, or the MIRR turned on, gives the direction across the first one's
 * value, as the unit's setter does (mt_joy_mirror). */
static int su_joy_value(const Super *u, int t, int j) { return (int)lrint(su_value(u, SU_JOY + SU_JOY_PER * t + j)); }
static void su_joy_sync(Super *u, int t) {
   Plugin *s = u->track[t];
   const int bend = (int)lrint(value(s, P_BEND)), was = u->joy_set[t][1];
   if (su_joy_value(u, t, 1) == was && bend != was) {
      atomic_store_explicit(&u->controls[su_slot(u)].value[SU_JOY + SU_JOY_PER * t + 1], to_bits(bend), memory_order_relaxed);
      atomic_store(&u->stale, true);
   } else if (bend != su_joy_value(u, t, 1)) {
      set_value(s, P_BEND, su_joy_value(u, t, 1));
      atomic_store(&u->stale, true);
   }
   for (int pair = 0; pair < 2; ++pair) {
      bool moved = false;
      for (int j = 12 * pair; j < 12 * pair + 6; ++j) moved |= su_joy_value(u, t, j) != u->joy_set[t][j];
      moved |= su_joy_value(u, t, SU_JOY_MIRR + pair) != u->joy_set[t][SU_JOY_MIRR + pair];
      if (moved && su_joy_value(u, t, SU_JOY_MIRR + pair))
         for (int i = 0; i < SU_TRACKS; ++i) if (i == t || (u->poly && t == u->poly_track)) mt_joy_mirror(&u->joy[i], pair);
   }
   for (int j = 0; j < SU_JOY_PER; ++j) u->joy_set[t][j] = (int8_t)su_joy_value(u, t, j);
}
static void su_joy_sync_all(Super *u) {
   if (atomic_exchange(&u->joy_fresh, false))
      for (int t = 0; t < SU_TRACKS; ++t) for (int j = 0; j < SU_JOY_PER; ++j) u->joy_set[t][j] = (int8_t)su_joy_value(u, t, j);
   for (int t = 0; t < SU_TRACKS; ++t) su_joy_sync(u, t);
   if (atomic_load(&u->stale) && u->host->request_callback) u->host->request_callback(u->host);
}
/* A frame's KIT ASSIGN rows of a track's voice (control_frame): all twelve, the joystick's from SUPER's settings and
 * the stick as the voice's place has it, VEL's and KEY's from the track's own. */
static int su_list(const Plugin *s, const Voice *v);
static void su_assign(void *super, const Plugin *s, const Voice *v, MtHost *h) {
   const Super *u = super;
   const int t = s->base / SU_STRIDE;
   MtRow row[MT_SOURCES][2];
   int ctl[MT_SOURCES];
   for (int src = 0; src < 4; ++src) {
      ctl[src] = u->joy[su_list(s, v)].v[src];
      for (int slot = 0; slot < 2; ++slot)
         row[src][slot] = (MtRow){(int8_t)su_joy_value(u, t, 6 * src + 3 * slot), (int8_t)su_joy_value(u, t, 6 * src + 3 * slot + 1), (int8_t)(su_joy_value(u, t, 6 * src + 3 * slot + 2) - 64)};
   }
   for (int i = 0; i < 4; ++i) {   /* VEL 1, KEY 1, VEL 2, KEY 2 */
      const int id = P_ASSIGN + 6 * (i & 1) + 3 * (i >> 1);
      row[MT_SRC_VEL + (i & 1)][i >> 1] = (MtRow){(int8_t)lrint(value(s, id)), (int8_t)lrint(value(s, id + 1)), (int8_t)((int)lrint(value(s, id + 2)) - 64)};
   }
   ctl[MT_SRC_VEL] = v->vel;
   ctl[MT_SRC_KEY] = v->key;
   const int mirror[2] = {su_joy_value(u, t, SU_JOY_MIRR), su_joy_value(u, t, SU_JOY_MIRR + 1)};
   h->bend = 0;   /* the bend is JOY R's and JOY L's rows here */
   mt_assign_rows(h, (const MtRow (*)[2])row, ctl, mirror);
   if (h->wide) for (int i = 0; i < 12; ++i) {
      if (h->assign[i].page == 0) continue;  /* pitch rows keep their musical intervals */
      const int64_t v2 = 2LL*h->assign[i].value;
      h->assign[i].value = v2 < -XR_ONE ? -XR_ONE : v2 > XR_ONE ? XR_ONE : (int32_t)v2;
   }
}
/* The stick moved, from MIDI on a channel (0x24ae2a, 0x24bb50): a track's own channel moves that track's, in POLY the
 * poly track's channel all six; MULTI TRIG's channel all six; AUTO TRACK's the track shown. dir: MT_JOY_U or MT_JOY_D,
 * or -1 for a pitch bend, v its top 8 bits. */
static void su_stick(Super *u, int channel, int dir, int v) {
   const MonoSixHost *c = &u->cpu;
   int from = 0, to = SU_TRACKS;
   if (channel != c->multi_ch) {
      const int t = channel == c->auto_ch ? c->shown : channel;
      if (t < 0 || t >= SU_TRACKS || (u->poly && t != u->poly_track)) return;
      if (!u->poly) { from = t; to = t + 1; }
   }
   for (int t = from; t < to; ++t) if (dir < 0) mt_joy_bend(&u->joy[t], v); else mt_joy(&u->joy[t], dir, v);
}

/* TRANSPOSE's settings are the pattern's, as on the unit. The parameters show those of the pattern playing (track 1's at
 * PER TRACK): another pattern puts its own into them, and a parameter moved goes into the pattern. The handler then
 * takes what changed, each track's when its last key is up (0x22f3ae). */
static int xr_clocks(int k) {
   static const int slow[] = {84, 96, 108, 120, 132, 144, 156, 168, 180, 192, 204, 216,
                              228, 240, 252, 264, 276, 288, 300, 312, 324, 336, 360, 384};
   return k < 72 ? k+1 : slow[k-72];
}
static int xr_arp_len(int k) { return k < 12 ? k+1 : (int[]){16,24,32,64}[k-12]; }
static void su_scene_sync(Super *u) {
   MonoSixHost *c = &u->cpu;
   const int k = u->arp_wrap ? u->scene_at : u->track[0]->seq.pat;
   const bool fresh = atomic_exchange(&u->scene_fresh, false);
   unsigned set = 0;   /* the tracks with an arpeggiator setting moved by its parameter */
   if (fresh || k != u->scene_at) {
      for (int i = 0; i < SU_SCENE; ++i) {
         u->scene_seen[i] = atomic_load_explicit(&u->controls[su_slot(u)].scene[k][i], memory_order_relaxed) + (su_signed(su_scene_param(i)) ? 64 : 0);
         if (su_value(u, su_scene_param(i)) == u->scene_seen[i]) continue;
         atomic_store_explicit(&u->controls[su_slot(u)].value[su_scene_param(i)], to_bits(u->scene_seen[i]), memory_order_relaxed);
         atomic_store(&u->stale, true);
      }
      u->scene_at = k;
      if (atomic_load(&u->stale) && u->host->request_callback) u->host->request_callback(u->host);
   } else
      for (int i = 0; i < SU_SCENE; ++i) {
         const double v = su_value(u, su_scene_param(i));
         if (v == u->scene_seen[i]) continue;
         if (i >= SU_SCENE_V10) set |= 1u << (i - SU_SCENE_V10) / SU_ARP_PER;
         u->scene_seen[i] = v;
         atomic_store_explicit(&u->controls[su_slot(u)].scene[k][i], (int8_t)((int)lrint(v) - (su_signed(su_scene_param(i)) ? 64 : 0)), memory_order_relaxed);
      }
   int8_t v[SU_SCENE];
   for (int i = 0; i < SU_SCENE; ++i) v[i] = atomic_load_explicit(&u->controls[su_slot(u)].scene[k][i], memory_order_relaxed);
   const bool all = k != c->pattern || c->tr_pat != v[0];
   c->tr_pat = v[0];
   for (int t = 0; t < SU_TRACKS; ++t) {
      const bool moved = all || c->tr_track[t] != v[1 + t] || c->tr_scale[t] != v[1 + SU_TRACKS + t] || c->tr_key[t] != v[1 + 2 * SU_TRACKS + t];
      c->tr_track[t] = v[1 + t];
      c->tr_scale[t] = v[1 + SU_TRACKS + t];
      c->tr_key[t] = v[1 + 2 * SU_TRACKS + t];
      if (moved) for (int i = 0; i < SU_TRACKS; ++i) if (i == t || u->poly) m6_transpose(c, i);   /* in POLY the poly track's are every voice's */
   }
   /* the arpeggiators: another pattern's settings are taken as the unit's pattern select has them taken (0x232ef6), a
      setting moved as its window's setter takes it (0x232f54); the rhythm tracks are read as they stand */
   M6Msg m[M6_OUT];
   int n = 0;
   const bool other = k != c->pattern || fresh;
   c->pattern = k;
   for (int t = 0; t < SU_TRACKS; ++t) {
      const int8_t *a = v + SU_SCENE_V10 + SU_ARP_PER * t;
      M6ArpSet want = {(int8_t)(a[A_PLAY] | a[A_OJMP] << 3), a[A_MODE], a[A_RNGE], a[A_SPD], (int8_t)(a[A_TRIG] | a[A_TRIG + 1] << 1 | a[A_TRIG + 2] << 2), (int8_t)(a[A_LEN] + 1), {0}};
      if (expanded(u->track[0])) {
         want.speed = (int16_t)(xr_clocks(a[A_SPD])-1);
         want.length = (int8_t)xr_arp_len(a[A_LEN]);
      }
      for (int i = 0; i < 64; ++i) want.step[i] = atomic_load_explicit(&u->rhythm[k][t][i], memory_order_relaxed);
      if (other) { c->arp_set[k][t] = want; n = m6_arp_changed(c, t, m, n); }
      else if (set >> t & 1) n = m6_arp_settings(c, t, &want, m, n);
      else memcpy(c->arp_set[k][t].step, want.step, sizeof want.step);
   }
   su_deliver(u, m, n);
   if (set) for (int t = 0; t < SU_TRACKS; ++t) if (set >> t & 1) su_release_idle(u, t);
}

/* 0x24a342 releases the six tracks when entering POLY. Switching the source
 * (0x2479fa) or leaving POLY preserves external notes on their physical tracks.
 * The next note on each track loads its sound (0x24b998, 0x242590). */
static void su_poly_sync(Super *u) {
   const bool on = su_value(u, SU_POLY) >= 0.5;
   const int track = (int)lrint(su_value(u, SU_EDIT));
   if (on == u->poly && (!on || track == u->poly_track)) return;
   const bool entering = !u->poly;
   MonoSixHost *c = &u->cpu;
   Plugin *old = u->track[u->poly_track], *next = u->track[track];
   M6Msg m[M6_OUT];
   for (int t = 0; t < SU_TRACKS; ++t) {
      if (on != u->poly) su_deliver(u, m, m6_seq_off(c, t, m, 0));
      su_deliver(u, m, m6_arp_take(c, t, m, 0));
   }
   if (entering) {
      /* Also clear the membership bits. The OS leaves a key held across
       * this change unable to play again on its first press. */
      memset(c->held, 0, sizeof c->held);
      memset(c->sent, 0, sizeof c->sent);
      memset(&u->routes, 0, sizeof u->routes);
      memset(c->auto_key, -1, sizeof c->auto_key);
      memset(c->count, 0, sizeof c->count);
      memset(c->in, 0, sizeof c->in);
      memset(c->top, -1, sizeof c->top);
      memset(c->low, -1, sizeof c->low);
      memset(c->high, -1, sizeof c->high);
      memset(u->poly_channel, 0, sizeof u->poly_channel);
      memset(u->input, 0, sizeof u->input);
      c->multi_held = 0;
      old->alloc.count = 0;
   } else if (on) {
      memcpy(next->host_down, old->host_down, sizeof next->host_down);
      next->host_ndown = old->host_ndown;
      memcpy(next->poly_held, old->poly_held, sizeof next->poly_held);
   }
   if (on) {
      next->alloc = old->alloc;
      u->poly_track = c->poly_track = track;
   }
   if (on != u->poly && u->captured) c->env = c->env_a = 1;
   c->poly = on;
   u->poly = on;
   memset(c->keys, 0, sizeof c->keys);
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      Voice *v = &s->voice[0];
      v->kit_wait = false;
      c->carried[t] = !on && c->count[t] ? (uint8_t)(c->top[t] + 1) : 0;
      s->poly = on && t == track;
      set_value(s, P_POLY, s->poly);
      if (entering || !s->poly) {
         memset(s->host_down, 0, sizeof s->host_down);
         s->host_ndown = 0;
         memset(s->poly_held, 0, sizeof s->poly_held);
      }
      if (entering) {
         v->gate = false;
         /* Keep the open envelope of an effect, including on host reset. */
         const bool fx = MT_FX(next->machine);
         v->quick = !v->settled && t != 0 && !fx;
         v->pending = v->quick || fx ? 0 : PEND_OFF;
      } else if (v->settled && !c->count[t] && MT_FX(v->machine) && !MT_FX((on ? next : s)->machine)) {
         /* An open effect alone must not hold an unplayed synth note. */
         v->pending = PEND_OFF;
      }
      if (v->settled) {
         _Static_assert(P_LEVEL < 63, "one bit per control");
         v->keep = (UINT64_C(1) << (P_LEVEL + 1)) - 1;
         v->reload = true;
         const MtKnobs *bank = knobs(s);
         for (int id = 0; id <= P_LEVEL; ++id) s->before[id] = active_or(bank, id);
      }
      if (entering || !on) {
         su_deliver(u, m, m6_arp_changed(c, t, m, 0));
         /* The mode switch recomputes TRANSPOSE. A change of source alone
          * keeps it until a transpose edit or pattern change (0x2479fa). */
         m6_transpose(c, t);
      }
   }
}

/* The main CPU sends tracks 3 and 4 one DSP block after 1, 2, 5 and 6.
 * Keep init, one-shots and the range that produced the words together.
 * Prime the slot at startup and keep it through POLY changes. */
static void su_stagger(SuPending *late, SuTrackBlock *part, int32_t *w) {
   const SuTrackBlock next = *part;
   if (late->track.voice == part->voice) {
      *part = late->track;
      late->track = next;
      for (int j = 0; j < MT_WORDS; ++j) {
         const int32_t word = w[j];
         w[j] = late->w[j];
         late->w[j] = word;
      }
   } else {
      late->track = next;
      late->track.frame_start = false;
      memcpy(late->w, w, sizeof late->w);
      late->w[W_NOTE] = late->w[W_FTRIG] = late->w[W_MCMD] = 0;
   }
}

/* Latch the CPU words on the input timeline after this sample's events.
 * Initialize at time zero and start the regular two-block clock on block 1. */
static void su_capture(Super *u) {
   SuBlock *p = &u->pipe[u->captured % u->pipe_size];
   /* Reuse the last control frame while the editor publishes the six
    * tracks. The DSP can keep rendering without waiting on the editor. */
   const bool frame_start = !u->captured || (u->captured % MT_CONTROL_BLOCKS == 1 && !atomic_load(&u->changing_ranges));
   if (frame_start) u->frame_ranges = atomic_load(&u->extended);
   if (frame_start) { su_follow_kit(u); su_cpu_sync(u); su_poly_sync(u); su_scene_sync(u); su_pattern_sync(u); su_joy_sync_all(u); }
   int32_t (*w)[MT_WORDS] = p->w;
   const int env = frame_start ? u->cpu.env : 0, env_a = frame_start ? u->cpu.env_a : 0;   /* MULTI ENV's commands: one frame carries them (0x247dbe) */
   uint64_t field[5];
   if (frame_start) {
      u->cpu.env = u->cpu.env_a = 0;
      for (int i = 0; i < 5; ++i) field[i] = su_env_field(u, u->frame_ranges != XR_NORMAL, i);
      for (int t = 0; t < SU_TRACKS; ++t)
         if (atomic_exchange(&u->track[t]->assigned, false))
            for (int i = 0; i < SU_TRACKS; ++i) {
               Voice *v = &u->track[i]->voice[0];
               if ((u->poly ? u->poly_track : i) == t && v->kit_wait) {
                  v->keep = 0;
                  v->kit_wait = v->reload = false;
               }
            }
   }
   for (int t = 0; t < SU_TRACKS; ++t) {
      const int track = u->poly ? u->poly_track : t;
      SuTrackBlock *part = &p->track[t];
      part->frame_start = frame_start;
      part->extended = u->frame_ranges;
      Plugin *s = u->track[track];
      Voice *v = part->voice = &u->track[t]->voice[0];
      if (frame_start) {   /* PORTAMENTO ONLY LEGATO's flag: a note sets it, the frame's slew ends it */
         v->cpu.no_port = u->cpu.no_port[t];
         control_frame(s, v, &part->init, part->extended);
         for (int i = 0; i < 5; ++i) {
            const uint64_t bit = UINT64_C(1) << (P_LEVEL + 1 + i);
            if (field[i] != u->kit_env[i]) v->keep &= ~bit;
            if (!(v->keep & bit)) v->env[i] = (uint8_t)su_env_byte(field[i], t);
            v->cpu.block[W_MATK + i] = v->env[i] << 16;
         }
         u->cpu.no_port[t] = v->cpu.no_port;
      }
      memcpy(w[t], v->cpu.block, sizeof w[t]);
      for (int j=0;j<2;++j) part->tracking[j] = atomic_load_explicit(&u->tracking[track][j],memory_order_relaxed);
      w[t][W_ROUTE] = (int32_t)(((uint32_t)w[t][W_ROUTE] & (MT_LP_KEY | MT_HP_KEY)) | su_route(u, track));
      w[t][W_MCMD] = t < MK_TRACKS ? env : env_a;
   }
   for (int t = 0; t < SU_TRACKS; ++t) {
      p->track[t].voice->cpu.block[W_NOTE] = p->track[t].voice->cpu.block[W_FTRIG] = 0;   /* one-shots: only the frame's first block carries them */
      Plugin *s = u->track[t];
      if (!frame_start || (u->poly && t != u->poly_track)) continue;
      publish_lfos(s);
      if (s->queued) { memset(s->queue, QUEUE_NONE, sizeof s->queue); s->queued = false; }
   }
   for (int i = 0; i < 2; ++i) {
      const int t = MK_TRACKS - 1 + i;
      su_stagger(&u->late[i], &p->track[t], w[t]);
   }
   u->captured++;
}

/* Render once the current block and the samples ahead of it for EXT are available. */
static void su_render(Super *u) {
   const uint64_t block = u->rendered++;
   SuBlock *p = &u->pipe[block % u->pipe_size];
   int32_t (*w)[MT_WORDS] = p->w, bus[3][MK_BUS];
   m6_prch(&u->six, w, block % MT_CONTROL_BLOCKS == 1);
   for (int t = 0; t < SU_TRACKS; ++t) {
      const SuTrackBlock *part = &p->track[t];
      Voice *v = part->voice;
      if (part->frame_start) apply_init(v, &part->init, w[t]);
      v->track.wide = part->extended == XR_ALL;
      if (v->track.wide) {
         memcpy(v->track.tracking,part->tracking,sizeof v->track.tracking);
         if (part->frame_start && part->init.start)
            md_extended_target(part->init.dtim, (uint32_t)part->init.tick, &v->track.delay.time, &v->track.delay.rate);
         mt_extended_words(v->track.machine,w[t]);
      }
      if (part->extended && v->track.machine == MT_CHORUS) {
         /* Locks, slew, assignment and LFOs have all run. Convert only this
          * block's copy. mh_block decodes the signed coefficient and
          * sets the input level for this project's range mode. */
         int32_t *fb = &w[t][W_SYN + MH_FEEDBACK];
         *fb = mh_bipolar_control(*fb);
      }
      (t < MK_TRACKS ? u->six.b.track : u->six.a.track)[t % MK_TRACKS] = &v->track;
   }
   m6_block(&u->six, (const int32_t (*)[MT_WORDS])w, u->adc, bus);
   for (int t = 0; t < SU_TRACKS; ++t)   /* each track's level, for the editor's meters */
      for (int c = 0; c < 2; ++c) {
         const uint32_t pk = (uint32_t)(t < MK_TRACKS ? &u->six.b : &u->six.a)->peak[t % MK_TRACKS][c];
         if (pk > atomic_load_explicit(&u->meter[t][c], memory_order_relaxed)) atomic_store_explicit(&u->meter[t][c], pk, memory_order_relaxed);
      }
#ifdef MT_CHECK
   if (mt_super_hook) {
      /* Report the machine actually rendered, including queued assignments. */
      for (int t = 0; t < SU_TRACKS; ++t) w[t][36] = mk_unit_machine[p->track[t].voice->track.machine];
      mt_super_hook((const int32_t (*)[MT_WORDS])w, u->adc, (const int32_t (*)[MK_BUS])bus);
   }
#endif
   for (int b = 0; b < 3; ++b)
      for (int i = 0; i < MK_BUS; ++i) u->out[b][i & 1][i >> 1] = bus[b][i] / 8388608.0;
}

static void su_collect(Super *u, const double in[2]) {
   for (int c = 0; c < 2; ++c) u->adc[2*u->pos + c] = word_of(in[c]);
   if (++u->pos != M6_INPUT) return;
   su_render(u);
   memmove(u->adc, u->adc + MK_BUS, 2 * M6_AHEAD * sizeof *u->adc);
   u->pos = M6_AHEAD;
   if (!u->direct)
      for (int b = 0; b < 3; ++b)
         for (int i = 0; i < MT_FRAMES; ++i)
            rs_push(&u->down[b], (Frame){{u->out[b][0][i], u->out[b][1][i]}});
}

static void su_frame(Super *u, const double in[2], double out[3][2]) {
   if (u->direct) {
      const uint64_t sample = u->rendered * MT_FRAMES + u->pos;
      if (!u->captured || sample + 1 == (u->captured + 1) * MT_FRAMES) su_capture(u);
      const int j = u->pos < M6_AHEAD ? 0 : u->pos - M6_AHEAD;
      for (int b = 0; b < 3; ++b) { out[b][0] = u->out[b][0][j]; out[b][1] = u->out[b][1][j]; }
      su_collect(u, in);
      return;
   }
   rs_push(&u->up, (Frame){{in[0], in[1]}});
   /* The same sample position as rs_ready, without the FIR lookahead.
    * Capture the controls now, render only when real input is available. */
   /* Below 2756.25 Hz a single host sample can span several blocks. */
   if (!u->captured) su_capture(u);
   while ((int64_t)floor((double)((u->captured + 1) * MT_FRAMES - 1) * u->up.ratio) <= u->up.last)
      su_capture(u);
   while (rs_ready(&u->up)) {
      const Frame f = rs_pop(&u->up);
      su_collect(u, f.x);
   }
   /* The offset covers both FIRs and the full input window, including
    * startup where negative indices in rs_pop read as silence. */
   for (int b = 0; b < 3; ++b) {
      const Frame f = rs_pop(&u->down[b]);
      /* A hot feedback tail can reach the 24-bit rails. Bound any
       * overshoot the output FIR adds in full Extended Ranges. */
      for (int c = 0; c < 2; ++c)
         out[b][c] = u->frame_ranges == XR_ALL ? clamp(f.x[c], -1, 1) : f.x[c];
   }
}

/* Editor gestures for SUPER's own controls and linked pattern changes. */
static void su_ui_flush(Super *u, const clap_output_events_t *out) {
   if (!out || !out->try_push) return;
   for (int slot = 0; slot < 2; ++slot) {
      SuControls *controls = &u->controls[slot];
      if (atomic_exchange_explicit(&controls->own_any, false, memory_order_acq_rel))   /* the editor's moves of SUPER's own parameters, as ui_flush has a track's */
         for (int k = 0; k < SU_PARAMS; ++k) {
            const unsigned seen = atomic_load_explicit(&controls->own_flag[k], memory_order_acquire);
            if (!(seen & (UI_TOUCH | UI_DIRTY)) && ((seen & UI_WANT) != 0) == controls->own_open[k]) continue;
            const unsigned f = atomic_fetch_and_explicit(&controls->own_flag[k], (uint8_t)UI_WANT, memory_order_acq_rel);
            const clap_id id = (clap_id)(su_offset(u, slot) + SU_OWN + k);
            bool ok = true;
            if (!controls->own_open[k]) controls->own_open[k] = ok = push_gesture(out, CLAP_EVENT_PARAM_GESTURE_BEGIN, (int)id);
            if (ok && (f & UI_DIRTY)) {
#ifdef MT_VST3
               const double edit = controls->outgoing[k];
#else
               const double edit = su_at(u,slot,k);
#endif
               const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, id, NULL, -1, -1, -1, -1, edit};
               ok = out->try_push(out, &e.header);
            }
            if (ok && !(f & UI_WANT) && (ok = push_gesture(out, CLAP_EVENT_PARAM_GESTURE_END, (int)id))) controls->own_open[k] = false;
            if (!ok) {   /* a full queue: again at the next flush */
               atomic_fetch_or_explicit(&controls->own_flag[k], (uint8_t)(f & (UI_TOUCH | UI_DIRTY)), memory_order_acq_rel);
               atomic_store_explicit(&controls->own_any, true, memory_order_release);
               return;
            }
         }
   }
   for (int i = 0; i < 3; ++i) {   /* a track's own pattern parameter became SUPER's */
      if (!(atomic_load_explicit(&u->pat_told, memory_order_acquire) >> i & 1)) continue;
      const clap_id id = (clap_id)(su_offset(u, su_slot(u)) + SU_OWN + SU_PAT_BANK + i);
      const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, id, NULL, -1, -1, -1, -1, su_value(u, SU_PAT_BANK + i)};
      if (!push_gesture(out, CLAP_EVENT_PARAM_GESTURE_BEGIN, (int)id) || !out->try_push(out, &e.header)
          || !push_gesture(out, CLAP_EVENT_PARAM_GESTURE_END, (int)id)) return;
      atomic_fetch_and_explicit(&u->pat_told, (uint8_t)~(1u << i), memory_order_acq_rel);
   }
}

static void su_reset(Super *u) {
   su_preview_reset(&u->preview);
   atomic_store(&u->preview.request, 0);
   MonoTrack *at[SU_TRACKS];
   for (int t = 0; t < SU_TRACKS; ++t) {
      set_value(u->track[t], P_POLY, 0);
      reset(u->track[t]);
      at[t] = &u->track[t]->voice[0].track;
      /* The first PRCH read precedes the deferred DSP reset in apply_init. */
      at[t]->pitch = 0;
   }
   m6_reset(&u->six, at);
   u->captured = u->rendered = 0;
   u->pos = 0;
   m6_host_reset(&u->cpu);
   memset(&u->routes, 0, sizeof u->routes);
   u->cpu.routes = &u->routes;
   u->arp_clock = 0;
   u->timeline = u->loop_due = u->arp_playing = u->arp_wrap = u->kit_wrap = false;
   u->after_arp = 0;
   atomic_store(&u->scene_fresh, true);   /* the host reset also emptied the CPU's arpeggiator settings */
   memset(u->pos_set, -1, sizeof u->pos_set);
   memset(u->trig_set, -1, sizeof u->trig_set);
   memset(u->mute_set, 0, sizeof u->mute_set);
   memset(u->joy, 0, sizeof u->joy);
   u->linked = false;   /* SUPER's pattern goes to the tracks again */
   for (int t = 0; t < SU_TRACKS; ++t) { u->cpu.seq_held[t] = u->track[t]->seq_held; u->cpu.seq_n[t] = &u->track[t]->seq_nheld; }
   u->poly = false;
   u->poly_track = 0;
   memset(u->poly_channel, 0, sizeof u->poly_channel);
   memset(u->input, 0, sizeof u->input);
   su_cpu_sync(u);
   su_poly_sync(u);
   memset(u->adc, 0, sizeof u->adc);
   memset(u->late, 0, sizeof u->late);
   memset(u->out, 0, sizeof u->out);
   rs_reset(&u->up);
   for (int b = 0; b < 3; ++b) rs_reset(&u->down[b]);
}

static void su_free(Super *u) {
   free(u->pipe);
   u->pipe = NULL;
   free(u->up.kernel);
   u->up.kernel = NULL;
   for (int b = 0; b < 3; ++b) { free(u->down[b].kernel); u->down[b].kernel = NULL; }
}

static bool su_init(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   for (int t = 0; t < SU_TRACKS; ++t) plug_init(&u->track[t]->plugin);
   return true;
}
static void su_destroy(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
#ifndef MT_CHECK
   /* A strip gesture can still belong to any of the other five tracks. */
   if (u->gui) gui_destroy(&u->track[u->shown]->plugin);
#endif
#ifdef MT_DIAGNOSTICS
   mt_diag_stop(&u->diag);
#endif
   for (int t = 0; t < SU_TRACKS; ++t) plug_destroy(&u->track[t]->plugin);
   su_free(u);
   for (int k = 0; k < UI_PATTERNS; ++k) free(u->pat_raw[k]);
   for (int k = 0; k < 64; ++k) free(u->wave_mem[k]);
   free(u->clip_raw);
   free(u->other);
   free(u);
}
static bool su_activate(const clap_plugin_t *p, double rate, uint32_t min, uint32_t max) {
   (void)min; (void)max;
   Super *u = p->plugin_data;
   if (u->active || !isfinite(rate) || rate < MT_MIN_RATE || rate > MT_MAX_RATE) return false;
   u->direct = rate == NATIVE;
   if (!u->direct) {
      bool ok = rs_prepare(&u->up, rate, NATIVE);
      for (int b = 0; b < 3; ++b) ok = ok && rs_prepare(&u->down[b], NATIVE, rate);
      if (!ok) { su_free(u); return false; }
   }
   /* Controls may lead rendering by the input FIR, one whole host
    * sample, the 35 native samples collected by the DSPs, and an
    * incomplete block. Allocate once, never during processing. */
   uint32_t ahead = u->direct ? 0 : (uint32_t)ceil((u->up.half + 1) / u->up.ratio);
   u->pipe_size = 2 + (ahead + M6_INPUT + MT_FRAMES - 1) / MT_FRAMES;
   u->pipe = calloc(u->pipe_size,sizeof *u->pipe);
   if (!u->pipe) { su_free(u); return false; }
   for (int t = 0; t < SU_TRACKS; ++t) { u->track[t]->rate = rate; u->track[t]->direct = true; }
   const int preview = atomic_load(&u->preview.request);
   su_reset(u);
   if (preview > 0) atomic_store(&u->preview.request, preview);   /* request_process woke a sleeping instance */
   u->active = true;
   /* Reference the stereo path through tracks 1-3. Its two-block transfer
    * stays in m6_block. Keep one report for all machines and routing changes.
    * The fractional part of the wait belongs in the output converter. */
   uint32_t latency = M6_INPUT + SU_TRANSFER;
   if (!u->direct) {
      latency = u->up.half + (uint32_t)ceil((u->down[0].half + latency) * rate / NATIVE);
      for (int b = 0; b < 3; ++b) u->down[b].offset = latency * NATIVE / rate - SU_TRANSFER;
   }
   if (latency != u->latency) {
      u->latency = latency;
      const clap_host_latency_t *hl = u->host->get_extension ? u->host->get_extension(u->host, CLAP_EXT_LATENCY) : NULL;
      if (hl && hl->changed) hl->changed(u->host);
   }
   return true;
}
static void su_deactivate(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   su_preview_reset(&u->preview);
   atomic_store(&u->preview.request, 0);
#ifdef MT_DIAGNOSTICS
   mt_diag_stop(&u->diag);
#endif
   su_free(u);
   u->active = false;
}
static void su_plug_reset(const clap_plugin_t *p) { su_reset(p->plugin_data); }
static void su_clear_play_display(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   su_preview_clear(&u->preview);
   for (int t = 0; t < SU_TRACKS; ++t) {
      atomic_store_explicit(&u->track[t]->ui.arp_step, -1, memory_order_relaxed);
      atomic_store_explicit(&u->track[t]->ui.poly_notes, 0, memory_order_relaxed);
   }
}
/* The allocator lists held keys newest first. Show them in physical voice order, at the
 * pitches actually played after TRANSPOSE. A release tail stays on the meter alone. */
static uint64_t su_poly_notes(const Super *u) {
   const Plugin *s = u->track[u->poly_track];
   uint64_t notes = 0;
   for (int i = 0; i < s->alloc.count; ++i) {
      const int v = s->alloc.voice[i];
      if (u->cpu.count[v]) notes |= (uint64_t)(u->track[v]->voice[0].note + 1) << (8 * v);
   }
   return notes;
}

/* A note through the unit's handler, then what it makes of it to the tracks: a note from outside as a host's note to a
 * track alone (the editor learns it), one passed on by TRIG POS with the track's MIDI TRIGS, the sequencer's with all three. */
static void su_deliver(Super *u, const M6Msg *m, int n) {
   if (n > M6_OUT) n = M6_OUT;
   for (int i = 0; i < n; ++i) {
      Plugin *s = u->track[m[i].track];
      const bool outside = (m[i].src & 7) == 0;
      u->msg = &m[i];
      if (m[i].on == M6_CUT) {   /* a mute: the envelope's release, the keys as they are; in POLY the voice in the track's place */
         Voice *v = &s->voice[0];
         v->pending = (v->pending & ~(unsigned)PEND_ON) | PEND_OFF;
         v->gate = v->seq_amp = false;
      } else if (m[i].on == M6_PITCH) s->voice[0].note = m[i].key;   /* an arpeggiator with a trig switch off: the pitch alone */
      else if (m[i].on == M6_TRIGS) {                                /* and the trigs that are on */
         if (m[i].key & M6_AMP) s->voice[0].seq_amp = u->cpu.arp[m[i].track].sequence;
         if ((m[i].key & M6_AMP) && s->voice[0].kit_wait) reload_sound(s, &s->voice[0]);
         voice_trig(&s->voice[0], (m[i].key & M6_AMP ? PEND_ON : 0u) | (m[i].key & M6_FILT ? PEND_FILT : 0u) | (m[i].key & M6_LFO ? PEND_LFO : 0u));
      }
      else if (m[i].on) {   /* the note as it came: the track's list has the transposed one already (su_voice_on) */
         if (outside) note_on(s, m[i].raw, m[i].vel);
         else note_play(s, m[i].raw, m[i].vel, m[i].src == M6_SRC_SEQ || m[i].src == M6_SRC_ARP ? PEND_ON | PEND_FILT | PEND_LFO : midi_trigs(s));
      } else if (outside) host_off(s, m[i].raw);
      else note_off(s, m[i].raw);
   }
   u->msg = NULL;
}
static int su_mono_input(Super *u, int channel, int key, int vel, M6Msg *m) {
   MonoSixHost *c = &u->cpu;
   SuInput *held = &u->input[channel][key];
   enum { AUTO = 64, MULTI = 128, ALL = 192 };
   unsigned route;
   if (vel) {
      if (channel == c->multi_ch) route = (c->mode == M6_ALL_TRK ? ALL : MULTI) | m6_multi_mask(c, key, 1);
      else if (channel == c->auto_ch) route = AUTO | (unsigned)c->shown;
      else if (channel < SU_TRACKS) route = (unsigned)channel;
      else return 0;
      /* With no note IDs, release the most recent owner first. Repeats
       * deeper than the six tracks share the last destination. */
      if (held->count == UINT16_MAX) return 0;
      if (held->count < SU_TRACKS) held->route[held->count] = (uint8_t)route;
      else route = held->route[SU_TRACKS - 1];
      ++held->count;
   } else {
      if (!held->count) return 0;
      --held->count;
      route = held->route[held->count < SU_TRACKS ? held->count : SU_TRACKS - 1];
   }
   if (route & MULTI) return m6_multi_send(c, key, vel, route, (route & ALL) == ALL, m, 0);
   if (route & AUTO) return m6_note(c, (int)route - AUTO, key, vel, M6_SRC_AUTO, m, 0);
   if ((int)route == c->multi_ch || (int)route == c->auto_ch)
      return m6_track(c, (int)route, key, vel, M6_SRC_MIDI, m, 0);
   return m6_note(c, (int)route, key, vel, M6_SRC_MIDI, m, 0);
}
static void su_note(Super *u, int channel, int key, int vel, int src) {
   M6Msg m[M6_OUT];
   if (key < 0 || key > 127 || channel < 0 || channel > 15) return;
   if (src != M6_SRC_MIDI) {
      su_deliver(u, m, m6_note(&u->cpu, channel, key, vel, src, m, 0));
      return;
   }
   /* A DAW keyboard can play on a fixed channel, or feed an arpeggiator
    * that takes the key before note_on. With capture off also remember the
    * original key for the visible track. Never reroute or retrigger it. */
   if (vel) {
      MtUi *ui = &u->track[u->cpu.shown]->ui;
      if (atomic_load_explicit(&ui->learn_input, memory_order_relaxed))
         atomic_store_explicit(&ui->trig_pitch, (uint8_t)key, memory_order_relaxed);
   }
   Plugin *s = u->track[u->poly_track];
   uint8_t *origin = &u->poly_channel[key];
   if (!u->poly && *origin == channel + 1) {
      /* A note kept through POLY off still belongs to the voice chosen at
       * note-on. End it there, leaving any new mono owner of that pitch alone. */
      *origin = 0;
      int freed[MT_VOICES];
      const int n = mt_alloc_off(&s->alloc, key, freed);
      for (int i = 0; i < n; ++i) {
         Plugin *p = u->track[freed[i]];
         voice_off(p, &p->voice[0], key);
      }
      if (!vel) return;
   }
   if (!u->poly) {
      su_deliver(u, m, su_mono_input(u, channel, key, vel, m));
      /* Two keys can share one pitch after scale correction. The voice
       * releases once, the editor needs both original keys to come up. */
      if (!vel) for (int t = 0; t < SU_TRACKS; ++t) {
         if (!u->routes.from[1][t][key].count) host_release(u->track[t], key);
         if (!u->timeline) su_release_idle(u, t);
      }
      return;
   }
   const bool held = s->poly_held[key];
   su_deliver(u, m, m6_note(&u->cpu, channel, key, vel, src, m, 0));
   if (u->poly) {
      /* In addition to releases on the current source, accept the release
       * from the original channel after an EDIT TRACK change. */
      if (!vel && *origin == channel + 1 && s->poly_held[key]) host_off(s, key);
      if (!s->poly_held[key]) *origin = 0;
      else if (vel && !held) *origin = (uint8_t)(channel + 1);
   }
}
static void su_seq_note(void *super, Plugin *s, int key, int vel) {
   Super *u = super;
   if (u->track[0]->seq.pat != u->scene_at) su_scene_sync(u);   /* a new pattern's transposes before its first notes (0x233dfc) */
   su_note(u, s->base / SU_STRIDE, key, vel, M6_SRC_SEQ);
}
/* The list a voice's notes are in: the track's, in POLY the one of the kernel track the voice plays on. */
static int su_list(const Plugin *s, const Voice *v) { return s->poly ? v->index : s->base / SU_STRIDE; }
/* What the track's list makes of a note: the handler has asked it already, but in POLY, where the allocator picks the voice. */
/* key: the note as it came in, the note the track plays out (TRANSPOSE). */
static int su_voice_on(void *super, const Plugin *s, const Voice *v, int *key) {
   Super *u = super;
   if (u->msg && u->msg->r != M6_LATER) { *key = u->msg->key; return u->msg->r; }
   const int t = su_list(s, v), note = m6_moved(&u->cpu, t, *key);
   if (note < 0) return 0;
   *key = note;
   /* The allocator replays the note on the physical track. Keep that
    * track's repeat count, even if it next sees the same key in mono. */
   ++u->cpu.held[t][note];
   return m6_voice_on(&u->cpu, t, note);
}
static int su_voice_off(void *super, const Plugin *s, const Voice *v, int key, int *back) {
   Super *u = super;
   if (u->msg && u->msg->r != M6_LATER) { *back = u->msg->back; return u->msg->r; }
   const int t = su_list(s, v), note = m6_moved(&u->cpu, t, key);
   if (note < 0 || !u->cpu.held[t][note] || --u->cpu.held[t][note]) return 0;
   return m6_voice_off(&u->cpu, t, note, back);
}
static bool su_timed(const Plugin *s) {
   return s->super && ((const Super *)s->super)->linked && !expanded(s);
}
/* Swing: how late a step of pattern k runs, in steps: the pattern's amount if the step is in the track's mask. */
static double su_swing(void *super, const Plugin *s, int k, int step) {
   const Super *u = super;
   if (!(atomic_load_explicit(&u->swing[k][s->base / SU_STRIDE], memory_order_relaxed) >> step & 1)) return 0;
   const int n = atomic_load_explicit(&u->controls[su_slot(u)].scene[k][SU_SCENE_V10 - 1], memory_order_relaxed);
   return (expanded(s) ? 2*n - 30 : n) / 50.0;
}
/* Slide: is the step in the track's slide track? With the pattern's swing, which the slide's length allows for. */
static bool su_slide(void *super, const Plugin *s, int step, int *amount, uint64_t *swing) {
   const Super *u = super;
   const int k = s->seq.pat, t = s->base / SU_STRIDE;
   *amount = atomic_load_explicit(&u->controls[su_slot(u)].scene[k][SU_SCENE_V10 - 1], memory_order_relaxed);
   if (expanded(s)) *amount = 2 * *amount - 30;
   *swing = atomic_load_explicit(&u->swing[k][t], memory_order_relaxed);
   return atomic_load_explicit(&u->slide[k][t], memory_order_relaxed) >> step & 1;
}
static int su_seq_pitch(void *super, const Plugin *s, int note) { return m6_moved(&((Super *)super)->cpu, s->base / SU_STRIDE, note); }
static bool su_muted(void *super, const Plugin *s) {
   Super *u = super;
   const int t = s->base / SU_STRIDE;
   /* The host can flush MUTE before step 1 with no control frame in between. */
   if ((su_value(u, SU_MUTE + t) >= 0.5) != u->mute_set[t]) su_cpu_sync(u);
   return u->cpu.mute[t] || (u->poly && t != u->poly_track);
}
/* Keys from outside are down on the track (0x2c02aa): its sequencer's notes and trigs wait (seq_step). */
static bool su_keys_held(void *super, const Plugin *s) { return ((Super *)super)->cpu.keys[s->base / SU_STRIDE] != 0; }
static bool su_arp_set(void *super, const Plugin *s) { const MonoSixHost *c = &((Super *)super)->cpu; return c->arp_set[c->pattern][s->base / SU_STRIDE].mode != 0; }

/* A parameter event goes to its track with the track's own id; a note where the unit's handler sends it. */
/* An inactive lane is live for writing and formatting, but cannot lift a
 * playing lock, restart a machine, move the transport or enter the DSP. */
static void su_idle_event(Super *u, int slot, int id, double x, bool mod) {
   SuControls *c = &u->controls[slot];
   const bool linked = su_at(u, slot, SU_PAT_LINK) >= 0.5;
   const int part = id >= SU_OWN ? -1 : id / SU_STRIDE;
   const int k = part < 0 ? id-SU_OWN : id%SU_STRIDE;
   if (!isfinite(x)) return;
   if (mod) {
      const int dest = part >= 0 ? k : k == SU_PAT_BANK ? P_BANK : k == SU_PAT_NUMBER ? P_NUMBER : -1;
      if (dest < 0 || (dest > P_LEVEL && !is_pattern(dest))) return;
      if (linked && is_pattern(dest)) {
         for (int t = 0; t < SU_TRACKS; ++t) atomic_store(&u->track[t]->knobs[slot].mod[dest], clamp(x,-127,127));
      } else if (part >= 0) atomic_store(&u->track[part]->knobs[slot].mod[dest], clamp(x,-127,127));
      return;
   }
   if (part >= 0) {
      if (k == P_POLY) return;
      MtKnobs *v = &u->track[part]->knobs[slot];
      x = clamp(x, lo_of(k), hi_of(k));
      atomic_store(&v->value[k], to_bits(x));
      atomic_store(&v->written[k], true);
      if (k == P_BEND) {
         const int joy = SU_JOY + SU_JOY_PER*part + 1;
         atomic_store(&c->value[joy], to_bits(x));
         atomic_store(&c->written[joy], true);
      }
   } else {
      x = clamp(x, 0, su_hi(k));
      su_own_edit(u, slot, k, x);
      atomic_store(&c->written[k], true);
      if (k < SU_ROUTING && k%SU_PER == SU_MACHINE) {
         MtKnobs *v = &u->track[k/SU_PER]->knobs[slot];
         if (atomic_exchange(&v->machine, (int)lrint(x)) != (int)lrint(x)) {
            for (int i = 0; i < P_LEVEL; ++i) {
               atomic_store(&v->value[i], to_bits(current_default(v, i)));
               atomic_store(&v->written[i], true);
            }
            atomic_store(&u->idle_info, true);
            if (u->host->request_callback) u->host->request_callback(u->host);
         }
      } else if (su_joy(k) == 1) {
         MtKnobs *v = &u->track[(k-SU_JOY)/SU_JOY_PER]->knobs[slot];
         atomic_store(&v->value[P_BEND], to_bits(x));
         atomic_store(&v->written[P_BEND], true);
      } else if ((k >= SU_TR && k < SU_JOY) || k >= SU_SWING) {
         const int j = k < SU_JOY ? k-SU_TR : SU_SCENE_V10-1+k-SU_SWING;
         const MtKnobs *v = &u->track[0]->knobs[slot];
         const int pat = (int)lrint(knob_at(v,P_BANK))*16 + (int)lrint(knob_at(v,P_NUMBER));
         atomic_store(&c->scene[pat][j], (int8_t)(lrint(x) - (su_signed(k) ? 64 : 0)));
         atomic_store(&c->scene_written[pat][j], true);
      }
   }
   const int pat = part < 0 ? k-SU_PAT_BANK : k == P_BANK ? 0 : k == P_NUMBER ? 1 : k == P_PAT_NOW ? 2 : -1;
   if (linked && pat >= 0 && pat < 3) {
      const int dst = (int[]){P_BANK, P_NUMBER, P_PAT_NOW}[pat];
      atomic_store(&c->value[SU_PAT_BANK+pat], to_bits(x));
      atomic_store(&c->written[SU_PAT_BANK+pat], true);
      for (int t = 0; t < SU_TRACKS; ++t) {
         atomic_store(&u->track[t]->knobs[slot].value[dst], to_bits(x));
         atomic_store(&u->track[t]->knobs[slot].written[dst], true);
      }
   }
   atomic_store(&u->pending_bank, true);
}

static void su_event(Super *u, const clap_event_header_t *h) {
   if (!h || h->space_id != CLAP_CORE_EVENT_SPACE_ID) return;
   const bool is_value = h->type == CLAP_EVENT_PARAM_VALUE && h->size >= sizeof(clap_event_param_value_t);
   if (is_value || (h->type == CLAP_EVENT_PARAM_MOD && h->size >= sizeof(clap_event_param_mod_t))) {
      union { clap_event_param_value_t value; clap_event_param_mod_t mod; } e;
      memcpy(&e, h, is_value ? sizeof e.value : sizeof e.mod);
      clap_id id = is_value ? e.value.param_id : e.mod.param_id;
      const int slot = su_decode(u, &id);
      if (slot < 0) return;
      if (slot != su_slot(u)) {
         if (e.value.note_id == -1 && e.value.port_index == -1 && e.value.channel == -1 && e.value.key == -1)
            su_idle_event(u, slot, (int)id, is_value ? e.value.value : e.mod.amount, !is_value);
         return;
      }
      const bool linked = su_value(u, SU_PAT_LINK) >= 0.5;
      if (id >= SU_OWN) {
         const int k = (int)(id - SU_OWN);
         if (is_value && k < SU_PARAMS && isfinite(e.value.value)) su_set_at(u, slot, k, e.value.value);
         if (!is_value && linked && (k == SU_PAT_BANK || k == SU_PAT_NUMBER)) {   /* its modulation is every track's */
            e.mod.param_id = k == SU_PAT_BANK ? P_BANK : P_NUMBER;
            for (int t = 0; t < SU_TRACKS; ++t) event_at(u->track[t], slot, &e.mod.header);
         }
         return;
      }
      if (id % SU_STRIDE == P_POLY) return;   /* POLY is the unit's own six tracks: not within one of them */
      if (is_value) e.value.param_id = id % SU_STRIDE; else e.mod.param_id = id % SU_STRIDE;
      if (!is_value && linked && is_pattern((int)(id % SU_STRIDE))) {   /* one pattern for all six: so is a track's modulation of it */
         for (int t = 0; t < SU_TRACKS; ++t) event_at(u->track[t], slot, &e.mod.header);
         return;
      }
      event_at(u->track[id / SU_STRIDE], slot, &e.value.header);
      if (is_value && id % SU_STRIDE >= P_BANK) su_pattern_sync(u);
      return;
   }
   if (h->type == CLAP_EVENT_MIDI_SYSEX && h->size >= sizeof(clap_event_midi_sysex_t)) {
      const clap_event_midi_sysex_t *e = (const void *)h;
      su_sysex_in(u, e->buffer, e->size);
      return;
   }
   int channel, key = -1;   /* key: a note's, on or off */
   bool on = false;
   if ((h->type == CLAP_EVENT_NOTE_ON || h->type == CLAP_EVENT_NOTE_OFF) && h->size >= sizeof(clap_event_note_t)) {
      const clap_event_note_t *e = (const void *)h;
      channel = e->channel;
      key = e->key;
      on = h->type == CLAP_EVENT_NOTE_ON;
   } else if (h->type == CLAP_EVENT_MIDI && h->size >= sizeof(clap_event_midi_t)) {
      const clap_event_midi_t *e = (const void *)h;
      /* CLAP transport owns the clock. A MIDI system message must not
       * latch pending kit or POLY changes between control updates. */
      if (e->data[0] >= 0xf0) return;
      channel = e->data[0] & 0x0f;
      if ((e->data[0] & 0xe0) == 0x80) { key = e->data[1] & 0x7f; on = (e->data[0] & 0xf0) == 0x90 && e->data[2] > 0; }
   } else return;
   if (channel < 0) channel = 0;
   su_follow_kit(u);
   if (key < 0) {   /* the joystick: a pitch bend right and left, controller 1 up, controller 2 down */
      const clap_event_midi_t *e = (const void *)h;
      if (h->type != CLAP_EVENT_MIDI) return;
      su_cpu_sync(u);
      su_poly_sync(u);
      if ((e->data[0] & 0xf0) == 0xe0) su_stick(u, channel, -1, (e->data[2] & 0x7f) * 2 + ((e->data[1] & 0x7f) >> 6));
      else if ((e->data[0] & 0xf0) == 0xb0 && (e->data[1] == 1 || e->data[1] == 2)) su_stick(u, channel, e->data[1] == 1 ? MT_JOY_U : MT_JOY_D, e->data[2] & 0x7f);
      else if ((e->data[0] & 0xf0) == 0xb0 && e->data[1] == 3 && channel < SU_TRACKS) {   /* controller 3 on a track's channel mutes it, 0 opens it (0x24bb50) */
         atomic_store_explicit(&u->controls[su_slot(u)].value[SU_MUTE + channel], to_bits((e->data[2] & 0x7f) != 0), memory_order_relaxed);
         atomic_store(&u->stale, true);
         if (u->host->request_callback) u->host->request_callback(u->host);
         su_cpu_sync(u);
      }
      return;
   }
   int vel = 0;
   if (on) vel = h->type == CLAP_EVENT_MIDI ? ((const clap_event_midi_t *)(const void *)h)->data[2] & 0x7f
      : (int)lrint(clamp(isfinite(((const clap_event_note_t *)(const void *)h)->velocity) ? ((const clap_event_note_t *)(const void *)h)->velocity : 0, 0, 1) * 127);
   if (on && !vel) vel = 1;   /* a note-on stays one */
   su_cpu_sync(u);
   su_poly_sync(u);
   su_note(u, channel, key, vel, M6_SRC_MIDI);
}

static void su_overdue(Super *u, unsigned again) {
   /* Overdue timers run in deadline order, then by track. */
   while (again) {
      int first = -1;
      for (int t = 0; t < SU_TRACKS; ++t)
         if ((again & (1u << t)) && (first < 0 || u->track[t]->swing_at < u->track[first]->swing_at))
            first = t;
      again &= ~(1u << first);
      seq_timer(u->track[first], false);
   }
}

/* A shorter incoming step can leave a track timer already due again.
 * At a MIDI clock the second pass follows the arpeggiators. Between
 * clocks it follows the first pass through all six tracks immediately. */
static void su_advance(Super *u, double pos, double per_frame) {
   unsigned again = 0;
   const int64_t before = u->track[0]->seq_clock;
   if (u->after_arp && (pos < (double)before - SEQ_SLACK * per_frame || pos >= (double)before + 1))
      u->after_arp = 0;   /* transport jump */
   for (int t = 0; t < SU_TRACKS; ++t)
      if (!(u->after_arp & (1u << t)) && (u->linked || !u->poly || t == u->poly_track))
         if (seq_advance(u->track[t], pos, per_frame)) again |= 1u << t;
   if (again) {
      if (u->track[0]->seq_clock != before) u->after_arp |= again;
      else su_overdue(u, again);
   }
}

/* A keyboard chord and steps can share an arpeggiator through TRIG POS.
 * KEY has already removed each step on note-off. ADD and SID retain the
 * list, including released notes, so rebuild just the keyboard part in
 * the original order. A SID chord can still be latched with no key down. */
static void su_end_arp(Super *u, int t) {
   MonoSixHost *c = &u->cpu;
   M6Arp *a = &c->arp[t];
   if (!a->sequence) return;
   M6Msg m[M6_OUT];
   su_deliver(u, m, m6_arp_quiet(c, t, m, 0));
   int keep = 0;
   if (a->mode == M6_ARP_KEY) {
      if (c->keys[t] || u->routes.live[t]) keep = a->count;
   } else {
      for (int k = 0; k < a->count; ++k) {
         if (a->steps >> k & 1) continue;
         const int8_t key = a->played[k];
         int i = keep;
         while (i && a->sorted[i-1] > key) { a->sorted[i] = a->sorted[i-1]; --i; }
         a->sorted[i] = key;
         a->played[keep++] = key;
      }
      if (a->mode == M6_ARP_SID && keep == 1 && !a->keys) keep = 0;
   }
   if (!keep) { m6_arp_reset(c, t); return; }
   a->sequence = 0;
   a->steps = 0;
   a->count = keep;
   a->pos = 0;
   a->first = 1;
   a->div = c->arp_set[a->from][t].speed;
}

/* Release the old position before any track takes the new pattern. A
 * latched SID or a partial trig can sound without any step keys left.
 * Leave a keyboard arpeggio running on its normal free clock. */
static void su_end_position(Super *u, bool stop) {
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      if (stop && s->seq_clock != SEQ_STOPPED) rec_stop(s);
      seq_stop(s);
   }
   /* Drain forwarded step notes before examining their destinations. */
   for (int t = 0; t < SU_TRACKS; ++t) {
      su_end_arp(u, t);
      su_release_idle(u, t);
   }
   u->arp_wrap = u->kit_wrap = false;
   u->after_arp = 0;
   if (!stop) u->arp_playing = false;
}

/* A CLAP transport event describes the sample at its timestamp. Integrate
 * a tempo ramp from that point, keeping the host's beat as the origin so
 * constant tempos don't accumulate roundoff one sample at a time. */
typedef struct {
   uint32_t first;
   double beat, step, bpm, inc, accel, start, end;
   bool playing, loop;
} SuRun;

static double su_beat(const SuRun *r, uint32_t sample) {
   const double n = sample - r->first;
   return r->beat + n * (r->step + (n-1) * .5 * r->accel);
}
static void su_transport(Super *u, SuRun *r, const clap_event_transport_t *tr, uint32_t sample, uint32_t frames) {
   const double unit = 1.0 / CLAP_BEATTIME_FACTOR;
   const double rate = u->track[0]->rate;
   const bool play = tr && (tr->flags & CLAP_TRANSPORT_IS_PLAYING) && (tr->flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE);
   const double beat = play ? tr->song_pos_beats * unit : 0;
   const double tolerance = SEQ_SLACK * u->last_step + unit;
   /* A host that cuts the buffer at a loop can return less than the
    * usual position tolerance behind us, even within the same clock. */
   const bool wrap = u->loop_due && beat + unit < u->expected_beat;
   const bool jump = u->timeline && play && (wrap || fabs(beat-u->expected_beat) > tolerance);
   if (u->timeline && (!play || jump)) su_end_position(u, !play);
   const clap_process_t part = {.transport = tr, .frames_count = sample ? 0 : frames};
   r->first = sample;
   for (int t = 0; t < SU_TRACKS; ++t) r->playing = process_begin(u->track[t], &part, &r->beat, &r->step);
   r->bpm = u->track[0]->tempo;
   r->inc = tr && (tr->flags & CLAP_TRANSPORT_HAS_TEMPO) && isfinite(tr->tempo_inc) ? tr->tempo_inc : 0;
   const double last = r->bpm + (frames-sample) * r->inc;
   if (!(last > 0 && last < 2.5 * rate)) r->inc = 0;
   r->accel = r->inc / (60.0 * rate);
   r->loop = play && (tr->flags & CLAP_TRANSPORT_IS_LOOP_ACTIVE) && tr->loop_start_beats < tr->loop_end_beats &&
      tr->song_pos_beats <= tr->loop_end_beats;
   if (r->loop) {
      r->start = tr->loop_start_beats * unit;
      r->end = tr->loop_end_beats * unit;
      if (r->end-r->start < r->step) r->loop = false;
   }
   u->timeline = play;
   su_follow_kit(u);
   if (atomic_load(&u->scene_fresh) || u->scene_at != u->track[0]->seq.pat)
      su_scene_sync(u);
}
static const clap_event_transport_t *su_time_event(const clap_event_header_t *h) {
   if (h && h->space_id == CLAP_CORE_EVENT_SPACE_ID && h->type == CLAP_EVENT_TRANSPORT && h->size >= sizeof(clap_event_transport_t))
      return (const void *)h;
   return NULL;
}


static clap_process_status su_process(const clap_plugin_t *p, const clap_process_t *pr) {
   Super *u = p->plugin_data;
   if (!u->active || !pr || pr->audio_outputs_count < 1) return CLAP_PROCESS_ERROR;
   for (uint32_t b = 0; b < 3 && b < pr->audio_outputs_count; ++b) {
      const clap_audio_buffer_t *o = &pr->audio_outputs[b];
      if (o->channel_count < 2 || (!o->data32 && !o->data64)) return CLAP_PROCESS_ERROR;
   }
#ifdef MT_DIAGNOSTICS
   unsigned logging = atomic_load_explicit(&u->diag.state,memory_order_acquire);
   uint64_t start = logging ? mt_diag_clock() : 0;
#endif
   su_wave_sync(u);
   su_preview_command(u);
   su_poly_sync(u);
   if (!u->linked && su_value(u, SU_PAT_LINK) >= 0.5) su_pattern_sync(u);
   const clap_input_events_t *ev = pr->in_events;
   const uint32_t count = ev && ev->size && ev->get ? ev->size(ev) : 0;
   uint32_t next = 0;
   SuRun run = {0};
   if (!pr->frames_count) su_transport(u, &run, pr->transport, 0, 0);
   for (uint32_t n = 0; n < pr->frames_count; ++n) {
      const clap_event_transport_t *change = n ? NULL : pr->transport;
#ifndef MT_VST3
      uint32_t until = next;
      for (; until < count; ++until) {
         const clap_event_header_t *h = ev->get(ev, until);
         if (h && h->time > n) break;
         const clap_event_transport_t *t = su_time_event(h);
         if (t) change = t;
      }
#endif
      if (!n || change) su_transport(u, &run, change, n, pr->frames_count);
      const bool playing = run.playing;
      const double per_frame = run.step + (n-run.first) * run.accel;
      double beat = su_beat(&run, n);
      if (run.inc) {
         const double tempo = run.bpm + (n-run.first) * run.inc;
         for (int t = 0; t < SU_TRACKS; ++t) u->track[t]->tempo = tempo;
      }
      /* Both positions are rounded to CLAP beat ticks. An exact boundary
       * must land on the same sample at any host buffer size. */
      const double edge = 1.0/CLAP_BEATTIME_FACTOR;
      if (run.loop && beat >= run.end - edge) {
         /* A loop can turn inside a buffer without another transport event. */
         su_end_position(u, false);
         beat = run.start + fmod(fmax(0, beat-run.end), run.end-run.start);
         run.beat = beat;
         run.bpm = u->track[0]->tempo;
         run.step = per_frame;
         run.first = n;
      }
      u->expected_beat = beat + per_frame;
      u->last_step = per_frame;
      u->loop_due = run.loop && u->expected_beat >= run.end - edge;
      /* shortcut: no seq_ahead here, so a PATTERN change on the very sample its step starts is late by the unit's rule;
       * give each track its own view of the events if that matters. */
      const int before = u->track[0]->seq.pat;
      /* A hit just beyond the loop belongs to a part of the song we skip. */
      if (playing && (!run.loop || beat + SEQ_LEAD * per_frame < run.end - edge))
         su_advance(u, (beat + edge) * 24.0, per_frame * 24.0);
      else if (playing && u->track[0]->seq_clock == SEQ_STOPPED)
         su_advance(u, (beat + edge) * 24.0, 0);   /* first sample with less than the normal lead left */
      /* The step and its locks lead the beat by SEQ_LEAD samples. At a wrap
       * the unit clocks the old arpeggiators before selecting the new pattern.
       * Keep its settings even if a control frame falls between these events. */
      if (before != u->track[0]->seq.pat && !u->track[0]->seq.step && !u->track[0]->seq.clock &&
          u->scene_at != u->track[0]->seq.pat) u->arp_wrap = u->kit_wrap = true;
#ifdef MT_VST3
      /* VST3 supplies one transport per block. Its parameter queues
       * and note list can be merged in order, without a lookahead pass
       * or any limit on the number of automation points in a block. */
      for (; next < count; ++next) {
         const clap_event_header_t *h = ev->get(ev, next);
         if (h && h->time > n) break;
         if (h) su_event(u, h);
      }
#else
      for (; next < until; ++next) su_event(u, ev->get(ev, next));
#endif
      /* The arpeggiators' clock: the host's MIDI clocks while it plays, after the steps of the same clock as in the unit's
         clock routine; stopped, clocks of their own at the host's tempo, since the unit's clock never stops. */
      bool tick;
      if (playing) {
         const double pos = (beat + edge) * 24.0, c = floor(pos);
         tick = !u->arp_playing || (c != u->arp_clock && !(c == u->arp_clock - 1 && u->arp_clock - pos < SEQ_SLACK * per_frame * 24.0));
         if (tick) u->arp_clock = c;
      } else {
         if (u->arp_playing) u->arp_clock = 0;
         u->arp_clock += per_frame * 24.0;
         tick = u->arp_clock >= 1 - 1e-10;   /* enough for a whole clock rounded just below one */
         if (tick) u->arp_clock = u->arp_clock < 1 ? 0 : u->arp_clock - floor(u->arp_clock);
      }
      u->arp_playing = playing;
      if (tick) {
         M6Msg m[M6_OUT];
         int k = 0;
         for (int t = 0; t < SU_TRACKS; ++t) if (u->cpu.arp[t].mode) k = m6_arp_clock(&u->cpu, t, m, k);
         su_deliver(u, m, k);
         if (!playing) for (int t = 0; t < SU_TRACKS; ++t) su_release_idle(u, t);
         if (u->arp_wrap) { u->arp_wrap = false; su_follow_kit(u); su_scene_sync(u); }
         if (u->after_arp) { su_overdue(u, u->after_arp); u->after_arp = 0; }
      }
      double x[2] = {0, 0}, y[3][2];
      if (pr->audio_inputs_count) {   /* a missing input is silence */
         const clap_audio_buffer_t *b = &pr->audio_inputs[0];
         for (uint32_t c = 0; c < 2 && c < b->channel_count; ++c)
            x[c] = b->data32 && b->data32[c] ? b->data32[c][n] : b->data64 && b->data64[c] ? b->data64[c][n] : 0;
      }
      su_frame(u, x, y);
      if (u->preview.left) su_preview_sample(u, y[0]);
      for (uint32_t b = 0; b < 3 && b < pr->audio_outputs_count; ++b) {
         clap_audio_buffer_t *o = &pr->audio_outputs[b];
         for (int c = 0; c < 2; ++c)
            if (o->data32) o->data32[c][n] = (float)y[b][c]; else o->data64[c][n] = y[b][c];
      }
   }
   for (; next < count; ++next) su_event(u, ev->get(ev, next));
   for (int t = 0; t < SU_TRACKS; ++t) {
      /* Publish the rhythm position once per buffer. A SID chord can keep running after key-up,
       * and a held key can play with the transport stopped. Neither the host nor sounding tells us the step. */
      const M6Arp *a = &u->cpu.arp[t];
      const bool running = a->count && a->from == u->cpu.pattern && !(a->waiting && (a->trigs & 1))
         && !(a->mode == M6_ARP_SID && a->count == 1 && !a->first);
      atomic_store_explicit(&u->track[t]->ui.arp_step, running ? a->rhythm_step - 1 : -1, memory_order_relaxed);
      const uint64_t notes = u->poly && t == u->poly_track ? su_poly_notes(u) : 0;
      atomic_store_explicit(&u->track[t]->ui.poly_notes, notes, memory_order_relaxed);
#ifndef MT_VST3
      ui_flush(u->track[t], pr->out_events);
#endif
   }
#ifndef MT_VST3
   su_ui_flush(u, pr->out_events);
#endif
   const uint32_t answer = atomic_load_explicit(&u->sx_out_size, memory_order_acquire);
   if (answer && pr->out_events && pr->out_events->try_push) {   /* a dump that was asked for: the host copies it */
      const clap_event_midi_sysex_t e = {{sizeof e, pr->frames_count ? pr->frames_count - 1 : 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI_SYSEX, 0}, 0, u->sx_out, answer};
      pr->out_events->try_push(pr->out_events, &e.header);
      atomic_store_explicit(&u->sx_out_size, 0, memory_order_release);
   }
   for (uint32_t b = 0; b < pr->audio_outputs_count; ++b) pr->audio_outputs[b].constant_mask = 0;
#ifdef MT_DIAGNOSTICS
   if (logging) mt_timing_block(&u->diag,pr,logging,start,u->track[0]->rate,count,run.playing,
                                atomic_load_explicit(&u->preview.offline,memory_order_relaxed));
#endif
   return CLAP_PROCESS_CONTINUE;
}

/* ---- ports: the unit's input A/B and its outputs A/B, C/D, E/F ----------------- */

static uint32_t su_ports_count(const clap_plugin_t *p, bool input) { (void)p; return input ? 1 : 3; }
static bool su_ports_get(const clap_plugin_t *p, uint32_t i, bool input, clap_audio_port_info_t *port) {
   static const char *const out[3] = {"Out A/B", "Out C/D", "Out E/F"};
   if (i >= su_ports_count(p, input) || !port) return false;
   memset(port, 0, sizeof *port);
   port->id = i;
   snprintf(port->name, sizeof port->name, "%s", input ? "In A/B" : out[i]);
   port->flags = (i ? 0 : CLAP_AUDIO_PORT_IS_MAIN) | CLAP_AUDIO_PORT_SUPPORTS_64BITS | CLAP_AUDIO_PORT_REQUIRES_COMMON_SAMPLE_SIZE;
   port->channel_count = 2;
   port->port_type = CLAP_PORT_STEREO;
   port->in_place_pair = CLAP_INVALID_ID;
   return true;
}
static const clap_plugin_audio_ports_t su_ports = {su_ports_count, su_ports_get};

/* ---- parameters ---------------------------------------------------------------- */

enum { SU_LANES = SU_TRACKS * NPARAM + SU_PARAMS };
_Static_assert(SU_OWN + SU_PARAMS <= SU_ALT, "the two automation ranges must not overlap");
static uint32_t su_params_count(const clap_plugin_t *p) { (void)p; return 2 * SU_LANES; }
static bool su_prefix(char *text, size_t cap, const char *prefix) {
   const size_t n = strlen(text), k = strlen(prefix);
   if (n + k >= cap) return false;
   memmove(text + k, text, n + 1);
   memcpy(text, prefix, k);
   return true;
}
static bool su_params_info(const clap_plugin_t *p, uint32_t i, clap_param_info_t *pi) {
   const Super *u = p->plugin_data;
   if (i >= su_params_count(p) || !pi) return false;
   const int offset = i >= SU_LANES ? SU_ALT : 0;
   const int slot = atomic_load(&u->primary) ^ (offset != 0);
   i %= SU_LANES;
   char prefix[32];
   if (i < SU_TRACKS * NPARAM) {
      const int t = (int)i / NPARAM, id = (int)i % NPARAM;
      if (!knobs_info(&u->track[t]->knobs[slot], (uint32_t)id, pi)) return false;
      pi->id = (clap_id)(offset + t * SU_STRIDE + id);
      /* A machine change can reveal an unused SYN knob while audio
       * runs. Keep its automation and modulation capabilities stable. */
      if (id < P_AMP && (pi->flags & CLAP_PARAM_IS_HIDDEN))
         pi->flags |= CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_REQUIRES_PROCESS | CLAP_PARAM_IS_MODULATABLE;
      if (id == P_POLY) pi->flags = CLAP_PARAM_IS_HIDDEN;
      snprintf(prefix, sizeof prefix, "%d %s", t + 1, slot ? "Extended " : "");
      if (!su_prefix(pi->name, sizeof pi->name, prefix)) return false;
      snprintf(prefix, sizeof prefix, "%s/TRACK %d/", slot ? "Extended" : "Normal", t + 1);
      return su_prefix(pi->module, sizeof pi->module, prefix);
   }
   const int k = (int)i - SU_TRACKS * NPARAM, f = k % SU_PER;
   memset(pi, 0, sizeof *pi);
   pi->id = (clap_id)(offset + SU_OWN + k);
   pi->max_value = su_hi(k);
   pi->default_value = k == SU_SWING && wide_knobs(&u->track[0]->knobs[slot]) ? 15 : su_def(k);
   /* all automatable, MACHINE and EDIT TRACK too: Bitwig lists no parameter that is not, and they have no other control yet */
   pi->flags = CLAP_PARAM_IS_STEPPED | CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_REQUIRES_PROCESS | (su_hi(k) > 1 && !su_number(k) ? CLAP_PARAM_IS_ENUM : 0)
             | (k == SU_PAT_BANK || k == SU_PAT_NUMBER ? CLAP_PARAM_IS_MODULATABLE : 0);
   if (k >= SU_ARP) {
      static const char *const which[SU_ARP_PER] = {"MODE", "SPD", "PLAY", "OJMP", "RNGE", "LEN", "TRIG AMP", "TRIG FILT", "TRIG LFO"};
      snprintf(pi->name, sizeof pi->name, "%d ARP %s", (k - SU_ARP) / SU_ARP_PER + 1, which[su_arp(k)]);
      snprintf(pi->module, sizeof pi->module, "TRACK %d/ARP", (k - SU_ARP) / SU_ARP_PER + 1);
   } else if (k == SU_SWING) {
      snprintf(pi->name, sizeof pi->name, "SWING");
      snprintf(pi->module, sizeof pi->module, "SUPER/PATTERN");
   } else if (k >= SU_JOY) {
      static const char *const which[3] = {"PAGE", "DEST", "ADD"};
      const int j = su_joy(k), t = (k - SU_JOY) / SU_JOY_PER + 1;
      if (j >= SU_JOY_MIRR) snprintf(pi->name, sizeof pi->name, "%d JOY MIRR %s", t, j == SU_JOY_MIRR ? "R/L" : "U/D");
      else snprintf(pi->name, sizeof pi->name, "%d JOY %c %d %s", t, "RLUD"[j / 6], j / 3 % 2 + 1, which[j % 3]);
      snprintf(pi->module, sizeof pi->module, "TRACK %d/ASSIGN", t);
   } else if (k >= SU_ROUTING) {
      snprintf(pi->name, sizeof pi->name, "%s", su_own[k - SU_ROUTING]);
      snprintf(pi->module, sizeof pi->module, k >= SU_TR_TRACK ? "TRACK %d/TRANSPOSE" : k >= SU_PAT_BANK ? "SUPER/PATTERN" : k >= SU_MUTE ? "TRACK %d" : k >= SU_PORTA ? "TRACK %d/TRIG" : k >= SU_TRIG_POS ? "TRACK %d/ROUTING" : k >= SU_MULTI_CH && k < SU_POLY ? "SUPER/MULTI TRIG" : "SUPER",
               (k >= SU_TR_TRACK ? k - SU_TR_TRACK : k - SU_TRIG_POS) % SU_TRACKS + 1);
   } else {
      snprintf(pi->name, sizeof pi->name, "%d %s", k / SU_PER + 1, su_per[f]);
      snprintf(pi->module, sizeof pi->module, "TRACK %d/ROUTING", k / SU_PER + 1);
   }
   return su_prefix(pi->module, sizeof pi->module, slot ? "Extended/" : "Normal/") &&
          (!slot || su_prefix(pi->name, sizeof pi->name, "Extended "));
}
static bool su_params_get(const clap_plugin_t *p, clap_id id, double *v) {
   const Super *u = p->plugin_data;
   if (!v) return false;
   const int slot = su_decode(u, &id);
   if (slot < 0) return false;
   *v = id >= SU_OWN ? su_at(u, slot, (int)(id - SU_OWN))
                     : knob_at(&u->track[id / SU_STRIDE]->knobs[slot], id % SU_STRIDE);
   return true;
}
static const char *su_name(int k, int v) {
   if (k == SU_ROUTING) return su_routing[v];
   static const char *const number[17] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};
   static const char *const mode[4] = {"OFF", "KEY", "SID", "ADD"}, *const play[5] = {"TRUE", "UP", "DOWN", "CYCLE", "RND"};
   if (su_arp(k) == A_MODE) return mode[v];
   if (su_arp(k) == A_PLAY) return play[v];
   if (su_arp(k) >= A_TRIG) return v ? "ON" : "OFF";
   static const char *const page[9] = {"PTCH", "SYN", "AMP", "FILT", "EFX", "LFO1", "LFO2", "LFO3", "MIDI"};
   if (su_joy(k) >= SU_JOY_MIRR) return v ? "ON" : "OFF";
   if (su_joy(k) >= 0) return su_joy(k) % 3 ? number[v + 1] : page[v];
   static const char *const scale[4] = {"---", "FIX", "MAJ", "MIN"}, *const key[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
   if (k >= SU_TR_KEY) return key[v];
   if (k >= SU_TR_SCALE) return scale[v];
   static const char *const bank[8] = {"A", "B", "C", "D", "E", "F", "G", "H"};
   if (k == SU_PAT_BANK) return bank[v];
   if (k == SU_PAT_NUMBER) return number[v + 1];
   if (k == SU_PAT_NOW) return v ? "NOW" : "AT END";
   if (k == SU_PAT_LINK) return v ? "ALL TRACKS" : "PER TRACK";
   if (k >= SU_LEGATO) return v ? "ON" : "OFF";
   if (k >= SU_PORTA) return v ? "ALWAYS" : "ONLY LEGATO";
   if (k == SU_AUTO || k == SU_MULTI_CH || k >= SU_TRIG_POS) return number[v];
   if (k == SU_EDIT || k == SU_SPLIT_TRACK) return number[v + 1];
   if (k == SU_MULTI_MODE) return v ? "SPLIT KEY" : "ALL TRK";
   if (k == SU_POLY) return v ? "ON" : "OFF";
   return k % SU_PER == SU_MACHINE ? machines[v].name + strlen("Mono Track ") : k % SU_PER == SU_INPUT ? su_input[v] : v ? "ON" : "OFF";
}
/* One MIDI clock is 1/96 of a whole note. Keep unusual clock counts exact. */
static void su_clock_text(const Plugin *s, int clocks, char *out, size_t cap) {
   if (!clocks) { snprintf(out, cap, "instant"); return; }
   note_text(knobs(s), clocks / 96.0, false, out, cap);
   if (!strncmp(out, "\u2248", 3)) {
      int d = 96;
      while (clocks % d || 96 % d) --d;
      snprintf(out, cap, "%d/%d", clocks / d, 96 / d);
   }
}
static void su_key_text(int n, char *out, size_t cap) {
   static const char *const key[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
   snprintf(out, cap, "%s%d", key[n % 12], n / 12 - 1);
}
static MuKind su_units(const Super *u, int slot, int k, int32_t *side) {
   static const MuKind env[4] = {MU_ATK, MU_MFALL, MU_MSUS, MU_MFALL};
   if (k >= SU_MENV && k < SU_MENV + 4) return env[k - SU_MENV];
   const int j = su_joy(k);
   if (j >= 0 && j < SU_JOY_MIRR && j % 3 == 2 && lrint(su_at(u, slot, k - 2)) == 0) {
      *side = knob_word(su_at(u, slot, k - 1));
      return MU_ADD;
   }
   return MU_NONE;
}
static int su_number_value(const Super *u, int slot, int k, int n) {
   if (wide_knobs(&u->track[0]->knobs[slot])) {
      if (su_arp(k) == A_LEN) return xr_arp_len(n);
      if (su_arp(k) == A_SPD) return xr_clocks(n);
      if (k == SU_SWING) return 20 + 2*n;
   }
   return n + (k == SU_SWING ? 50 : su_plus1(k));
}
static double su_arp_index(const Super *u, int slot, int k, double x) {
   const int hi = (int)su_hi(k);
   if (!isfinite(x) || x < 1 || x > su_number_value(u, slot, k, hi)) return -1;
   int best = 0;
   for (int i = 1; i <= hi; ++i)
      if (fabs(x - su_number_value(u, slot, k, i)) < fabs(x - su_number_value(u, slot, k, best))) best = i;
   return best;
}
static int su_clocks(const Super *u, int slot, int k) {
   return su_arp(k) == A_LEN ? su_number_value(u, slot, k - A_LEN + A_SPD, (int)lrint(su_at(u, slot, k - A_LEN + A_SPD))) : 1;
}
static void su_detail(const Super *u, int slot, int k, int n, char *out, size_t cap) {
   int32_t side = 0;
   const MuKind kind = su_units(u, slot, k, &side);
   if (kind) mu_text(kind, mu_scaled(wide_knobs(&u->track[0]->knobs[slot]),kind, n << 16, side), out, cap);
   else if (k == SU_SPLIT_KEY) su_key_text(n, out, cap);
   else if (su_arp(k) == A_SPD || su_arp(k) == A_LEN) su_clock_text(u->track[0], su_number_value(u, slot, k, n) * su_clocks(u, slot, k), out, cap);
   else if (su_arp(k) == A_RNGE) snprintf(out, cap, "%d oct", n + 1);
}
static bool su_params_to_text(const clap_plugin_t *p, clap_id id, double v, char *out, uint32_t cap) {
   const Super *u = p->plugin_data;
   const int slot = su_decode(u, &id);
   if (slot < 0) return false;
   if (!out || !cap) return false;
   if (id < SU_OWN) return knobs_to_text(&u->track[id / SU_STRIDE]->knobs[slot], id % SU_STRIDE, v, out, cap);
   const int k = (int)(id - SU_OWN);
   if (k >= SU_PARAMS || !isfinite(v)) return false;
   if (k == SU_SWING) snprintf(out, cap, "%d%%", su_number_value(u, slot, k, (int)lrint(clamp(v, 0, su_hi(k)))));
   else if (su_number(k)) {
      const int n = (int)lrint(clamp(v, 0, su_hi(k)));
      char detail[64] = "", number[16];
      if (!mt_ui_precise_hidden()) su_detail(u, slot, k, n, detail, sizeof detail);
      if (su_signed(k)) snprintf(number, sizeof number, "%+d", n - 64);
      else snprintf(number, sizeof number, "%d", su_number_value(u, slot, k, n));
      if (*detail) snprintf(out, cap, "%s (%s)", number, detail);
      else snprintf(out, cap, "%s", number);
   } else snprintf(out, cap, "%s", su_name(k, (int)lrint(clamp(v, 0, su_hi(k)))));
   return true;
}
static bool su_params_from_text(const clap_plugin_t *p, clap_id id, const char *text, double *v) {
   const Super *u = p->plugin_data;
   const clap_id original = id;
   const int slot = su_decode(u, &id);
   if (slot < 0) return false;
   if (!text || !v) return false;
   if (id < SU_OWN) return knobs_from_text(&u->track[id / SU_STRIDE]->knobs[slot], id % SU_STRIDE, text, v);
   const int k = (int)(id - SU_OWN);
   if (k >= SU_PARAMS) return false;
   while (*text == ' ') ++text;
   if (su_number(k)) {
      int32_t side = 0;
      const MuKind kind = su_units(u, slot, k, &side);
      if (kind && mu_typed_mode(wide_knobs(&u->track[0]->knobs[slot]),kind, text, side, v)) { *v = round(*v); return true; }
      if (k == SU_SPLIT_KEY && isalpha((unsigned char)*text)) {
         for (int i = 0; i <= 127; ++i) {
            char note[12];
            su_key_text(i, note, sizeof note);
            if (!strcasecmp(note, text)) { *v = i; return true; }
         }
         return false;
      }
      double whole;
      if ((su_arp(k) == A_SPD || su_arp(k) == A_LEN) && cycle_typed(&u->track[0]->knobs[slot], text, &whole)) {
         const double n = su_arp_index(u, slot, k, round(whole * 96 / su_clocks(u, slot, k)));
         if (!(n >= 0 && n <= su_hi(k))) return false;
         *v = n;
         return true;
      }
      char *end;
      double x = strtod(text, &end);
      if (end == text || !isfinite(x)) return false;
      while (*end == ' ') ++end;
      if (k == SU_SWING && *end == '%') ++end;
      if (k >= SU_TR && k < SU_TR_SCALE) {
         if (!strcasecmp(end, "st")) end += 2;
         else if (!strcasecmp(end, "oct")) { x *= 12; end += 3; }
      }
      if (su_arp(k) == A_RNGE && !strcasecmp(end, "oct")) end += 3;
      if (k == SU_SWING && wide_knobs(&u->track[0]->knobs[slot])) x = (x - 20) / 2;
      else if (su_arp(k) == A_SPD || su_arp(k) == A_LEN) x = su_arp_index(u, slot, k, x);
      else x += su_signed(k) ? 64 : k == SU_SWING ? -50 : su_plus1(k) ? -1 : 0;
      if (x < 0 || x > su_hi(k)) return false;
      /* Accept the full display string, but never silently take the numeric prefix of a typo. */
      while (*end == ' ') ++end;
      if (*end) {
         char display[CLAP_NAME_SIZE];
         if (*end != '(' || !su_params_to_text(p, original, x, display, sizeof display) || strcasecmp(display, text)) return false;
      }
      *v = lrint(x);
      return true;
   }
   for (int i = 0; i <= (int)su_hi(k); ++i)
      if (!strcasecmp(text, su_name(k, i))) { *v = i; return true; }
   /* JOY DEST has a stable number in the host and a name on the current page in the editor. */
   const int j = su_joy(k);
   if (j >= 0 && j < SU_JOY_MIRR && j % 3 == 1 && strcmp(text, "-")) {
      const int m = u->track[(k - SU_JOY) / SU_JOY_PER]->knobs[slot].machine;
      const int page = (int)lrint(su_at(u, slot, k - 1));
      for (int i = 0; i < 8; ++i)
         if (!strcasecmp(text, dest_name(m, page, i))) { *v = i; return true; }
   }
   return false;
}
static void su_params_flush(const clap_plugin_t *p, const clap_input_events_t *in, const clap_output_events_t *out) {
   Super *u = p->plugin_data;
   const uint32_t n = in && in->size && in->get ? in->size(in) : 0;
   for (uint32_t i = 0; i < n; ++i) {
      const clap_event_header_t *h = in->get(in, i);
      if (h && (h->type == CLAP_EVENT_PARAM_VALUE || h->type == CLAP_EVENT_PARAM_MOD)) su_event(u, h);
   }
   su_pattern_sync(u);
   for (int t = 0; t < SU_TRACKS; ++t) {
      seq_pattern(u->track[t]);
      ui_flush(u->track[t], out);
   }
   su_follow_kit(u);
   su_scene_sync(u);
   su_joy_sync_all(u);
   su_ui_flush(u, out);
}
#ifdef MT_VST3
/* Only the controller thread can call the VST3 component handler. Do
 * not run the audio side of params.flush from that thread. */
void mt_vst3_edits(const clap_plugin_t *p, const clap_output_events_t *out) {
   Super *u = p->plugin_data;
   for (int t = 0; t < SU_TRACKS; ++t) ui_flush(u->track[t], out);
   su_ui_flush(u, out);
}
#ifndef MT_CHECK
/* Finish interrupted VST3 edits while their IDs still refer to the
 * original range. The rebuilt view would end them on the new bank. */
static void su_finish_edits(Super *u) {
   if (!u->gui) return;
   const int slot = su_slot(u);
   for (int t = 0; t < SU_TRACKS; ++t) {
      MtKnobs *v = &u->track[t]->knobs[slot];
      for (int i = 0; i < NPARAM; ++i)
         if (v->ui_open[i]) atomic_fetch_and(&v->ui_flag[i], (uint8_t)~UI_WANT);
   }
   SuControls *c = &u->controls[slot];
   for (int i = 0; i < SU_PARAMS; ++i) if (c->own_open[i]) {
      atomic_fetch_and(&c->own_flag[i], (uint8_t)~UI_WANT);
      atomic_store(&c->own_any,true);
   }
   mt_vst3_boundary(u->host);
}
#endif
#endif
static const clap_plugin_params_t su_params = {su_params_count, su_params_info, su_params_get, su_params_to_text, su_params_from_text, su_params_flush};

/* ---- state: "MTSU", a version, SUPER's own parameters, then each track's state behind its length. Version 1 (Mono Track
 * 0.24.0) has no AUTO TRACK CH and loads with it off, as it played; version 2 (Mono Super 0.1.0) has it and nothing after it,
 * and loads with MULTI TRIG CH off, as it played, and the rest as a new kit; version 3 (0.2.0, 0.3.0) lacks KIT > TRIG and
 * loads with a new kit's (PORTAMENTO ALWAYS, every legato trig on); version 4 (0.4.0) lacks the mutes; version 5 (0.5.0) lacks SUPER's
 * pattern and loads with PATTERNS at PER TRACK, each track's patterns its own as they played; version 6 (0.6.0) lacks
 * TRANSPOSE; version 7 has all: behind the parameters come the patterns' own settings, a record's size (which later
 * versions may make longer) and 128 records of TRANSPOSE's PAT, six TRACK, six SCALE, six KEY. Version 8 adds KIT
 * ASSIGN's joystick to the parameters; a version 7 loads with the bend as it played (each track's BEND its range) and
 * the two controllers moving nothing. Version 9 adds SWING and makes a pattern's record longer: the swing amount and
 * the six tracks' swing masks (a version 8 loads with no swing and the masks on every second step, as a cleared
 * pattern has them). Version 10 adds the six tracks' slide masks to the record (a version 9 loads with none). Version
 * 11 adds the arpeggiators: 54 parameters, and in the record their settings and rhythm tracks; the record's size is two
 * bytes from here on. A version 10 loads with every arpeggiator off. Version 12 adds the kit memory behind the tracks:
 * the number of the kit being played and how many kits follow, the image the parameters came from, then each kit that
 * was saved or received behind its number; an image is packed as a SysEx dump packs it, behind its packed size (two
 * bytes). A version 11 loads with no kit in the memory. Version 13 adds, behind the kits, each pattern's kit (128
 * bytes, 0xff none), then how many patterns' images follow and each image a pattern was received as, behind its number
 * and packed size. A version 12 loads with no pattern naming a kit. Version 14 (Mono Super 0.24.0) adds, behind the
 * patterns' images, how many of the user's DigiPRO waveforms follow and each one's place, name of four and 6132 bytes.
 * Version 15 (0.27.0) keeps the wave count, then marks a chorus-only project with flag 1 after the waves.
 * Version 16 (0.28.0) adds the full range mode, slower pattern speeds, tracking and 48 more steps per arpeggiator.
 * Version 17 (0.29.0) stores both ranges, including the original automation lane assignment.
 * Keep earlier formats until a second set of controls is used.
 * Versions through 14 always restore the original ranges. A state before version 4 was made
 * when a key let go retrigged the key held under it; from 0.4.0 that key sounds on with no trig, as on the unit. ------ */

typedef struct { uint8_t *at; uint64_t left; } SuBytes;
static int64_t su_write(const clap_ostream_t *st, const void *b, uint64_t size) {
   SuBytes *m = st->ctx;
   if (size > m->left) return -1;
   memcpy(m->at, b, size);
   m->at += size;
   m->left -= size;
   return (int64_t)size;
}
#define SU_HEAD (8 + 8 * SU_PARAMS)
/* A step or track paste can bring a different position in the same list
 * entry, even when the visible lock stays put. Each range owns its locks.
 * Store only rows that differ from the original SysEx image, in the
 * variable-length part of the pattern record that older versions skip.
 * No extra bytes for a project that still uses the original positions. */
enum {
   SU_LIST_HEADER = 4, SU_LIST_ROW = 1 + UI_STEPS,
   SU_CHORD_HEADER = 5, SU_CHORD_ROW = 3 + UI_CHORD_MAX - UI_CHORD,
   SU_MAX_RECORD = SU_RECORD + SU_LIST_HEADER + 2 * SU_LIST_ROWS * SU_LIST_ROW
                   + SU_CHORD_HEADER + SU_TRACKS * UI_STEPS * SU_CHORD_ROW
};
_Static_assert(2*SU_LIST_ROWS <= 255 && SU_MAX_RECORD <= 65535, "list rows fit the pattern record");

static int su_save_lists(const Super *u, int k, uint8_t *out, int room) {
   const uint8_t *slot[SU_LIST_ROWS];
   su_list_slots(u->pat_raw[k], slot);
   int count = 0;
   for (int j = 0; j < (u->other ? 2 : 1)*SU_LIST_ROWS; ++j) {
      const int i = j % SU_LIST_ROWS, t = i/SU_LISTS, l = i%SU_LISTS/5, f = i%5;
      const uint8_t *saved = j < SU_LIST_ROWS ? NULL : u->other->list_byte[t][k][l][f];
      const _Atomic uint8_t *row = u->track[t]->list_byte[k][l][f];
      uint8_t pos[UI_STEPS];
      bool differs = false;
      for (int st = 0; st < UI_STEPS; ++st) {
         pos[st] = saved ? saved[st] : atomic_load_explicit(row+st, memory_order_relaxed);
         differs |= pos[st] != su_position(slot[i], st);
      }
      if (!differs) continue;
      if (out) {
         if (count >= room) return -1;
         uint8_t *at = out + SU_LIST_HEADER + count*SU_LIST_ROW;
         *at = (uint8_t)j;
         memcpy(at+1, pos, sizeof pos);
      }
      ++count;
   }
   /* Keep the old padding on empty rows. With no LF1 rows a chord
    * extension can reuse these four bytes. */
   if (out) { memcpy(out, "LF1", 3); out[3] = (uint8_t)count; }
   return count;
}

/* Validate all row lengths and IDs before applying any part of the state.
 * Records with unknown extensions retain the original forward compatibility. */
static bool su_check_lists(const uint8_t *record, uint64_t size, bool both) {
   if (size < SU_RECORD + SU_LIST_HEADER || memcmp(record + SU_RECORD, "LF1", 3)) return true;
   const int count = record[SU_RECORD+3];
   if (size < (uint64_t)(SU_RECORD + SU_LIST_HEADER + count*SU_LIST_ROW)) return false;
   int last = -1;
   for (int n = 0; n < count; ++n) {
      const uint8_t *at = record + SU_RECORD + SU_LIST_HEADER + n*SU_LIST_ROW;
      if (*at <= last || *at >= (both ? 2 : 1)*SU_LIST_ROWS) return false;
      last = *at;
      for (int i = 1; i <= UI_STEPS; ++i) if (at[i] > 127) return false;
   }
   return true;
}
static void su_restore_lists(Super *u, int k, const uint8_t *record, uint64_t size) {
   su_empty_slots(u, k, u->pat_raw[k]);
   su_list_bytes(u, k);
   if (u->other)
      for (int t = 0; t < SU_TRACKS; ++t) for (int l = 0; l < 3; ++l) for (int j = 0; j < 5; ++j)
         for (int st = 0; st < UI_STEPS; ++st)
            u->other->list_byte[t][k][l][j][st] = atomic_load_explicit(&u->track[t]->list_byte[k][l][j][st], memory_order_relaxed);
   if (size < SU_RECORD + SU_LIST_HEADER || memcmp(record + SU_RECORD, "LF1", 3)) return;
   for (int n = 0; n < record[SU_RECORD+3]; ++n) {
      const uint8_t *at = record + SU_RECORD + SU_LIST_HEADER + n*SU_LIST_ROW;
      const int i = *at % SU_LIST_ROWS, t = i/SU_LISTS, l = i%SU_LISTS/5, f = i%5;
      if (*at >= SU_LIST_ROWS) memcpy(u->other->list_byte[t][k][l][f], at+1, UI_STEPS);
      else for (int st = 0; st < UI_STEPS; ++st)
         atomic_store_explicit(&u->track[t]->list_byte[k][l][f][st], at[st+1], memory_order_relaxed);
   }
}
/* The short note prefix lives in each track's v11 pattern. The original
 * SysEx image already carries longer chords. A step, page or track paste
 * can put such a chord elsewhere. Record only those differences after
 * the optional LF1 rows, including a return to just the first five. */
static int su_save_chords(const Super *u, int k, uint8_t *out, int room) {
   int rows = 0, pos = SU_CHORD_HEADER;
   uint8_t now[UI_CHORD_MAX], old[UI_CHORD_MAX];
   for (int t = 0; t < SU_TRACKS; ++t) {
      const MtPattern *q = &u->track[t]->ui.pat[k];
      if (!u->pat_raw[k] && !atomic_load_explicit(&q->tails, memory_order_relaxed)) continue;
      for (int st = 0; st < UI_STEPS; ++st) {
         const int n = mt_ui_chord(q, st, now);
         if (n < UI_CHORD) continue;
         const int was = su_image_chord(u->pat_raw[k], t, st, old);
         const bool same = was >= UI_CHORD && !memcmp(now, old, UI_CHORD);
         if (n == UI_CHORD && (!same || was == n)) continue;
         if (same && n == was && !memcmp(now, old, (size_t)n)) continue;
         const int tail = n-UI_CHORD;
         if (out) {
            if (pos+3+tail > room) return -1;
            out[pos] = (uint8_t)t;
            out[pos+1] = (uint8_t)st;
            out[pos+2] = (uint8_t)tail;
            memcpy(out+pos+3, now+UI_CHORD, (size_t)tail);
         }
         ++rows;
         pos += 3+tail;
      }
   }
   if (out && rows) {
      memcpy(out, "CH1", 3);
      out[3] = (uint8_t)rows;
      out[4] = (uint8_t)(rows >> 8);
   }
   return rows ? pos : 0;
}
/* Before loading, check each extension against the first five notes in
 * the track's own record. With u, recover long chords in older projects too. */
static bool su_read_chords(Super *u, int k, const uint8_t *r, uint64_t size,
                           const uint8_t *prefix[SU_TRACKS][UI_PATTERNS]) {
   uint8_t notes[UI_CHORD_MAX], old[UI_CHORD_MAX];
   if (u && u->pat_raw[k])
      for (int t = 0; t < SU_TRACKS; ++t) {
         MtPattern *q = &u->track[t]->ui.pat[k];
         for (int st = 0; st < UI_STEPS; ++st) {
            if (mt_ui_chord(q, st, notes) != UI_CHORD) continue;
            const int n = su_image_chord(u->pat_raw[k], t, st, old);
            if (n > UI_CHORD && !memcmp(notes, old, UI_CHORD) && !mt_ui_set_chord(q, st, old, n)) return false;
         }
      }
   uint64_t pos = SU_RECORD;
   if (size >= pos + SU_LIST_HEADER && !memcmp(r+pos, "LF1", 3))
      pos += SU_LIST_HEADER + r[pos+3]*SU_LIST_ROW;
   if (size < pos+3 || memcmp(r+pos, "CH1", 3)) return true;
   if (size < pos + SU_CHORD_HEADER) return false;
   int count = r[pos+3] | r[pos+4] << 8, prev = -1;
   pos += SU_CHORD_HEADER;
   while (count-- > 0) {
      if (size < pos+3) return false;
      const int t = r[pos++], st = r[pos++], n = r[pos++];
      if (t >= SU_TRACKS || st >= UI_STEPS || t*UI_STEPS+st <= prev ||
          n > UI_CHORD_MAX-UI_CHORD || size < pos+n) return false;
      prev = t*UI_STEPS+st;
      for (int i = 0; i < n; ++i) if (r[pos+i] > 127) return false;
      if (!u) {
         const uint8_t *first = prefix[t][k];
         if (!first) return false;
         for (int i = 0; i < UI_CHORD; ++i) if (first[st*UI_CHORD+i] > 127) return false;
      } else {
         MtPattern *q = &u->track[t]->ui.pat[k];
         mt_ui_chord(q, st, notes);
         memcpy(notes+UI_CHORD, r+pos, (size_t)n);
         if (!mt_ui_set_chord(q, st, notes, UI_CHORD+n)) return false;
      }
      pos += n;
   }
   return true;
}
/* v16 keeps extended arpeggio steps and tracking amounts separately from
 * the hardware records. Retain them even while the menu switch is off. */
enum { SU_EXTRA = SU_TRACKS*4 + UI_PATTERNS*SU_TRACKS*48 };
static bool su_extra(const Super *u) {
   for (int t = 0; t < SU_TRACKS; ++t) {
      for (int j = 0; j < 2; ++j) if (atomic_load(&u->tracking[t][j]) != 100) return true;
      for (int k = 0; k < UI_PATTERNS; ++k) {
         if (pat_speed(&u->track[t]->ui.pat[k]) > 3) return true;
         for (int i = 16; i < 64; ++i) if (atomic_load(&u->rhythm[k][t][i]) != 64) return true;
      }
   }
   return false;
}
static bool su_save_extra(const Super *u, const clap_ostream_t *st) {
   uint8_t bytes[SU_EXTRA];
   int n = 0;
   for (int t = 0; t < SU_TRACKS; ++t) for (int j = 0; j < 2; ++j) {
      const int v = atomic_load(&u->tracking[t][j]) + 100;
      bytes[n++] = (uint8_t)v;
      bytes[n++] = (uint8_t)(v >> 8);
   }
   for (int k = 0; k < UI_PATTERNS; ++k) for (int t = 0; t < SU_TRACKS; ++t)
      for (int j = 16; j < 64; ++j) bytes[n++] = (uint8_t)atomic_load(&u->rhythm[k][t][j]);
   return put(st,bytes,sizeof bytes);
}
static bool su_extra_ok(const uint8_t *b) {
   for (int i = 0; i < SU_TRACKS*4; i += 2) if (b[i]+256*b[i+1] > 300) return false;
   for (int i = SU_TRACKS*4; i < SU_EXTRA; ++i) if (b[i] > 127 && b[i] != 255) return false;
   return true;
}
static void su_restore_extra(Super *u,const uint8_t *b) {
   int n = 0;
   for (int t = 0; t < SU_TRACKS; ++t) for (int j = 0; j < 2; ++j) {
      atomic_store(&u->tracking[t][j], b ? b[n]+256*b[n+1]-100 : 100);
      n += 2;
   }
   for (int k = 0; k < UI_PATTERNS; ++k) for (int t = 0; t < SU_TRACKS; ++t)
      for (int j = 16; j < 64; ++j) atomic_store(&u->rhythm[k][t][j], b ? (int8_t)b[n++] : 64);
}
#include "mono_range_convert.h"
/* v17 adds the other mode before the v16 suffix. A step mask per pattern
 * keeps an empty lock set small. Host modulation is live input, never a
 * parameter value. Store doubles at exactly the precision the host sent. */
enum {
   SU_OTHER_HEAD = 2 + MX_KIT_SIZE + 8*SU_LANES + UI_PATTERNS*SU_SCENE,
   SU_OTHER_MAX = SU_OTHER_HEAD + SU_TRACKS*UI_PATTERNS*(1 + 8 + MT_STEPS*MT_LOCKS)
};
_Static_assert(MT_STEPS == 64, "one mask bit per step");
static void su_write64(uint8_t *at, uint64_t value) {
   for (int b = 0; b < 8; ++b) at[b] = (uint8_t)(value >> (8*b));
}
static uint64_t su_read64(const uint8_t *at) {
   uint64_t value = 0;
   for (int b = 0; b < 8; ++b) value |= (uint64_t)at[b] << (8*b);
   return value;
}
static bool su_save_other(const Super *u, const clap_ostream_t *st) {
   uint8_t *buf = malloc(SU_OTHER_MAX), *at = buf;
   if (!buf) return false;
   const SuOther *other = u->other;
   const int slot = !su_slot(u);
   *at++ = atomic_load(&u->primary);
   *at++ = other->kit;
   memcpy(at, other->image, MX_KIT_SIZE);
   su_env_save(u, slot, at);
   at += MX_KIT_SIZE;
   for (int k = 0; k < SU_PARAMS; ++k, at += 8) su_write64(at, atomic_load(&u->controls[slot].value[k]));
   for (int t = 0; t < SU_TRACKS; ++t)
      for (int id = 0; id < NPARAM; ++id, at += 8) su_write64(at, atomic_load(&u->track[t]->knobs[slot].value[id]));
   for (int k = 0; k < UI_PATTERNS; ++k)
      for (int j = 0; j < SU_SCENE; ++j) *at++ = (uint8_t)atomic_load(&u->controls[slot].scene[k][j]);
   int8_t empty[MT_LOCKS];
   memset(empty, -1, sizeof empty);
   for (int t = 0; t < SU_TRACKS; ++t) for (int k = 0; k < UI_PATTERNS; ++k) {
      *at++ = other->speed[t][k];
      uint8_t *mask = at;
      at += 8;
      uint64_t bits = 0;
      for (int step = 0; step < MT_STEPS; ++step) {
         const int8_t *row = other->lock[t][k][step];
         if (!memcmp(row, empty, sizeof empty)) continue;
         bits |= UINT64_C(1) << step;
         memcpy(at, row, MT_LOCKS);
         at += MT_LOCKS;
      }
      su_write64(mask, bits);
   }
   const bool ok = put(st, buf, (uint64_t)(at-buf));
   free(buf);
   return ok;
}

/* Validate all the additional data before changing either mode. */
static bool su_read_other(SuOther *other, const uint8_t *buf, uint64_t size) {
   if (size < SU_OTHER_HEAD || size > SU_OTHER_MAX || buf[0] > 1 || buf[1] >= SU_KITS) return false;
   other->kit = buf[1];
   memcpy(other->image, buf+2, MX_KIT_SIZE);
   const uint8_t *at = buf+2+MX_KIT_SIZE, *end = buf+size;
   for (int i = 0; i < SU_LANES; ++i, at += 8) {
      const double x = bits_to(su_read64(at));
      const int id = (i-SU_PARAMS)%NPARAM;
      if (!isfinite(x) || (i < SU_PARAMS ? x < 0 || x > su_hi(i) : x < lo_of(id) || x > hi_of(id))) return false;
   }
   for (int k = 0; k < UI_PATTERNS; ++k) for (int j = 0; j < SU_SCENE; ++j) {
      const int id = su_scene_param(j), x = (int8_t)*at++ + (su_signed(id) ? 64 : 0);
      if (x < 0 || x > su_hi(id)) return false;
   }
   memset(other->lock, -1, sizeof other->lock);
   for (int t = 0; t < SU_TRACKS; ++t) for (int k = 0; k < UI_PATTERNS; ++k) {
      if (end-at < 9 || *at > 5) return false;
      other->speed[t][k] = *at++;
      const uint64_t bits = su_read64(at);
      at += 8;
      for (int step = 0; step < MT_STEPS; ++step) {
         if (!(bits >> step & 1)) continue;
         if (end-at < MT_LOCKS || !pat_valid(at, 1, 0, false, false, false)) return false;
         memcpy(other->lock[t][k][step], at, MT_LOCKS);
         at += MT_LOCKS;
      }
   }
   return at == end;
}

static void su_restore_other(Super *u, SuOther *other, const uint8_t *buf, uint32_t context) {
   free(u->other);
   u->other = other;
   /* The original IDs follow the saved mode of an older project, even after
    * switching and saving again. A preset retains the current song's lanes. */
   const int primary = context == CLAP_STATE_CONTEXT_FOR_PRESET ? atomic_load(&u->primary) : other ? *buf : su_slot(u);
   if (atomic_exchange(&u->primary, (uint8_t)primary) != primary) {
      /* Live modulation belongs to the host ID across a state load. */
      for (int t = 0; t < SU_TRACKS; ++t) {
         MtKnobs *v = u->track[t]->knobs;
         for (int id = 0; id < NPARAM; ++id) {
            const double mod = atomic_exchange(&v[0].mod[id], atomic_load(&v[1].mod[id]));
            atomic_store(&v[1].mod[id], mod);
         }
      }
   }
   atomic_store(&u->pending_bank, false);
   const int slot = !su_slot(u);
   SuControls *c = &u->controls[slot];
   const uint8_t *at = other ? buf+2+MX_KIT_SIZE : NULL;
   for (int k = 0; k < SU_PARAMS; ++k) {
      atomic_store(&c->value[k], at ? su_read64(at) : to_bits(slot && k == SU_SWING ? 15 : su_def(k)));
      atomic_store(&c->written[k], false);
      if (at) at += 8;
   }
   for (int t = 0; t < SU_TRACKS; ++t) {
      MtKnobs *v = &u->track[t]->knobs[slot];
      atomic_store(&v->machine, (int)lrint(su_at(u, slot, SU_PER*t + SU_MACHINE)));
      for (int id = 0; id < NPARAM; ++id) {
         atomic_store(&v->value[id], at ? su_read64(at) : to_bits(current_default(v, id)));
         atomic_store(&v->written[id], false);
         if (at) at += 8;
      }
   }
   for (int k = 0; k < UI_PATTERNS; ++k) for (int j = 0; j < SU_SCENE; ++j) {
      const int id = su_scene_param(j);
      const int def = slot && id == SU_SWING ? 15 : j < SU_SCENE_V10 ? 0 : (int)su_def(id);
      atomic_store(&c->scene[k][j], at ? (int8_t)*at++ : (int8_t)def);
      atomic_store(&c->scene_written[k][j], false);
   }
}
static bool su_save_for(const clap_plugin_t *p, const clap_ostream_t *st, uint32_t context) {
   Super *u = p->plugin_data;
   if (!u->other && (atomic_load(&u->pending_bank) || atomic_load(&u->primary) != su_slot(u)) && !xr_prepare(u)) return false;
   int record = SU_RECORD;
   for (int k = 0; k < UI_PATTERNS; ++k) {
      const int rows = su_save_lists(u, k, NULL, 0);
      const int n = SU_RECORD + (rows ? SU_LIST_HEADER + rows*SU_LIST_ROW : 0) + su_save_chords(u, k, NULL, 0);
      if (n > record) record = n;
   }
   const size_t head_size = SU_HEAD + 2 + UI_PATTERNS * record;
   uint8_t *head = calloc(1, head_size), *buf = malloc(4 + STATE_MAX);
   if (!head || !buf) { free(head); free(buf); return false; }
   int waves = 0;
   for (int k = 0; k < 64; ++k) waves += u->wave[k] != NULL;
   const uint8_t extended = atomic_load_explicit(&u->extended, memory_order_relaxed);
   memcpy(head, "MTSU", 4);   /* keep version 13 or 14 byte for byte with the extension off */
   const bool more = u->other || extended == XR_ALL || su_extra(u);
   head[7] = (uint8_t)(u->other ? 17 : more ? 16 : extended ? 15 : waves ? 14 : 13);
   head[SU_HEAD] = (uint8_t)(record & 0xff);
   head[SU_HEAD + 1] = (uint8_t)(record >> 8);
   for (int k = 0; k < UI_PATTERNS; ++k) {
      uint8_t *r = head + SU_HEAD + 2 + record * k;
      if (record > SU_RECORD) {
         const int rows = su_save_lists(u, k, r + SU_RECORD, (record-SU_RECORD-SU_LIST_HEADER)/SU_LIST_ROW);
         const int pos = SU_RECORD + (rows > 0 ? SU_LIST_HEADER + rows*SU_LIST_ROW : 0);
         if (rows < 0 || su_save_chords(u, k, r+pos, record-pos) < 0) { free(head); free(buf); return false; }
      }
      for (int i = 0; i < SU_SCENE; ++i)   /* the first twenty, then behind the masks the arpeggiators' */
         r[i < SU_SCENE_V10 ? i : SU_RECORD_V10 + i - SU_SCENE_V10] = (uint8_t)atomic_load_explicit(&u->controls[su_slot(u)].scene[k][i], memory_order_relaxed);
      for (int t = 0; t < SU_TRACKS; ++t) {
         for (int b = 0; b < 8; ++b) {
            r[SU_SCENE_V10 + 8 * t + b] = (uint8_t)(atomic_load_explicit(&u->swing[k][t], memory_order_relaxed) >> (8 * b));
            r[SU_RECORD_V9 + 8 * t + b] = (uint8_t)(atomic_load_explicit(&u->slide[k][t], memory_order_relaxed) >> (8 * b));
         }
         for (int i = 0; i < 16; ++i) r[SU_RECORD - 16 * (SU_TRACKS - t) + i] = (uint8_t)atomic_load_explicit(&u->rhythm[k][t][i], memory_order_relaxed);
      }
   }
   MtSaved copy[SU_TRACKS];
   uint8_t current[MX_KIT_SIZE];
   uint8_t number;
   unsigned revision;
   do {
      revision = su_kit_snapshot(u, current);
      number = u->kit_at;
      for (int k = 0; k < SU_PARAMS; ++k) su_write64(head + 8 + 8*k, to_bits(su_value(u, k)));
      for (int t = 0; t < SU_TRACKS; ++t) state_knobs(u->track[t], &copy[t]);
      su_env_save(u, su_slot(u), current);
      atomic_thread_fence(memory_order_acquire);
   } while (revision != atomic_load(&u->kit_revision));
   bool ok = put(st, head, head_size);
   free(head);
   for (int t = 0; t < SU_TRACKS && ok; ++t) {
      SuBytes m = {buf + 4, STATE_MAX};
      const clap_ostream_t mem = {&m, su_write};
      ok = state_write(u->track[t], &mem, context, &copy[t]);
      const uint32_t size = (uint32_t)(m.at - buf - 4);
      for (int b = 0; b < 4; ++b) buf[b] = (uint8_t)(size >> (8 * b));
      ok = ok && put(st, buf, 4 + size);
   }
   free(buf);
   /* Preserve the original image, including settings without parameters.
    * MULTI ENV edits can replace a split field even when the knob returned
    * to its initial value, so store its live bytes in the working copy. */
   static uint8_t packed[3 + MX_PACKED(MX_KIT_SIZE)], runs[2 * MX_KIT_SIZE];
   int count = 0;
   for (int k = 0; k < SU_KITS; ++k) count += u->kit_has[k];
   packed[0] = number;
   packed[1] = (uint8_t)count;
   ok = ok && put(st, packed, 2);
   for (int k = -1; k < SU_KITS && ok; ++k) {
      if (k >= 0 && !u->kit_has[k]) continue;
      const int n = mx_pack(k < 0 ? current : u->kit[k], MX_KIT_SIZE, packed + 3, runs);
      packed[0] = (uint8_t)k;
      packed[1] = (uint8_t)n;
      packed[2] = (uint8_t)(n >> 8);
      ok = put(st, packed + (k < 0), (uint64_t)n + 3 - (k < 0));
   }
   /* each pattern's kit, and the images the patterns were received as */
   static uint8_t links[UI_PATTERNS + 1], image[3 + MX_PACKED(MX_PATTERN_SIZE)], long_runs[2 * MX_PATTERN_SIZE];
   links[UI_PATTERNS] = 0;
   for (int k = 0; k < UI_PATTERNS; ++k) {
      links[k] = atomic_load_explicit(&u->pat_kit[k], memory_order_relaxed);
      links[UI_PATTERNS] = (uint8_t)(links[UI_PATTERNS] + (u->pat_raw[k] != NULL));
   }
   ok = ok && put(st, links, sizeof links);
   for (int k = 0; k < UI_PATTERNS && ok; ++k) {
      if (!u->pat_raw[k]) continue;
      const int n = mx_pack(u->pat_raw[k], MX_PATTERN_SIZE, image + 3, long_runs);
      image[0] = (uint8_t)k;
      image[1] = (uint8_t)n;
      image[2] = (uint8_t)(n >> 8);
      ok = put(st, image, (uint64_t)n + 3);
   }
   /* the user's DigiPRO waveforms, from version 14 */
   const uint8_t count_waves = (uint8_t)waves;
   if (waves || extended || more) ok = ok && put(st, &count_waves, 1);
   for (int k = 0; k < 64 && ok; ++k) {
      if (!u->wave[k]) continue;
      const uint8_t place = (uint8_t)k;
      ok = put(st, &place, 1) && put(st, (const uint8_t *)u->wave_name[k], 4) && put(st, u->wave[k], MX_WAVE_BYTES);
   }
   if (u->other) ok = ok && su_save_other(u, st);
   if (extended || more) ok = ok && put(st, &extended, 1);
   if (more) ok = ok && su_save_extra(u,st);
   return ok;
}
static void su_main(const clap_plugin_t *p);
static bool su_load_for(const clap_plugin_t *p, const clap_istream_t *st, uint32_t context) {
   Super *u = p->plugin_data;
   const uint64_t cap = SU_HEAD + 2 + UI_PATTERNS * SU_MAX_RECORD + SU_TRACKS * (4 + (uint64_t)STATE_MAX) + 2 + (SU_KITS + 1) * (3 + MX_PACKED(MX_KIT_SIZE))
                      + UI_PATTERNS + 1 + UI_PATTERNS * (3 + (uint64_t)MX_PACKED(MX_PATTERN_SIZE)) + 1 + 64 * (5 + (uint64_t)MX_WAVE_BYTES) + 1 + SU_EXTRA + SU_OTHER_MAX;
   uint8_t *buf = malloc(cap + 1);   /* one more: a longer state is no state */
   uint64_t got = 0;
   while (buf && got < cap + 1) {
      const int64_t n = st && st->read ? st->read(st, buf + got, cap + 1 - got) : -1;
      if (n < 0) { free(buf); return false; }
      if (n == 0) break;
      got += (uint64_t)n;
   }
   const int count = buf && got >= 8 && buf[7] == 1 ? SU_PARAMS_V1 : buf && got >= 8 && buf[7] == 2 ? SU_PARAMS_V2 : buf && got >= 8 && buf[7] == 3 ? SU_PARAMS_V3 : buf && got >= 8 && buf[7] == 4 ? SU_PARAMS_V4 : buf && got >= 8 && buf[7] == 5 ? SU_PARAMS_V5 : buf && got >= 8 && buf[7] == 6 ? SU_PARAMS_V6 : buf && got >= 8 && buf[7] == 7 ? SU_PARAMS_V7 : buf && got >= 8 && buf[7] == 8 ? SU_PARAMS_V8 : buf && got >= 8 && buf[7] <= 10 ? SU_PARAMS_V10 : SU_PARAMS;
   _Static_assert(SU_PARAMS == SU_ARP + SU_ARP_PER * SU_TRACKS, "a parameter added: a count for the versions before it");
   const uint64_t params = 8 + 8 * (uint64_t)count;
   bool ok = buf && got >= params && got <= cap && !memcmp(buf, "MTSU\0\0\0", 7) && buf[7] >= 1 && buf[7] <= 17;
   /* the patterns' own settings, from version 7: a record's size, which may grow, then 128 records */
   /* a record's size is one byte up to version 10, two from 11 (low byte first) */
   const uint64_t wide = ok && buf[7] >= 11, record = ok && buf[7] >= 7 && got > params + wide ? buf[params] | (wide ? (uint64_t)buf[params + 1] << 8 : 0) : 0,
                  records = params + 1 + wide, head = params + (ok && buf[7] >= 7 ? 1 + wide + UI_PATTERNS * record : 0);
   static int8_t scene[UI_PATTERNS][SU_SCENE], rhythm[UI_PATTERNS][SU_TRACKS][16];   /* main thread only */
   static uint64_t swing[UI_PATTERNS][SU_TRACKS], slide[UI_PATTERNS][SU_TRACKS];
   memset(scene, 0, sizeof scene);
   memset(rhythm, 64, sizeof rhythm);
   /* versions 7 and 8 have TRANSPOSE's nineteen bytes a pattern; 9 the swing amount and masks too. What is not there
      is a cleared pattern's: no swing, the masks on every second step. */
   const int known = buf && got >= 8 && buf[7] >= 11 ? SU_SCENE : buf && got >= 8 && buf[7] >= 9 ? SU_SCENE_V10 : SU_SCENE_V10 - 1;
   ok = ok && got >= head && (buf[7] < 7 || record >= (uint64_t)(buf[7] >= 11 ? SU_RECORD : buf[7] == 10 ? SU_RECORD_V10 : buf[7] == 9 ? SU_RECORD_V9 : known));
   for (int k = 0; k < UI_PATTERNS; ++k) {
      for (int t = 0; t < SU_TRACKS; ++t) { swing[k][t] = 0xaaaaaaaaaaaaaaaaull; slide[k][t] = 0; }
      for (int i = SU_SCENE_V10; i < SU_SCENE; ++i) scene[k][i] = (int8_t)su_def(su_scene_param(i));   /* an arpeggiator not there is a cleared pattern's */
      if (!ok || !record) continue;
      const uint8_t *r = buf + records + record * k;
      if (!su_check_lists(r, record, buf[7] >= 17)) { ok = false; break; }
      for (int i = 0; i < known; ++i) {
         scene[k][i] = (int8_t)r[i < SU_SCENE_V10 ? i : SU_RECORD_V10 + i - SU_SCENE_V10];
         const int hi = (int)su_hi(su_scene_param(i));
         ok = ok && (su_signed(su_scene_param(i)) ? scene[k][i] >= -64 && scene[k][i] <= 63 : scene[k][i] >= 0 && scene[k][i] <= hi);
      }
      if (buf[7] < 9) continue;
      for (int t = 0; t < SU_TRACKS; ++t) {
         swing[k][t] = 0;
         for (int b = 0; b < 8; ++b) swing[k][t] |= (uint64_t)r[SU_SCENE_V10 + 8 * t + b] << (8 * b);
         for (int b = 0; b < 8 && buf[7] >= 10; ++b) slide[k][t] |= (uint64_t)r[SU_RECORD_V9 + 8 * t + b] << (8 * b);
         for (int i = 0; i < 16 && buf[7] >= 11; ++i) {
            rhythm[k][t][i] = (int8_t)r[SU_RECORD - 16 * (SU_TRACKS - t) + i];
            ok = ok && rhythm[k][t][i] >= -1;
         }
      }
   }
   uint64_t at = head, size[SU_TRACKS];
   double own[SU_PARAMS];
   for (int k = 0; k < SU_PARAMS; ++k) own[k] = k == SU_AUTO || k == SU_MULTI_CH || k == SU_PAT_LINK ? 0 : su_def(k);   /* what an older state lacks: its channels off, each track's patterns its own */
   for (int k = 0; k < count && ok; ++k) {
      uint64_t bits = 0;
      for (int b = 0; b < 8; ++b) bits |= (uint64_t)buf[8 + 8 * k + b] << (8 * b);
      own[k] = bits_to(bits);
      ok = isfinite(own[k]) && own[k] >= 0 && own[k] <= su_hi(k);
   }
   const uint8_t *prefix[SU_TRACKS][UI_PATTERNS] = {{0}};
   for (int t = 0; t < SU_TRACKS && ok; ++t) {   /* whole before any of it is taken */
      ok = got - at >= 4;
      if (!ok) break;
      size[t] = buf[at] | (uint64_t)buf[at + 1] << 8 | (uint64_t)buf[at + 2] << 16 | (uint64_t)buf[at + 3] << 24;
      at += 4;
      ok = size[t] >= 8 && got - at >= size[t] && !memcmp(buf + at, machines[(int)lrint(own[SU_PER * t + SU_MACHINE])].magic, 4);
      if (ok && record > SU_RECORD && buf[at+7] == 11) {
         if (size[t] < STATE_V10) { ok = false; break; }
         const int n = buf[at+STATE_V10-1];
         if (n > UI_PATTERNS || size[t] != STATE_V10 + (uint64_t)n * (1+PAT11)) { ok = false; break; }
         for (int j = 0; j < n; ++j) {
            const uint8_t *one = buf + at + STATE_V10 + j*(1+PAT11);
            if (*one >= UI_PATTERNS || prefix[t][*one]) { ok = false; break; }
            prefix[t][*one] = one + 1 + P11_CHORD;
         }
      }
      at += size[t];
   }
   for (int k = 0; ok && record > SU_RECORD && k < UI_PATTERNS; ++k)
      ok = su_read_chords(NULL, k, buf+records+record*k, record, prefix);
   /* the kit memory, from version 12; before it none */
   static uint8_t kit[SU_KITS][MX_KIT_SIZE], has[SU_KITS], now[MX_KIT_SIZE];   /* main thread only */
   memset(has, 0, sizeof has);
   su_kit_new(now);
   int kit_at = 0;
   if (ok && buf[7] >= 12) {
      ok = got - at >= 2 && buf[at] < SU_KITS && buf[at + 1] <= SU_KITS;
      const int count = ok ? buf[at + 1] : 0;
      kit_at = ok ? buf[at] : 0;
      at += 2;
      for (int j = -1, last = -1; j < count && ok; ++j) {   /* the image first, with no number */
         const int k = j < 0 ? -1 : got - at >= 1 ? buf[at] : SU_KITS;
         at += j >= 0;
         ok = k < SU_KITS && (j < 0 || k > last) && got - at >= 2;
         const uint64_t n = ok ? buf[at] | (uint64_t)buf[at + 1] << 8 : 0;
         ok = ok && got - at - 2 >= n && mx_unpack(buf + at + 2, (int)n, k < 0 ? now : kit[k], MX_KIT_SIZE) == MX_KIT_SIZE;
         if (ok && k >= 0) has[last = k] = 1;
         at += 2 + n;
      }
   }
   /* the patterns' kits and images, from version 13; before it none */
   uint64_t links = 0, images = 0;   /* where they are */
   static uint8_t scratch[MX_PATTERN_SIZE];
   if (ok && buf[7] >= 13) {
      ok = got - at >= UI_PATTERNS + 1 && buf[at + UI_PATTERNS] <= UI_PATTERNS;
      links = at;
      for (int k = 0; k < UI_PATTERNS && ok; ++k) ok = buf[at + k] < SU_KITS || buf[at + k] == SU_NO_KIT;
      const int count = ok ? buf[at + UI_PATTERNS] : 0;
      images = at += UI_PATTERNS + 1;
      for (int j = 0, last = -1; j < count && ok; ++j) {
         ok = got - at >= 3 && buf[at] < UI_PATTERNS && buf[at] > last;
         const uint64_t n = ok ? buf[at + 1] | (uint64_t)buf[at + 2] << 8 : 0;
         ok = ok && got - at - 3 >= n && mx_unpack(buf + at + 3, (int)n, scratch, MX_PATTERN_SIZE) == MX_PATTERN_SIZE;
         if (ok) last = buf[at];
         at += 3 + n;
      }
   }
   /* the user's waveforms, from version 14; before it the factory's */
   uint64_t waves = 0;   /* where they are */
   if (ok && buf[7] >= 14) {
      ok = got - at >= 1 && buf[at] <= 64;
      const int count = ok ? buf[at] : 0;
      waves = ++at;
      for (int j = 0, last = -1; j < count && ok; ++j) {
         ok = got - at >= 5 + MX_WAVE_BYTES && buf[at] < 64 && buf[at] > last;
         if (ok) last = buf[at];
         at += 5 + MX_WAVE_BYTES;
      }
   }
   SuOther *other = NULL;
   const uint8_t *inactive = NULL;
   if (ok && buf[7] >= 17) {
      inactive = buf+at;
      other = malloc(sizeof *other);
      ok = other && got-at >= 1 + SU_EXTRA && su_read_other(other, inactive, got-at-1-SU_EXTRA);
      if (ok) at = got-1-SU_EXTRA;
   }
   /* v15 always has the v14 wave count, then the experimental flag after the waves. */
   uint8_t extended = XR_NORMAL;
   const uint8_t *extra = NULL;
   if (ok && buf[7] >= 15) {
      ok = at < got;
      if (ok) extended = buf[at++];
      if (buf[7] == 15) ok = ok && extended == XR_CHORUS;
      else {
         ok = ok && extended <= XR_ALL && got-at == SU_EXTRA && su_extra_ok(buf+at);
         if (ok) { extra = buf+at; at += SU_EXTRA; }
      }
   }
   ok = ok && at == got;
   for (uint64_t i = waves, j = 0; ok && waves && j < buf[waves - 1]; ++j, i += 5 + MX_WAVE_BYTES)
      ok = su_wave_reserve(u, buf[i]);
   if (ok) {   /* from here on something is taken: a track's state that does not hold leaves the others loaded */
#if defined(MT_VST3) && !defined(MT_CHECK)
      su_finish_edits(u);
#endif
      su_kit_enter(u);
      atomic_store(&u->changing_ranges, true);
      atomic_store(&u->kit_loaded, false);
      su_kit_leave(u);
      for (int k = 0; k < UI_PATTERNS; ++k) {
         atomic_store_explicit(&u->pat_kit[k], links ? buf[links + k] : SU_NO_KIT, memory_order_relaxed);
         free(u->pat_raw[k]);
         u->pat_raw[k] = NULL;
      }
      for (uint64_t i = images, j = 0; links && j < buf[links + UI_PATTERNS]; ++j) {
         const uint64_t n = buf[i + 1] | (uint64_t)buf[i + 2] << 8;
         if ((u->pat_raw[buf[i]] = malloc(MX_PATTERN_SIZE))) mx_unpack(buf + i + 3, (int)n, u->pat_raw[buf[i]], MX_PATTERN_SIZE);
         i += 3 + n;
      }
      su_wave_enter(u);
      for (int k = 0; k < MT_WAVE_SLOTS; ++k) u->wave[k] = NULL;
      for (uint64_t i = waves, j = 0; waves && j < buf[waves - 1]; ++j, i += 5 + MX_WAVE_BYTES)
         su_wave_write(u, buf[i], (const char *)buf + i + 1, buf + i + 5);
      su_wave_leave(u);
      memcpy(u->kit, kit, sizeof kit);
      memcpy(u->kit_has, has, sizeof has);
      memcpy(u->kit_now, now, sizeof now);
      u->kit_at = (uint8_t)kit_at;
      atomic_store(&u->extended, extended);
      su_restore_other(u, other, inactive, context);
      for (int k = 0; k < UI_PATTERNS; ++k)
         su_restore_lists(u, k, record ? buf + records + record*k : NULL, record);
      su_env_load(u, su_slot(u), now);
      su_env_load(u, !su_slot(u), other ? other->image : NULL);
      other = NULL;
      atomic_store(&u->pat_told, 0);
      at = head;
      for (int k = 0; k < SU_PARAMS; ++k) atomic_store_explicit(&u->controls[su_slot(u)].value[k], to_bits(own[k]), memory_order_relaxed);
      for (int k = 0; k < UI_PATTERNS; ++k)
         for (int i = 0; i < SU_SCENE; ++i) atomic_store_explicit(&u->controls[su_slot(u)].scene[k][i], scene[k][i], memory_order_relaxed);
      for (int k = 0; k < UI_PATTERNS; ++k)
         for (int t = 0; t < SU_TRACKS; ++t) {
            atomic_store_explicit(&u->swing[k][t], swing[k][t], memory_order_relaxed);
            atomic_store_explicit(&u->slide[k][t], slide[k][t], memory_order_relaxed);
            for (int i = 0; i < 16; ++i) atomic_store_explicit(&u->rhythm[k][t][i], rhythm[k][t][i], memory_order_relaxed);
         }
      for (int t = 0; t < SU_TRACKS; ++t) {
         assign_machine(u->track[t], su_slot(u), (int)lrint(own[SU_PER * t + SU_MACHINE]), MACHINE_HOST);
         atomic_store(&u->track[t]->assigned, true);
         su_kit_lists(u->track[t], su_slot(u), now + XK_PAGES + XK_PER*t + P_LFO);
         ok = state_take(u->track[t], buf + at + 4, size[t], context, buf[7] >= 16) && ok;
         xr_show_mod(u->track[t]);
         at += 4 + size[t];
         if (buf[7] >= 8) continue;   /* before 0.8.0: the bend had the track's BEND as its range, the controllers did nothing */
         const int j = SU_JOY + SU_JOY_PER * t;
         atomic_store_explicit(&u->controls[su_slot(u)].value[j + 1], to_bits(value(u->track[t], P_BEND)), memory_order_relaxed);
         atomic_store_explicit(&u->controls[su_slot(u)].value[j + 12 + 2], to_bits(64), memory_order_relaxed);
         atomic_store_explicit(&u->controls[su_slot(u)].value[j + 18 + 2], to_bits(64), memory_order_relaxed);
      }
      for (int k = 0; k < UI_PATTERNS && ok; ++k)
         ok = su_read_chords(u, k, record ? buf+records+record*k : NULL, record, NULL);
      if (ok) su_restore_extra(u,extra);
      su_clear_play_display(p);
      /* Recall the working sound, even when it differs from the slot
       * named by the saved pattern. Only a new selection follows a link. */
      atomic_store(&u->pat_played, atomic_load(&u->track[0]->ui.cur));
      atomic_store(&u->pat_fresh, true);
      atomic_store(&u->scene_fresh, true);
      atomic_store(&u->joy_fresh, true);
      atomic_store(&u->changed, true);
      atomic_store(&u->changing_ranges, false);
      su_main(p);
      /* A newly restored kit can change parameter defaults. Invalidate
       * the full cache when inactive. Active hosts get the live info,
       * values and text updates in su_main without a restart. */
      if (!u->active) rescan(u->track[0], CLAP_PARAM_RESCAN_ALL);
   }
   free(other);
   free(buf);
   return ok;
}
static bool su_save(const clap_plugin_t *p, const clap_ostream_t *st) { return su_save_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static bool su_load(const clap_plugin_t *p, const clap_istream_t *st) { return su_load_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static const clap_plugin_state_t su_state = {su_save, su_load};
static const clap_plugin_state_context_t su_state_context = {su_save_for, su_load_for};

/* ---- remote controls: each track's eight pages ------------------------------------ */

static uint32_t su_remote_count(const clap_plugin_t *p) { (void)p; return SU_TRACKS * 8; }
static bool su_remote_get(const clap_plugin_t *p, uint32_t i, clap_remote_controls_page_t *page) {
   const Super *u = p->plugin_data;
   const Plugin *s = i < su_remote_count(p) ? u->track[i / 8] : NULL;
   if (!s || !remote_get(&s->plugin, i % 8, page)) return false;
   snprintf(page->section_name, sizeof page->section_name, "%u %s", i / 8 + 1, machines[s->machine].name + strlen("Mono Track "));
   page->page_id = i;
   for (int k = 0; k < CLAP_REMOTE_CONTROLS_COUNT; ++k)
      if (page->param_ids[k] == P_POLY) page->param_ids[k] = CLAP_INVALID_ID;   /* hidden here */
      else if (page->param_ids[k] != CLAP_INVALID_ID) page->param_ids[k] += su_offset(u, su_slot(u)) + (i / 8) * SU_STRIDE;
   return true;
}
static const clap_plugin_remote_controls_t su_remote = {su_remote_count, su_remote_get};
static uint32_t su_latency_get(const clap_plugin_t *p) { return ((const Super *)p->plugin_data)->latency; }
static const clap_plugin_latency_t su_latency = {su_latency_get};

/* ---- the editor: the one of the track EDIT TRACK names ----------------------------- */

#ifndef MT_CHECK
static const clap_plugin_t *su_shown(const clap_plugin_t *p) { const Super *u = p->plugin_data; return &u->track[u->shown]->plugin; }
#if defined(_WIN32) && defined(MT_VST3)
void *mt_vst3_window(const clap_plugin_t *instrument) {
   const Super *u = instrument->plugin_data;
   return u->gui && !u->hidden ? u->track[u->shown]->gui : NULL;
}
#endif
static bool su_gui_create(const clap_plugin_t *p, const char *api, bool floating) {
   Super *u = p->plugin_data;
   if (u->gui) return false;
   u->shown = (int)lrint(su_value(u, SU_EDIT));
   u->scale_page = 0;
   u->next_setup = -1;
   u->grid_cursor = -1;
   u->gui = gui_create(su_shown(p), api, floating);
   return u->gui;
}
static void su_gui_destroy(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   gui_destroy(su_shown(p));
   u->gui = u->hidden = false;
   u->parent = NULL;
}
static bool su_gui_get_size(const clap_plugin_t *p, uint32_t *w, uint32_t *h) { return gui_get_size(su_shown(p), w, h); }
static bool su_gui_set_scale(const clap_plugin_t *p, double scale) { return gui_set_scale(su_shown(p), scale); }
static bool su_gui_adjust(const clap_plugin_t *p, uint32_t *w, uint32_t *h) { return gui_adjust(su_shown(p), w, h); }
static bool su_gui_set_size(const clap_plugin_t *p, uint32_t w, uint32_t h) { return gui_set_size(su_shown(p), w, h); }
static bool su_gui_set_parent(const clap_plugin_t *p, const clap_window_t *w) {
   Super *u = p->plugin_data;
   if (!gui_set_parent(su_shown(p), w)) return false;
   u->parent = gui_parent(w);
   return true;
}
static bool su_gui_show(const clap_plugin_t *p) { Super *u = p->plugin_data; u->hidden = false; return gui_show(su_shown(p)); }
static bool su_gui_hide(const clap_plugin_t *p) { Super *u = p->plugin_data; u->hidden = true; return gui_hide(su_shown(p)); }
static const clap_plugin_gui_t su_gui_ext = {
   gui_supported, gui_preferred, su_gui_create, su_gui_destroy, su_gui_set_scale, su_gui_get_size, gui_can_resize, gui_hints,
   su_gui_adjust, su_gui_set_size, su_gui_set_parent, gui_set_transient, gui_suggest_title, su_gui_show, su_gui_hide,
};
bool mt_ui_expanded(const clap_plugin_t *p) { return expanded(p->plugin_data); }
int mt_ui_arp_length(const clap_plugin_t *p) {
   const int k = SU_ARP + SU_ARP_PER * mt_ui_track(p) + A_LEN;
   const int n = mt_ui_own(p, k);
   return mt_ui_expanded(p) ? xr_arp_len(n) : n + 1;
}
int mt_ui_tracking(const clap_plugin_t *p, int id) {
   const Plugin *s = p->plugin_data;
   const Super *u = s->super;
   return u ? atomic_load(&u->tracking[s->base / SU_STRIDE][id == P_LPKEY]) : 100;
}
void mt_ui_tracking_set(const clap_plugin_t *p, int id, int value) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!expanded(s) || (id != P_HPKEY && id != P_LPKEY)) return;
   value = value < -100 ? -100 : value > 200 ? 200 : value;
   if (atomic_exchange(&u->tracking[s->base / SU_STRIDE][id == P_LPKEY], value) != value)
      mt_ui_pattern_changed(p, "Filter tracking");
}
bool mt_ui_extended(const clap_plugin_t *p) {
   const Plugin *s = p->plugin_data;
   const Super *u = s->super;
   return u && atomic_load_explicit(&u->extended, memory_order_relaxed);
}
bool mt_ui_extended_knob(const clap_plugin_t *p, int id) { return bipolar_fb(knobs(p->plugin_data), id); }
void mt_ui_set_extended(const clap_plugin_t *p, bool enabled) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   const uint8_t mode = enabled ? XR_ALL : XR_NORMAL;
   const int old_machine = s->machine;
   if (!u || !xr_switch(u, mode)) return;
   su_state_changed(u, "Extended Ranges");
   if (old_machine != s->machine || u->shown != (int)lrint(su_value(u, SU_EDIT))) su_refresh_editor(u);
   else {
      rescan(s, CLAP_PARAM_RESCAN_INFO | CLAP_PARAM_RESCAN_TEXT | CLAP_PARAM_RESCAN_VALUES);
      su_remotes_changed(u);
   }
}
int mt_ui_track(const clap_plugin_t *p) { const Plugin *s = p->plugin_data; return s->super ? s->base / SU_STRIDE : -1; }
const clap_plugin_t *mt_ui_channel(const clap_plugin_t *p, int t) {
   const Plugin *s = p->plugin_data;
   const Super *u = s->super;
   return u && t >= 0 && t < SU_TRACKS ? &u->track[t]->plugin : NULL;
}
double mt_ui_level_mod(const clap_plugin_t *p) {
   const Plugin *s = p->plugin_data;
   return atomic_load_explicit(&s->ui.mod[P_LEVEL], memory_order_relaxed);
}
int mt_ui_scale_page(const clap_plugin_t *p) {
   const Plugin *s = p->plugin_data;
   const Super *u = s->super;
   return u ? u->scale_page : 0;
}
void mt_ui_set_scale_page(const clap_plugin_t *p, int page) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (u) u->scale_page = page;
}
const char *mt_ui_machine_name(int m) { return m >= 0 && m < MT_MACHINES ? machines[m].name + strlen("Mono Track ") : NULL; }
int mt_ui_take_setup(const clap_plugin_t *p) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u) return -1;
   const int setup = u->next_setup;
   u->next_setup = -1;
   return setup;
}
void mt_ui_show_track(const clap_plugin_t *p, int t, int setup) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || t < 0 || t >= SU_TRACKS) return;
   u->next_setup = setup;
   su_set(u, SU_EDIT, t);
}
/* Called inside a working-kit edit. New effects start on the host's
 * stereo input. Keep a kit route or the source of an existing effect,
 * including an explicit NEIBOR selection. */
static bool su_assign_fx_input(Super *u, int t, bool was_fx) {
   uint8_t *route = &u->kit_now[XK_ROUTE + t];
   if (*route & (MK_AUX_IN | MK_BUS_IN)) return false;
   *route |= was_fx ? MK_AUX_IN : MT_INP_AB;
   u->kit_now[XK_BUS_SEL + (t < 4)] &= (uint8_t)~(3u << (2 * t & 7));
   const int input = SU_PER * t + SU_INPUT;
   if (!was_fx && su_value(u, input) == 0) su_set(u, input, su_def(input));
   return true;
}
void mt_ui_set_machine(const clap_plugin_t *p, int m, bool reset_track) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!u || m < 0 || m >= MT_MACHINES) return;
   su_kit_enter(u);
   const int t = s->base / SU_STRIDE, input = SU_PER * t + SU_INPUT;
   const bool was_fx = MT_FX(s->machine);
   bool edited = su_pick_machine(u, su_slot(u), t, m, reset_track ? MACHINE_ALL : MACHINE_SYN);
   if (reset_track) {
      /* Several raw kit bytes select the same LFO list entry. Restore the exact defaults too. */
      uint8_t *raw = u->kit_now + XK_PAGES + XK_PER * t + P_LFO;
      const uint8_t *defaults = (const uint8_t *)&su_kit_pages + P_LFO;
      edited = edited || memcmp(raw, defaults, P_LEVEL - P_LFO);
      memcpy(raw, defaults, P_LEVEL - P_LFO);
      su_kit_lists(u->track[t], su_slot(u), raw);
   }
   uint8_t *route = &u->kit_now[XK_ROUTE + t];
   if (MT_FX(m)) edited |= su_assign_fx_input(u, t, was_fx);
   else if (was_fx || (*route & ~7)) {
      *route &= 7;
      su_set(u, input, 0);
      edited = true;
   }
   su_kit_leave(u);
   /* A MACHINE gesture alone would reset the pages again on undo. Let the host restore the whole
    * assignment as one state change. su_main rescans values and names without a second gesture. */
   if (edited) {
      su_refresh_editor(u);
      su_state_changed(u, reset_track ? "Reset Track" : "Change Machine");
   }
}
/* SUPER's own parameters from a track's editor. A joystick row's DEST reads as the parameter it is, by its PAGE, as VEL's and KEY's do. */
int mt_ui_own_hi(const clap_plugin_t *p, int k) { const Plugin *s = p->plugin_data; return s->super && k >= 0 && k < SU_PARAMS ? (int)su_hi(k) : 0; }
int mt_ui_own_def(const clap_plugin_t *p, int k) { const Plugin *s = p->plugin_data; return s->super && k >= 0 && k < SU_PARAMS ? (k == SU_SWING && expanded(s) ? 15 : (int)su_def(k)) : 0; }
int mt_ui_own(const clap_plugin_t *p, int k) { const Plugin *s = p->plugin_data; return s->super && k >= 0 && k < SU_PARAMS ? (int)lrint(su_value(s->super, k)) : 0; }
uint64_t mt_ui_env(const clap_plugin_t *p) {
   const Plugin *s = p->plugin_data;
   const Super *u = s->super;
   if (!u) return 0;
   const int slot = su_slot(u);
   uint64_t env = 0;
   for (int i = 0; i < 4; ++i) {
      const uint64_t field = su_env_field(u, slot, i);
      env |= (uint64_t)su_env_byte(field, 0) << (8*i);
      env |= (uint64_t)su_env_byte(field, MK_TRACKS) << (32 + 8*i);
   }
   return env;
}
static void su_own_flag(const Plugin *s, int k, unsigned set, unsigned clear) {
   Super *u = s->super;
   if (!u || k < 0 || k >= SU_PARAMS) return;
   if (set) atomic_fetch_or_explicit(&u->controls[su_slot(u)].own_flag[k], (uint8_t)set, memory_order_acq_rel);
   if (clear) atomic_fetch_and_explicit(&u->controls[su_slot(u)].own_flag[k], (uint8_t)~clear, memory_order_acq_rel);
   atomic_store_explicit(&u->controls[su_slot(u)].own_any, true, memory_order_release);
   ui_request_flush(s,((set | clear) & UI_WANT) != 0);
}
void mt_ui_own_begin(const clap_plugin_t *p, int k) { su_own_flag(p->plugin_data, k, UI_WANT | UI_TOUCH, 0); }
void mt_ui_own_end(const clap_plugin_t *p, int k) { su_own_flag(p->plugin_data, k, 0, UI_WANT); }
void mt_ui_own_set(const clap_plugin_t *p, int k, int v) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!u || k < 0 || k >= SU_PARAMS) return;
   if (k % SU_PER == SU_MACHINE && k < SU_ROUTING) return;   /* a machine is mt_ui_set_machine's */
#ifdef MT_VST3
   const double next = clamp(v,0,su_hi(k));
   if (su_value(u,k) == next) return;
   SuControls *c = &u->controls[su_slot(u)];
   const bool single = !(atomic_load(&c->own_flag[k]) & UI_WANT);
   if (single) mt_ui_own_begin(p,k);
   c->outgoing[k] = next;
#endif
   su_set(u, k, v);
   su_own_flag(s, k, UI_DIRTY, 0);
#ifdef MT_VST3
   if (single) mt_ui_own_end(p,k);
#endif
}
void mt_ui_own_text(const clap_plugin_t *p, int k, int v, char *out, uint32_t cap) {
   const Plugin *s = p->plugin_data;
   const Super *u = s->super;
   *out = 0;
   if (!u || k < 0 || k >= SU_PARAMS) return;
   const int j = su_joy(k);
   if (j >= 0 && j < SU_JOY_MIRR && j % 3 == 1)   /* DEST: named by the track's machine and the row's PAGE */
      text_of(knobs(u->track[(k - SU_JOY) / SU_JOY_PER]), P_ASSIGN + 1, v, su_value(u, k - 1), out, cap);
   else su_params_to_text(&u->plugin, (clap_id)(su_offset(u, su_slot(u)) + SU_OWN + k), v, out, cap);
}
bool mt_ui_own_value(const clap_plugin_t *p, int k, const char *text, double *v) {
   const Plugin *s = p->plugin_data;
   const Super *u = s->super;
   return u && k >= 0 && k < SU_PARAMS &&
          su_params_from_text(&u->plugin, (clap_id)(su_offset(u, su_slot(u)) + SU_OWN + k), text, v);
}
void mt_ui_meter(const clap_plugin_t *p, float peak[SU_TRACKS][2]) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   for (int t = 0; t < SU_TRACKS; ++t)
      for (int c = 0; c < 2; ++c) peak[t][c] = u ? (float)atomic_exchange_explicit(&u->meter[t][c], 0, memory_order_relaxed) / 8388608.0f : 0;
}
#include "mono_sysex_export.h"

/* SCALE: take the pattern and old length once, even if playback moves on during the edit. Fill every page reached
 * in order (page 4 needs page 2), checking each track separately. Publish the lengths only after all copies are
 * done, since su_pattern_sync can spread a changed length to the other tracks on the next audio frame. */
void mt_ui_set_length(const clap_plugin_t *p, int length) {
   Plugin *s = p->plugin_data;
   Super *u = s->super;
   const int k = atomic_load_explicit(&s->ui.cur, memory_order_relaxed), old = pat_length(&s->ui.pat[k]);
   length = length < 2 ? 2 : length > MT_STEPS ? MT_STEPS : length;
   if (old == length) return;
   const bool all = u && su_value(u, SU_PAT_LINK) >= 0.5;
   Plugin *const *tracks = all ? u->track : &s;
   const int count = all ? SU_TRACKS : 1;
   for (int at = old; at < length; ++at) {
      int src;
      const int dst = mt_grow_page(at, at + 1, &src);
      if (dst < 0) continue;
      for (int i = 0; i < count; ++i) {
         MtPattern *q = &tracks[i]->ui.pat[k];
         if (!page_empty(q, dst)) continue;
         MtListStep pos[UI_PAGE];
         mt_ui_copy_lists(&tracks[i]->plugin, q, src*UI_PAGE, UI_PAGE, pos);
         mt_ui_paste_lists(&tracks[i]->plugin, q, dst*UI_PAGE, UI_PAGE, pos);
         pat_fill_page(q, src, dst);
         if (u) {
            const int t = tracks[i]->base / SU_STRIDE;
            atomic_fetch_or(&u->swing[k][t], (atomic_load(&u->swing[k][t]) >> (16 * src) & 0xffff) << (16 * dst));
            atomic_fetch_or(&u->slide[k][t], (atomic_load(&u->slide[k][t]) >> (16 * src) & 0xffff) << (16 * dst));
         }
      }
   }
   for (int i = 0; i < count; ++i) atomic_store_explicit(&tracks[i]->ui.pat[k].length, (int8_t)length, memory_order_relaxed);
   mt_ui_pattern_changed(p, "Length");
}
/* The editor's pattern CPY and PST at PATTERNS = ALL TRACKS, where a pattern is one for the six: all six tracks' steps
 * and the pattern's own settings, swing and slide tracks, arpeggiators, kit and what it was received as, as the unit's
 * PATTERN COPY has it. False at PER TRACK: there the track shown's alone is copied, as before. Main thread. */
static bool su_copy_pattern(void *super, int k) {
   Super *u = super;
   if (su_value(u, SU_PAT_LINK) < 0.5) {
      u->clip_full = false;    /* never paste a stale whole-pattern link after a track copy */
      return false;
   }
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      mt_ui_copy_lists(&s->plugin, &s->ui.pat[k], 0, UI_STEPS, s->ui.pat_list);
      copy_chords(&s->ui.pat[k], s->ui.pat_chord);
      pat_save(s, k, s->ui.pat_clip, true);
      s->ui.pat_full = 1;
      u->clip_swing[t] = atomic_load_explicit(&u->swing[k][t], memory_order_relaxed);
      u->clip_slide[t] = atomic_load_explicit(&u->slide[k][t], memory_order_relaxed);
      for (int i = 0; i < 64; ++i) u->clip_rhythm[t][i] = atomic_load_explicit(&u->rhythm[k][t][i], memory_order_relaxed);
   }
   for (int i = 0; i < SU_SCENE; ++i) u->clip_scene[i] = atomic_load_explicit(&u->controls[su_slot(u)].scene[k][i], memory_order_relaxed);
   u->clip_kit = atomic_load_explicit(&u->pat_kit[k], memory_order_relaxed);
   free(u->clip_raw);
   u->clip_raw = NULL;
   if (u->pat_raw[k] && (u->clip_raw = malloc(MX_PATTERN_SIZE))) memcpy(u->clip_raw, u->pat_raw[k], MX_PATTERN_SIZE);
   return u->clip_full = true;
}
static bool su_paste_pattern(void *super, int k) {
   Super *u = super;
   if (su_value(u, SU_PAT_LINK) < 0.5 || !u->clip_full) return false;   /* copied at PER TRACK: that one track's is pasted */
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      mt_ui_paste_lists(&s->plugin, &s->ui.pat[k], 0, UI_STEPS, s->ui.pat_list);
      pat_load(&s->ui.pat[k], s->ui.pat_clip, MT_STEPS, 10, true, true);
      paste_chords(&s->ui.pat[k], s->ui.pat_chord);
      atomic_store_explicit(&u->swing[k][t], u->clip_swing[t], memory_order_relaxed);
      atomic_store_explicit(&u->slide[k][t], u->clip_slide[t], memory_order_relaxed);
      for (int i = 0; i < 64; ++i) atomic_store_explicit(&u->rhythm[k][t][i], u->clip_rhythm[t][i], memory_order_relaxed);
   }
   for (int i = 0; i < SU_SCENE; ++i) atomic_store_explicit(&u->controls[su_slot(u)].scene[k][i], u->clip_scene[i], memory_order_relaxed);
   atomic_store_explicit(&u->pat_kit[k], u->clip_kit, memory_order_relaxed);
   if (u->clip_raw && !u->pat_raw[k]) u->pat_raw[k] = malloc(MX_PATTERN_SIZE);
   if (u->clip_raw && u->pat_raw[k]) memcpy(u->pat_raw[k], u->clip_raw, MX_PATTERN_SIZE);
   else { free(u->pat_raw[k]); u->pat_raw[k] = NULL; }
   su_empty_slots(u, k, u->pat_raw[k]);
   if (k == atomic_load(&u->track[0]->ui.cur) && u->clip_kit < SU_KITS && u->clip_kit != u->kit_at)
      su_kit_load(u, u->clip_kit);
   atomic_store(&u->scale_fresh, true);
   atomic_store(&u->scene_fresh, true);
   return true;
}
/* ---- SUPER COPY: TRACK, MELODY and MACHINE between tracks; CLEAR PATTERN; CLEAR KIT -------------------------------
 * Ported from Mono Extra's mono_extra_copy.h (cc_seq_*, cc_machine_*, cc_clear), whose objects were compared there with
 * OS 1.32B's memory. A track's objects are of the pattern its editor shows (the unit's: the one playing). Main thread;
 * a paste or a clear is one host undo step (the state, as a kit load's), a copy none. The unit's own UNDO (the same key
 * again) is the host's undo here. */
enum { SU_CS_TRIGS = 1, SU_CS_NOTES = 2, SU_CS_LOCKS = 4, SU_CS_SWING = 8, SU_CS_SLIDE = 16, SU_CS_TRANSPOSE = 32, SU_CS_ARP = 64, SU_CS_ALL = 127 };
static int su_cur(const Super *u, int t) { return atomic_load_explicit(&u->track[t]->ui.cur, memory_order_relaxed); }   /* the pattern playing, which its editor shows */
static void su_seq_get(Super *u, int t, int k, SuSeq *q) {
   su_scene_sync(u);   /* what the parameters say of the playing pattern first */
   const MtPattern *p = &u->track[t]->ui.pat[k];
   for (int m = 0; m < UI_MASKS; ++m) q->mask[m] = pat_mask(p, m);
   mt_ui_copy_lists(&u->track[t]->plugin, p, 0, MT_STEPS, q->list);
   q->swing = atomic_load(&u->swing[k][t]);
   q->slide = atomic_load(&u->slide[k][t]);
   for (int st = 0; st < MT_STEPS; ++st) {
      q->pitch[st] = atomic_load_explicit(&p->pitch[st], memory_order_relaxed);
      mt_ui_chord(p, st, q->chord[st]);
      for (int i = 0; i < MT_LOCKS; ++i) q->lock[st][i] = atomic_load_explicit(&p->lock[st][i], memory_order_relaxed);
   }
   for (int i = 0; i < 3; ++i) q->transpose[i] = atomic_load(&u->controls[su_slot(u)].scene[k][1 + SU_TRACKS * i + t]);
   for (int i = 0; i < SU_ARP_PER; ++i) q->arp[i] = atomic_load(&u->controls[su_slot(u)].scene[k][SU_SCENE_V10 + SU_ARP_PER * t + i]);
   for (int i = 0; i < 64; ++i) q->rhythm[i] = atomic_load(&u->rhythm[k][t][i]);
}
static void su_seq_put(Super *u, int t, int k, const SuSeq *q, unsigned what) {
   su_scene_sync(u);
   MtPattern *p = &u->track[t]->ui.pat[k];
   if (what & SU_CS_TRIGS) for (int m = 0; m < UI_MASKS; ++m) atomic_store_explicit(&p->mask[m], q->mask[m], memory_order_relaxed);
   if (what & SU_CS_LOCKS) mt_ui_paste_lists(&u->track[t]->plugin, p, 0, MT_STEPS, q->list);
   if (what & SU_CS_SWING) atomic_store(&u->swing[k][t], q->swing);
   if (what & SU_CS_SLIDE) atomic_store(&u->slide[k][t], q->slide);
   for (int st = 0; st < MT_STEPS; ++st) {
      if (what & SU_CS_NOTES) {
         atomic_store_explicit(&p->pitch[st], q->pitch[st], memory_order_relaxed);
         mt_ui_set_chord(p, st, q->chord[st], UI_CHORD_MAX);
      }
      if (what & SU_CS_LOCKS) for (int i = 0; i < MT_LOCKS; ++i) atomic_store_explicit(&p->lock[st][i], q->lock[st][i], memory_order_relaxed);
   }
   if (what & SU_CS_TRANSPOSE) for (int i = 0; i < 3; ++i) atomic_store(&u->controls[su_slot(u)].scene[k][1 + SU_TRACKS * i + t], q->transpose[i]);
   if (what & SU_CS_ARP) {
      for (int i = 0; i < SU_ARP_PER; ++i) atomic_store(&u->controls[su_slot(u)].scene[k][SU_SCENE_V10 + SU_ARP_PER * t + i], q->arp[i]);
      for (int i = 0; i < 64; ++i) atomic_store(&u->rhythm[k][t][i], q->rhythm[i]);
   }
   atomic_store(&u->scene_fresh, true);
   su_scene_sync(u);   /* the parameters show the playing pattern's settings at once */
   atomic_store_explicit(&u->track[t]->pattern_loaded, true, memory_order_relaxed);   /* the locks sounding are stale */
}
static void su_seq_empty(SuSeq *q) {   /* a cleared pattern's track (0x22d0b8) */
   static const int8_t arp[SU_ARP_PER] = {0, 5, 0, 0, 0, 7, 1, 1, 1};
   memset(q, 0, sizeof *q);
   q->swing = 0xaaaaaaaaull;
   memset(q->pitch, UI_NO_PITCH, sizeof q->pitch);
   memset(q->chord, UI_NO_PITCH, sizeof q->chord);
   memset(q->lock, -1, sizeof q->lock);
   memcpy(q->arp, arp, sizeof arp);
   memset(q->rhythm, 64, sizeof q->rhythm);
}
static void su_machine_get(const Super *u, int t, SuMachine *m) {
   const Plugin *p = u->track[t];
   m->machine = p->machine;
   for (int i = 0; i < P_LEVEL; ++i) m->page[i] = value(p, i);
   for (int i = 0; i < 12; ++i) m->assign[i] = value(p, P_ASSIGN + i);
   for (int i = 0; i < SU_JOY_PER; ++i) m->joy[i] = su_value(u, SU_JOY + SU_JOY_PER * t + i);
   m->trig[0] = su_value(u, SU_PORTA + t);
   for (int i = 0; i < 3; ++i) m->trig[1 + i] = su_value(u, SU_LEGATO + SU_TRACKS * i + t);
   m->trig[4] = su_value(u, SU_TRIG_POS + t);
}
static void su_machine_put(Super *u, int t, const SuMachine *m) {
   Plugin *p = u->track[t];
   if (MT_FX(m->machine) && !MT_FX(p->machine)) {
      su_kit_enter(u);
      su_assign_fx_input(u, t, false);
      su_kit_leave(u);
   }
   su_pick_machine(u, su_slot(u), t, m->machine, MACHINE_HOST);   /* another machine resets the pages; they are set next */
   for (int i = 0; i < P_LEVEL; ++i) {
      set_value(p, i, m->page[i]);
      atomic_store_explicit(&p->ui.active[i], -1, memory_order_relaxed);
   }
   for (int i = 0; i < 12; ++i) set_value(p, P_ASSIGN + i, m->assign[i]);
   for (int i = 0; i < SU_JOY_PER; ++i) su_set(u, SU_JOY + SU_JOY_PER * t + i, m->joy[i]);
   set_value(p, P_BEND, m->joy[1]);   /* JOY R's first DEST by another name, as a kit load sets it */
   atomic_store(&u->joy_fresh, true);
   su_set(u, SU_PORTA + t, m->trig[0]);
   for (int i = 0; i < 3; ++i) su_set(u, SU_LEGATO + SU_TRACKS * i + t, m->trig[1 + i]);
   su_set(u, SU_TRIG_POS + t, m->trig[4]);
}
static void su_machine_empty(SuMachine *m) {   /* CLEAR MACHINE (0x214bf0): GND SIN with every page at a new kit's values */
   memset(m, 0, sizeof *m);
   m->machine = MT_SIN;
   for (int i = 0; i < P_LEVEL; ++i) m->page[i] = def_of(MT_SIN, i);
   m->page[P_AMP + 2] = m->page[P_AMP + 3] = 64;   /* the unit's DEC and REL: the plug-in's own default holds an effect open */
   for (int i = 0; i < 12; ++i) m->assign[i] = def_of(MT_SIN, P_ASSIGN + i);
   for (int i = 0; i < SU_JOY_PER; ++i) m->joy[i] = su_joy_def[i];
   m->trig[0] = m->trig[1] = m->trig[2] = m->trig[3] = 1;
}
static void su_copy_done(Super *u, const char *what, bool machine) {
   if (machine) su_refresh_editor(u);   /* the values and perhaps the editor anew */
   else if (u->host->request_callback) u->host->request_callback(u->host);   /* the values (su_main) */
   su_state_changed(u, what);
}
int mt_ui_track_clip(const clap_plugin_t *p, int what) {
   const Super *u = ((const Plugin *)p->plugin_data)->super;
   return u && what >= 0 && what < MT_CP_KINDS ? u->cp_from[what] : -1;
}
void mt_ui_track_copy(const clap_plugin_t *p, int t, int what) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || t < 0 || t >= SU_TRACKS || what < 0 || what >= MT_CP_KINDS) return;
   if (what != MT_CP_MACHINE) su_seq_get(u, t, su_cur(u, t), &u->cp_seq[what == MT_CP_MELODY]);
   if (what != MT_CP_MELODY) su_machine_get(u, t, &u->cp_machine[what == MT_CP_MACHINE]);
   u->cp_from[what] = (int8_t)t;
}
static void su_track_clear(Super *u, int t, int what) {
   SuSeq q;
   if (what == MT_CP_MACHINE) {
      SuMachine m;
      su_machine_empty(&m);
      su_machine_put(u, t, &m);
      return;
   }
   if (what == MT_CP_TRACK) su_seq_empty(&q);   /* CLEAR TRACK: its steps; the machine stays (0x2354ec) */
   else {   /* CLEAR LOCKS (0x237192): the track's locks, slide, swing, transpose and arpeggiator */
      SuSeq e;
      su_seq_empty(&e);
      su_seq_get(u, t, su_cur(u, t), &q);
      memcpy(q.lock, e.lock, sizeof q.lock);
      memset(q.list, 0, sizeof q.list);
      q.slide = q.swing = 0;
      memset(q.transpose, 0, sizeof q.transpose);
      memcpy(q.arp, e.arp, sizeof q.arp);
      memcpy(q.rhythm, e.rhythm, sizeof q.rhythm);
   }
   su_seq_put(u, t, su_cur(u, t), &q, SU_CS_ALL);
}
void mt_ui_track_paste(const clap_plugin_t *p, int t, int what) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || t < 0 || t >= SU_TRACKS || what < 0 || what >= MT_CP_KINDS || u->cp_from[what] < 0) return;
   if (what == MT_CP_TRACK) {
      su_seq_put(u, t, su_cur(u, t), &u->cp_seq[0], SU_CS_ALL);
      su_machine_put(u, t, &u->cp_machine[0]);
   } else if (what == MT_CP_MELODY) {   /* PASTE MELODY clears the locks first (0x23c2ac), then trigs and notes */
      su_track_clear(u, t, MT_CP_MELODY);
      su_seq_put(u, t, su_cur(u, t), &u->cp_seq[1], SU_CS_TRIGS | SU_CS_NOTES);
   } else su_machine_put(u, t, &u->cp_machine[1]);
   su_copy_done(u, what == MT_CP_TRACK ? "Paste Track" : what == MT_CP_MELODY ? "Paste Melody" : "Paste Machine", what != MT_CP_MELODY);
}
void mt_ui_track_clear(const clap_plugin_t *p, int t, int what) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || t < 0 || t >= SU_TRACKS || what < 0 || what >= MT_CP_KINDS) return;
   su_track_clear(u, t, what);
   su_copy_done(u, what == MT_CP_TRACK ? "Clear Track" : what == MT_CP_MELODY ? "Clear Locks" : "Clear Machine", what == MT_CP_MACHINE);
}
void mt_ui_clear_pattern(const clap_plugin_t *p, int k) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!u || k < 0 || k >= UI_PATTERNS) return;
   if (su_value(u, SU_PAT_LINK) >= 0.5) {   /* ALL TRACKS: the whole pattern as the unit clears it (0x22d0b8 keeps its kit) */
      uint8_t *b = malloc(MX_PATTERN_SIZE);
      if (!b) return;
      mx_pattern_clear(b);
      b[XP_KIT] = atomic_load(&u->pat_kit[k]);
      free(u->pat_raw[k]);   /* a cleared pattern goes out as one */
      u->pat_raw[k] = NULL;
      su_list_bytes(u, k);
      su_pat_take(u, k, b);
      free(b);
      atomic_store(&u->stale, true);
   } else {   /* PER TRACK: this track's part of it */
      SuSeq q;
      su_seq_empty(&q);
      su_seq_put(u, s->base / SU_STRIDE, k, &q, SU_CS_ALL);
   }
   su_copy_done(u, "Clear Pattern", false);
}
bool mt_ui_kit_clear(const clap_plugin_t *p, int n) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || n < 0 || n >= SU_KITS) return false;
   su_kit_enter(u);
   u->kit_has[n] = 0;   /* its bytes stay, as the unit's (Mono Extra's XO_KIT); a load of it is refused */
   su_kit_leave(u);
   su_state_changed(u, "Clear Kit");
   return true;
}

/* A track's slide (0) or swing (1) track of the pattern its editor shows, a bit a step; and a step of it switched, an
 * undo step. */
uint64_t mt_ui_track_mask(const clap_plugin_t *p, int which) {
   const Plugin *s = p->plugin_data;
   const Super *u = s->super;
   const int k = atomic_load_explicit(&s->ui.cur, memory_order_relaxed), t = s->base / SU_STRIDE;
   return !u ? 0 : atomic_load_explicit(which ? &u->swing[k][t] : &u->slide[k][t], memory_order_relaxed);
}
void mt_ui_track_toggle(const clap_plugin_t *p, int which, int step) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   const int k = atomic_load_explicit(&s->ui.cur, memory_order_relaxed), t = s->base / SU_STRIDE;
   if (!u || step < 0 || step >= UI_STEPS) return;
   atomic_fetch_xor_explicit(which ? &u->swing[k][t] : &u->slide[k][t], 1ull << step, memory_order_relaxed);
   mt_ui_pattern_changed(p, which ? "Swing Track" : "Slide Track");
}
/* A step of the track's arpeggiator's rhythm and offset track, as the unit's ARPEGGIATOR window sets it with a TRIG key and
 * the arrows. It is the pattern's whose settings the arpeggiators play: the one playing, track 1's at PATTERNS = PER TRACK
 * (su_scene_sync). The arpeggiators read the track as it stands, at the next frame. */
int mt_ui_arp_pattern(const clap_plugin_t *p) {
   const Plugin *s = p->plugin_data;
   return s->super ? su_cur(s->super, 0) : -1;
}
static _Atomic int8_t *su_arp_step(const Plugin *s, int pattern, int i) {
   Super *u = s->super;
   return !u || pattern < 0 || pattern >= UI_PATTERNS || i < 0 || i >= (expanded(s) ? 64 : 16) ? NULL : &u->rhythm[pattern][s->base / SU_STRIDE][i];
}
int mt_ui_arp_step(const clap_plugin_t *p, int pattern, int i) {
   _Atomic int8_t *at = su_arp_step(p->plugin_data, pattern, i);
   return at ? atomic_load_explicit(at, memory_order_relaxed) : 64;
}
void mt_ui_arp_step_set(const clap_plugin_t *p, int pattern, int i, int v) {
   _Atomic int8_t *at = su_arp_step(p->plugin_data, pattern, i);
   if (!at || v < -1 || v > 127 || v == atomic_load_explicit(at, memory_order_relaxed)) return;
   atomic_store_explicit(at, (int8_t)v, memory_order_relaxed);
   mt_ui_pattern_changed(p, "Arp Step");
}
/* The kit memory by number, 0-127: which kit is being played; that kit loaded (false if nothing was put there; the
 * editor is made anew soon after); the kit being played saved there. */
int mt_ui_kit(const clap_plugin_t *p) { const Plugin *s = p->plugin_data; return s->super ? ((const Super *)s->super)->kit_at : -1; }
int *mt_ui_grid_cursor(const clap_plugin_t *p) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   return u ? &u->grid_cursor : NULL;
}
/* Before the first audio block after activation or reset, the shared
 * selection initializes all six tracks. Publish a grid click there too
 * so that this first sync cannot replace the user's new choice. Use the
 * same host notifications as su_pattern_sync. Leave the sequencers and
 * the kit change itself to the host's flush or process call. */
void mt_ui_grid_set(const clap_plugin_t *p, int id, int v) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   const int i = id == P_BANK ? 0 : id == P_NUMBER ? 1 : id == P_PAT_NOW ? 2 : -1;
   if (i < 0 || v < 0 || v > hi_of(id)) return;
   if (u && su_value(u, SU_PAT_LINK) >= 0.5) {
      const uint64_t bits = to_bits(v);
      if (atomic_exchange(&u->controls[su_slot(u)].value[SU_PAT_BANK+i], bits) != bits)
         atomic_fetch_or(&u->pat_told, (uint8_t)(1u << i));
   }
   mt_ui_set(p, id, v);
}
static void su_kit_name(const uint8_t *image, char *name) {
   int n = 0;
   while (image && n < MT_KIT_NAME && image[n] && image[n] != 0xff) {
      name[n] = image[n] >= ' ' && image[n] <= '~' ? (char)image[n] : '?';
      ++n;
   }
   while (n && name[n - 1] == ' ') --n;
   name[n] = 0;
}
bool mt_ui_kit_info(const clap_plugin_t *p, int n, char *name) {
   const Super *u = ((const Plugin *)p->plugin_data)->super;
   const bool has = u && n >= 0 && n < SU_KITS && u->kit_has[n];
   if (name) su_kit_name(has ? u->kit[n] + XK_NAME : NULL, name);
   return has;
}
int mt_ui_pattern_kit(const clap_plugin_t *p, int pattern) {
   const Super *u = ((const Plugin *)p->plugin_data)->super;
   const int n = u && pattern >= 0 && pattern < UI_PATTERNS ? atomic_load(&u->pat_kit[pattern]) : SU_NO_KIT;
   return n < SU_KITS ? n : -1;
}
bool mt_ui_pattern_trigs(const clap_plugin_t *p, int k) {
   const Super *u = ((const Plugin *)p->plugin_data)->super;
   return u && k >= 0 && k < UI_PATTERNS && su_pat_used(u,k);
}
/* Treat the initial selection like any other current pattern, even if
 * the host has not sent a single audio block yet. Leave a genuine
 * pending change for su_follow_kit. */
static void su_keep_working_kit(Super *u, int pattern) {
   int initial = -1;
   if (pattern == atomic_load(&u->track[0]->ui.cur))
      atomic_compare_exchange_strong(&u->pat_played, &initial, pattern);
}
/* Editing the reference is independent of LOAD and SAVE. In particular
 * assigning the current pattern must not discard a working sound. */
bool mt_ui_link_kit(const clap_plugin_t *p, int pattern, int kit) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || pattern < 0 || pattern >= UI_PATTERNS || kit < -1 || (kit >= 0 && !mt_ui_kit_info(p, kit, NULL))) return false;
   const uint8_t link = kit < 0 ? SU_NO_KIT : (uint8_t)kit;
   su_keep_working_kit(u, pattern);
   if (atomic_exchange(&u->pat_kit[pattern], link) != link)
      su_state_changed(u, kit < 0 ? "Unlink Pattern Kit" : "Link Pattern Kit");
   return true;
}
bool mt_ui_save_link(const clap_plugin_t *p, int pattern, int kit) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || pattern < 0 || pattern >= UI_PATTERNS || kit < 0 || kit >= SU_KITS) return false;
   uint8_t image[MX_KIT_SIZE];
   su_kit_prepare(u, image);
   su_kit_store(u, kit, image);
   atomic_store(&u->pat_kit[pattern], (uint8_t)kit);
   su_kit_leave(u);
   su_state_changed(u, "Save Kit and Link Pattern");
   return true;
}
bool mt_ui_pattern_occupied(const clap_plugin_t *p, int k) {
   const Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || k < 0 || k >= UI_PATTERNS) return false;
   return u->pat_raw[k] || atomic_load(&u->pat_kit[k]) < SU_KITS || mt_ui_pattern_content(p,k);
}
bool mt_ui_pattern_content(const clap_plugin_t *p, int k) {
   const Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || k < 0 || k >= UI_PATTERNS) return false;
   if (atomic_load(&u->pat_midi[k])) return true;
   const int slot = su_slot(u);
   for (int i = 0; i < SU_SCENE; ++i) {
      const int def = i == SU_SCENE_V10-1 && expanded(u->track[0]) ? 15 : i < SU_SCENE_V10 ? 0 : (int)su_def(su_scene_param(i));
      if (atomic_load(&u->controls[slot].scene[k][i]) != def) return true;
   }
   for (int t = 0; t < SU_TRACKS; ++t) {
      if (pat_has(&u->track[t]->ui.pat[k]) || atomic_load(&u->slide[k][t]) || atomic_load(&u->swing[k][t]) != 0xaaaaaaaaull)
         return true;
      for (int i = 0; i < 64; ++i) if (atomic_load(&u->rhythm[k][t][i]) != 64) return true;
   }
   return false;
}
bool mt_ui_kit_load(const clap_plugin_t *p, int n) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!u || n < 0 || n >= SU_KITS || !su_kit_load(u, n)) return false;
   su_state_changed(u, "Load Kit");
   return true;
}
bool mt_ui_kit_save(const clap_plugin_t *p, int n) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!u || n < 0 || n >= SU_KITS) return false;
   su_kit_save(u, n);
   su_state_changed(u, "Save Kit");
   return true;
}
#include "mono_sysex_import.h"

/* The pattern playing as a dump (MT_UI_SYSEX bytes at most): what it was received as, or a cleared pattern, with the six
 * tracks' pattern as it is now. Its length. */
int mt_ui_sysex_pattern(const clap_plugin_t *p, uint8_t *out) {
   const Plugin *s = p->plugin_data;
   const Super *u = s->super;
   if (!u) return 0;
   const int k = atomic_load_explicit(&s->ui.cur, memory_order_relaxed);   /* the one the editor shows */
   return su_dump_pattern(u, k, out);
}
/* The user's DigiPRO waveforms: how many places hold one; all of them as their dumps, in the order of their places (a
 * buffer to free, NULL with none); all given up for the factory's (the unit's ERASE ALL), one undo step. */
int mt_ui_waves(const clap_plugin_t *p) {
   const Super *u = ((const Plugin *)p->plugin_data)->super;
   int n = 0;
   for (int k = 0; u && k < 64; ++k) n += u->wave[k] != NULL;
   return n;
}
uint8_t *mt_ui_sysex_waves(const clap_plugin_t *p, size_t *size) {
   const Super *u = ((const Plugin *)p->plugin_data)->super;
   const int n = mt_ui_waves(p);
   uint8_t *out = n ? malloc((size_t)n * MX_WAVE_MESSAGE) : NULL;
   *size = 0;
   for (int k = 0; out && k < 64; ++k) if (u->wave[k]) *size += (size_t)su_wave_dump(u, k, out + *size);
   return out;
}
void mt_ui_waves_erase(const clap_plugin_t *p) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!mt_ui_waves(p)) return;
   su_wave_enter(u);
   for (int k = 0; k < MT_WAVE_SLOTS; ++k) u->wave[k] = NULL;
   su_wave_leave(u);
   su_refresh_editor(u);
   su_state_changed(u, "Erase Waveforms");
}
/* Another track, or the same with another machine, in the window that is open: its editor in place of the old one. */
static void su_show(Super *u, int t) {
   Plugin *old = u->track[u->shown], *s = u->track[t];
   u->shown = t;
   if (!u->gui) return;
#ifdef _WIN32
   /* Some hosts bind keyboard forwarding to the child they attached.
    * Destroying that child also discards its last presented frame. */
   if (old != s) {
      s->gui = old->gui;
      s->gui_parented = old->gui_parented;
      s->gui_opened = true;
      s->gui_w = old->gui_w;
      s->gui_h = old->gui_h;
      s->gui_scale = old->gui_scale;
      s->host_scale = old->host_scale;
      gui_unbind(old);
   }
   mt_gui_rebind(s->gui,&s->plugin,&s->ui);
#else
   const uint32_t w = old->gui_w, h = old->gui_h;
   const double scale = old->gui_scale;
   const bool host_scale = old->host_scale;
   const bool browser = u->browser.open;
   gui_destroy(&old->plugin);
   u->browser.open = browser;   /* undo and machine changes replace the underlying editor */
   s->gui_w = w;
   s->gui_h = h;
   s->gui_scale = scale;
   s->host_scale = host_scale;
   u->gui = gui_create(&s->plugin, MT_WINDOW_API, false);
   if (!u->gui) return;
   if (u->parent && !mt_gui_set_parent(s->gui, u->parent)) { gui_destroy(&s->plugin); u->gui = false; return; }
   s->gui_parented = u->parent != NULL;
   if (u->hidden) mt_gui_hide(s->gui);
#if !defined(__APPLE__)
   else if (u->parent) mt_gui_show(s->gui);
#endif
#endif
}
#endif

#if defined(__linux__) && !defined(MT_CHECK)
static void su_timer(const clap_plugin_t *p, clap_id timer) {
   Super *u = p->plugin_data;
   if (u->gui) mt_gui_pump(u->track[u->shown]->gui, timer);
}
static const clap_plugin_timer_support_t su_timers = {su_timer};
#endif

static void su_main(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
#if defined(__linux__) && !defined(MT_CHECK)
   su_timer(p, CLAP_INVALID_ID);   /* fallback for hosts without timer support */
#endif
   su_sysex_drain(u);
   for (int t = 0; t < SU_TRACKS; ++t)
      u->track[t]->plugin.desc = &descriptors[atomic_load(&u->track[t]->machine)];
   for (int t = 0; t < SU_TRACKS; ++t) plug_on_main(&u->track[t]->plugin);
   const clap_host_params_t *hp = u->host->get_extension ? u->host->get_extension(u->host, CLAP_EXT_PARAMS) : NULL;
   if (atomic_exchange(&u->idle_info, false) && hp && hp->rescan)
      hp->rescan(u->host, CLAP_PARAM_RESCAN_INFO | CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_TEXT);
   if (atomic_exchange(&u->stale, false) && hp && hp->rescan) hp->rescan(u->host, CLAP_PARAM_RESCAN_VALUES);
   if (!atomic_exchange(&u->changed, false)) return;
   if (hp && hp->rescan) hp->rescan(u->host, CLAP_PARAM_RESCAN_INFO | CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_TEXT);
   su_remotes_changed(u);
#ifndef MT_CHECK
   su_show(u, (int)lrint(su_value(u, SU_EDIT)));
#endif
}

/* The unit's MIDI in and out: the out carries the dumps that were asked for. */
static uint32_t su_notes_count(const clap_plugin_t *p, bool input) { (void)p; (void)input; return 1; }
static bool su_notes_get(const clap_plugin_t *p, uint32_t i, bool input, clap_note_port_info_t *port) {
   if (input) return notes_get(p, i, input, port);
   if (i || !port) return false;
   memset(port, 0, sizeof *port);
   port->supported_dialects = port->preferred_dialect = CLAP_NOTE_DIALECT_MIDI;
   snprintf(port->name, sizeof port->name, "MIDI Out");
   return true;
}
static const clap_plugin_note_ports_t su_notes = {su_notes_count, su_notes_get};

static const void *su_extension(const clap_plugin_t *p, const char *id) {
   (void)p;
   if (!id) return NULL;
   if (!strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &su_ports;
   if (!strcmp(id, CLAP_EXT_PARAMS)) return &su_params;
   if (!strcmp(id, CLAP_EXT_STATE)) return &su_state;
   if (!strcmp(id, CLAP_EXT_STATE_CONTEXT)) return &su_state_context;
   if (!strcmp(id, CLAP_EXT_REMOTE_CONTROLS) || !strcmp(id, CLAP_EXT_REMOTE_CONTROLS_COMPAT)) return &su_remote;
   if (!strcmp(id, CLAP_EXT_LATENCY)) return &su_latency;
   if (!strcmp(id, CLAP_EXT_RENDER)) return &su_render_mode;
   if (!strcmp(id, CLAP_EXT_NOTE_PORTS)) return &su_notes;
#ifndef MT_CHECK
   if (!strcmp(id, CLAP_EXT_GUI)) return &su_gui_ext;
#if defined(__linux__)
   if (!strcmp(id, CLAP_EXT_TIMER_SUPPORT)) return &su_timers;
#endif
#endif
   return NULL;
}

static const char *const su_features[] = {CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, NULL};
static const clap_plugin_descriptor_t su_descriptor = { .clap_version = CLAP_VERSION_INIT, .id = MT_CLAP_ID,
   .name = MT_NAME, .vendor = MT_VENDOR, .url = MT_REPO, .manual_url = MT_REPO "#readme", .support_url = MT_REPO "/issues", .version = MT_VERSION,
   .description = "Six Monomachine tracks on its two DSP kernels, with NEIBOR, the mix buses, AB=MIX and 6xMONO, ported from its code",
   .features = su_features };

static Plugin *plugin_new(const clap_host_t *host, int m);
static const clap_plugin_t *su_new(const clap_host_t *host) {
   Super *u = calloc(1, sizeof *u);
   if (!u) return NULL;
#ifdef MT_DIAGNOSTICS
   mt_diag_init(&u->diag);
   mt_diag_host(&u->diag,host ? host->name : NULL);
#endif
   u->host = host;
   u->browser = (MtWaveBrowser){.slot = -1, .octave = 4};
   u->grid_cursor = -1;
   atomic_init(&u->wave_busy, false);
   atomic_init(&u->wave_pending, false);
   atomic_init(&u->preview.request, 0);
   atomic_init(&u->preview.sounding, false);
   atomic_init(&u->preview.offline, false);
   atomic_init(&u->preview.clear, false);
   atomic_init(&u->primary, 0);
   atomic_init(&u->idle_info, false);
   atomic_init(&u->pending_bank, false);
   for (int slot = 0; slot < 2; ++slot) {
      SuControls *c = &u->controls[slot];
      atomic_init(&c->own_any, false);
      for (int i = 0; i < 5; ++i) atomic_init(&c->env[i], su_env_repeat(su_kit_pages[8][i]));
      for (int k = 0; k < SU_PARAMS; ++k) {
         atomic_init(&c->value[k], to_bits(slot && k == SU_SWING ? 15 : su_def(k)));
         atomic_init(&c->own_flag[k], 0);
         atomic_init(&c->written[k], false);
      }
      for (int k = 0; k < UI_PATTERNS; ++k) for (int i = 0; i < SU_SCENE; ++i) {
         atomic_init(&c->scene[k][i], i == SU_SCENE_V10-1 && slot ? 15 : i < SU_SCENE_V10 ? 0 : (int8_t)su_def(su_scene_param(i)));
         atomic_init(&c->scene_written[k][i], false);
      }
   }
   atomic_init(&u->changed, false);
   atomic_init(&u->extended, XR_NORMAL);
   atomic_init(&u->changing_ranges, false);
   for (int t = 0; t < SU_TRACKS; ++t) for (int j = 0; j < 2; ++j) atomic_init(&u->tracking[t][j],100);
   atomic_init(&u->stale, false);
   atomic_init(&u->pat_fresh, false);
   atomic_init(&u->scale_fresh, false);
   atomic_init(&u->scene_fresh, false);
   for (int k = 0; k < UI_PATTERNS; ++k) for (int t = 0; t < SU_TRACKS; ++t) for (int i = 0; i < 64; ++i) atomic_init(&u->rhythm[k][t][i], 64);
   /* As in mx_pattern_clear, pages 3 and 4 get their swing when SCALE fills them. */
   for (int k = 0; k < UI_PATTERNS; ++k) for (int t = 0; t < SU_TRACKS; ++t) { atomic_init(&u->swing[k][t], 0xaaaaaaaaull); atomic_init(&u->slide[k][t], 0); }
   u->scene_at = -1;
   memset(u->cp_from, -1, sizeof u->cp_from);
   for (int t = 0; t < SU_TRACKS; ++t) for (int j = 0; j < SU_JOY_PER; ++j) u->joy_set[t][j] = (int8_t)su_joy_def[j];
   atomic_init(&u->joy_fresh, false);
   atomic_init(&u->pat_told, 0);
   memset(u->scale, 0xff, sizeof u->scale);
   for (int i = 0; i < 3; ++i) u->pat_seen[i] = su_def(SU_PAT_BANK + i);   /* as the tracks have them: a track's own moved first is taken as the move, with no block run yet */
   u->linked = true;
   atomic_init(&u->sx_head, 0);
   atomic_init(&u->sx_tail, 0);
   atomic_init(&u->sx_out_size, 0);
   atomic_init(&u->kit_at, 0);
   atomic_init(&u->kit_revision, 0);
   atomic_init(&u->kit_source, SU_NO_KIT);
   atomic_init(&u->kit_loaded, false);
   for (int k = 0; k < UI_PATTERNS; ++k) {
      atomic_init(&u->pat_kit[k], SU_NO_KIT);
      atomic_init(&u->pat_midi[k], false);
   }
   atomic_init(&u->pat_played, -1);
   su_kit_new(u->kit_now);
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t] = plugin_new(host, su_first[t]);
      if (!s) {
         while (t--) free(u->track[t]);
         free(u);
         return NULL;
      }
      s->base = t * SU_STRIDE;
      s->voice[0].index = t;
      s->super = u;
      s->ranges = &u->extended;
      s->primary = &u->primary;
      s->waves = u->wave;
      s->voice[0].track.waves = u->play_wave;
      s->wave_names = (const char (*)[4])u->wave_name;
      set_value(s, P_POLY, 0);
   }
   u->plugin = (clap_plugin_t){
      .desc = &su_descriptor, .plugin_data = u, .init = su_init, .destroy = su_destroy,
      .activate = su_activate, .deactivate = su_deactivate, .start_processing = plug_start,
      .stop_processing = su_clear_play_display, .reset = su_plug_reset, .process = su_process,
      .get_extension = su_extension, .on_main_thread = su_main,
   };
   return &u->plugin;
}
