/* mono_track_ui.h - what the plug-in and its editors share.
 * SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_TRACK_UI_H
#define MONO_TRACK_UI_H

#include <clap/clap.h>
#include <stdatomic.h>
#include <stdint.h>
#include "mono_lfo_route.h"

/* edit: PAGE, DEST and DPTH of the step being edited, -1 for each kit value. NULL follows playback. */
MtLfoRoute mt_ui_lfo_route(const clap_plugin_t *p, int l, const int edit[3]);

enum {
   P_SYN = 0, P_AMP = 8, P_FILT = 16, P_EFX = 24, P_DTIM = 27, P_LFO = 32, P_LEVEL = 56,
   P_LPKEY, P_HPKEY, P_BEND, P_MTUNE, P_POLY, P_TRIG_SYN, P_TRIG_FILT, P_TRIG_LFO, P_LOCK_END,
   P_ASSIGN,             /* KIT ASSIGN: VEL rows 1 and 2, then KEY rows 1 and 2, each PAGE DEST ADD */
   P_BANK = P_ASSIGN + 12, P_PAT_NOW, P_NUMBER, NPARAM   /* the pattern asked for, 16 x BANK (A-H) + NUMBER (1-16), and PATTERN CHANGE:
                                                          * at its end (0) or now (1); 78 was PATTERN, A01-H16, before 0.21.0 */
};
enum { UI_STEPS = 64, UI_PAGE = 16, UI_LOCKS = 56, UI_VOICES = 6, UI_PATTERNS = 128, UI_CHORD = 5, UI_CHORD_MAX = 127 };
/* The panel and the original project record have five notes after the root.
 * The sequencer can receive more by SysEx. Only patterns that need the
 * rest get this storage. Its lifetime ends with the plug-in, never at an
 * import while the audio thread could still be reading it. */
typedef struct {
   _Atomic uint8_t count, note[UI_CHORD_MAX - UI_CHORD];
} MtChordTail;
/* Within an LFO list entry the unit keeps the exact position of the lock. */
typedef struct { uint8_t raw[3][5]; } MtListStep;
void mt_ui_lfo_spans(const clap_plugin_t *p, const MtLfoRoute routes[3], MtLfoSpan out[UI_LOCKS]);
double mt_ui_mod_value(int id, double base, double mod);  /* SYN through LFO3 */
/* A step's trigs, the unit's masks (pattern + 8t + 0x30·bit): its trig byte has AMP 1, FILT 2, LFO 4, NOTE OFF 8 and
 * trigless 0x40, which a placed step keeps when its three trigs go (a note on ALL sets 0x47). */
enum { UI_AMP, UI_FILT, UI_LFO, UI_OFF, UI_NONE, UI_MASKS };
enum { UI_ALL = 0x47, UI_NO_PITCH = 0xff };
enum { UI_PAT_BYTES = UI_MASKS * 8 + 2 + UI_STEPS * (1 + UI_CHORD + UI_LOCKS) };   /* a pattern as a state (version 11) holds it */

/* Written by the editor or the audio thread, read by the other: all relaxed. */
typedef struct {
   _Atomic uint64_t mask[UI_MASKS];           /* the steps with each trig */
   _Atomic int8_t length, speed;              /* SCALE SETUP: 2-64 steps; 1X 2X 3/4X 3/2X */
   _Atomic uint8_t pitch[UI_STEPS];           /* each step's note, UI_NO_PITCH for none (pitchless) */
   _Atomic uint8_t chord[UI_STEPS][UI_CHORD]; /* more notes on a step, played in POLY; UI_NO_PITCH ends them */
   _Atomic int8_t lock[UI_STEPS][UI_LOCKS];   /* each step's locked values, -1 for none */
   _Atomic uint64_t empty_slots;             /* reserved in the original dump even without any values */
   _Atomic(MtChordTail *) tails;            /* one tail per step, allocated together on the main thread */
} MtPattern;

int mt_ui_chord(const MtPattern *q, int step, uint8_t *notes);  /* up to UI_CHORD_MAX, NULL for the count */
bool mt_ui_set_chord(MtPattern *q, int step, const uint8_t *notes, int count);  /* main thread */

typedef struct {
   MtPattern pat[UI_PATTERNS];                /* A01-H16 */
   _Atomic uint8_t cur;                       /* the one playing, which the editor shows and edits */
   _Atomic uint8_t next;                      /* the one to play after it: cur unless a change waits for its end */
   _Atomic int8_t active[UI_LOCKS];           /* the lock sounding now, -1 for the kit value */
   _Atomic int step;                          /* the playing step, -1 when stopped */
   _Atomic float mod[NPARAM];                 /* the host's modulation amount */
   _Atomic float bpm, bar;                    /* the host's tempo, and its bar in whole notes */
   _Atomic uint32_t notes[UI_STEPS];          /* MIDI notes that landed on each step, counted */
   _Atomic uint32_t keys_in[8];               /* the last host notes, the newest at keys_count - 1 (mod 8): the key | the host's keys */
   _Atomic uint32_t keys_count;               /* held before it << 8, so a key played while another is down is a chord's */
   _Atomic uint8_t trig_pitch;                /* next trig on this track: last host note or arrow edit, initially C4 */
   _Atomic bool learn_input;                  /* open editor, capture off: remember host keys before MIDI routing */
   /* each LFO as it runs, on the track (POLY: the newest voice) */
   _Atomic int32_t lfo_pos[3];                /* place in the cycle, 0..0x800000 */
   _Atomic uint32_t lfo_route[3];             /* provenance and destination together, see control_frame */
   _Atomic uint64_t lfo_motion[3];            /* destination, contributors, pre-LFO and final words from one control frame */
   _Atomic uint64_t lfo_intl[3][UI_VOICES];  /* each voice's gate, timer step and countdown in one reading */
   _Atomic int32_t lfo_inc[3];                /* the step it moves by every MT_LFO_SAMPLES samples */
   _Atomic int8_t lfo_wave[3], lfo_depth[3];  /* the wave played (0-10) and DPTH, LFO modulation included */
   _Atomic int8_t lfo_rnd[3][8];              /* RND's eight steps, as last played, in 2^-7 of full scale */
   _Atomic int8_t lfo_mode[3];                /* TRIG as played: FREE TRIG HOLD ONE HALF */
   /* where each voice's last LFO trig sampled its LFO, newest voice first: POLY's voices holding keys, else one */
   _Atomic int8_t lfo_holds;                  /* how many voices below */
   _Atomic int32_t lfo_hold_pos[3][UI_VOICES]; /* place in the cycle, -1 before the voice's first trig */
   _Atomic int32_t lfo_hold_val[3][UI_VOICES]; /* the held value before INTL, full scale 0x800000 */
   /* live recording */
   _Atomic bool rec;                          /* REC is on: it records while the host plays, until it stops */
   _Atomic bool erase;                        /* ERASE is held */
   _Atomic int8_t rec_step;                   /* the step a turn is recorded on, the nearest */
   _Atomic int rec_hold;                      /* the knob held down, id << 8 | value, or -1 */
   _Atomic int8_t live[UI_LOCKS];             /* a value just recorded, to sound at once, or -1 */
   _Atomic int8_t arp_step;                   /* this track's current rhythm step, 0..63, -1 if idle */
   _Atomic uint64_t poly_notes;               /* POLY source only. Byte v is voice v's held note + 1, zero for idle. */
   /* the copied trig: main thread only, kept while the plug-in lives, not saved */
   int clip_full, clip_bits, clip_pitch;
   uint8_t clip_chord[UI_CHORD_MAX];
   int8_t clip_lock[UI_LOCKS];
   MtListStep clip_list, page_list[UI_PAGE], pat_list[UI_STEPS];
   int page_full;                   /* and the copied page */
   uint16_t page_mask[UI_MASKS];
   uint8_t page_pitch[UI_PAGE], page_chord[UI_PAGE][UI_CHORD_MAX];
   int8_t page_lock[UI_PAGE][UI_LOCKS];
   int pat_full;                    /* and the copied pattern, as a state holds one */
   uint8_t pat_clip[UI_PAT_BYTES], pat_chord[UI_STEPS][UI_CHORD_MAX];
   /* an LFO's pin on its way to a knob, main thread only: what is heard meanwhile is not saved */
   int pin;                         /* the LFO, or -1 */
   int pin_kit[2];                  /* PAGE and DEST as it was, */
   uint64_t pin_steps;              /* or the locks of these steps, held when it was taken, */
   int pin_pat;                     /* in this pattern */
   int8_t pin_lock[UI_STEPS][2];
} MtUi;

/* Mono Super's own parameters, by their number k (the host's id is 6 x 256 + k): what is not one track's. */
enum { SU_TRACKS = 6 };
enum { SU_MACHINE, SU_OUT_AB, SU_OUT_CD, SU_OUT_EF, SU_INPUT, SU_PER,   /* a track's */
       SU_ROUTING = SU_TRACKS * SU_PER, SU_EDIT, SU_AUTO,
       SU_MULTI_CH, SU_MULTI_MODE, SU_SPLIT_KEY, SU_SPLIT_TRACK, SU_MENV, SU_POLY = SU_MENV + 4, SU_TRIG_POS,
       SU_PORTA = SU_TRIG_POS + SU_TRACKS, SU_LEGATO = SU_PORTA + SU_TRACKS,   /* KIT > TRIG: PORTAMENTO, then LEGATO AMP, FILT, LFO, six of each */
       SU_MUTE = SU_LEGATO + 3 * SU_TRACKS,
       SU_PAT_BANK = SU_MUTE + SU_TRACKS, SU_PAT_NUMBER, SU_PAT_NOW, SU_PAT_LINK,
       SU_TR, SU_TR_TRACK = SU_TR + 1, SU_TR_SCALE = SU_TR_TRACK + SU_TRACKS, SU_TR_KEY = SU_TR_SCALE + SU_TRACKS,   /* TRANSPOSE: the pattern's, then six of each */
       SU_JOY = SU_TR_KEY + SU_TRACKS,   /* KIT ASSIGN's joystick, 26 a track: JOY R, L, U, D x two rows x PAGE, DEST, ADD, then MIRR R/L and U/D */
       SU_JOY_PER = 26, SU_JOY_MIRR = 24, SU_SWING = SU_JOY + SU_JOY_PER * SU_TRACKS,
       SU_ARP,   /* the arpeggiators, nine a track: MODE, SPD, PLAY, OJMP, RNGE, LEN, TRIG AMP, TRIG FILT, TRIG LFO */
       SU_ARP_PER = 9, SU_PARAMS = SU_ARP + SU_ARP_PER * SU_TRACKS };
enum { A_MODE, A_SPD, A_PLAY, A_OJMP, A_RNGE, A_LEN, A_TRIG };

/* Implemented by the plug-in, called on the main thread. */
void mt_ui_begin(const clap_plugin_t *p, int id);
void mt_ui_set(const clap_plugin_t *p, int id, double value);   /* outside begin/end it is one whole gesture */
void mt_ui_end(const clap_plugin_t *p, int id);
void mt_ui_try(const clap_plugin_t *p, int id, double value);   /* sounds at once, but the host does not know: no gesture, no automation */
void mt_ui_tried(const clap_plugin_t *p);                       /* what was tried stays: the host reads the values again */
void mt_ui_pattern_changed(const clap_plugin_t *p, const char *what);   /* one undo step, named, unless a change is open */
void mt_ui_change_begin(const clap_plugin_t *p);   /* the edits until mt_ui_change_end are one undo step */
void mt_ui_change_end(const clap_plugin_t *p);
void mt_ui_change_cancel(const clap_plugin_t *p);   /* host state already replaced the edit */
void mt_ui_rec(const clap_plugin_t *p, bool on);   /* off ends the pass: one undo step */
void mt_ui_rec_turn(const clap_plugin_t *p, int id, double value);   /* sounds, and locks the nearest step */
void mt_ui_rec_hold(const clap_plugin_t *p, int id, double value);   /* locks every step the playhead comes to, until id -1 */
bool mt_ui_resize(const clap_plugin_t *p, int percent);   /* asks the host for the editor at this size; false if it won't */
uint32_t mt_ui_logical_width(const clap_plugin_t *p);
#if defined(_WIN32)
void mt_ui_monitor_scale(const clap_plugin_t *p, double scale);
#endif
void mt_ui_resized(const clap_plugin_t *p);   /* the editor's new size has settled: the host should save it */
bool mt_ui_keys_off(const clap_plugin_t *p);   /* KEYBOARD CAPTURE starts off in this instance's editor */
void mt_ui_keep_keys(const clap_plugin_t *p, bool on);   /* DEFAULT: it starts so from now on; the host should save it */
bool mt_ui_close_by_window(const clap_plugin_t *p);   /* this host notices only its window's own close button */
bool mt_ui_close(const clap_plugin_t *p);   /* asks the host to close the editor, which it may do at once; false if it won't */
void mt_ui_cycle(const clap_plugin_t *p, int spd, int mult, char *out, uint32_t cap);   /* an LFO's cycle as a note value that fits a tab; hidden: "" */
bool mt_ui_cycle_from(const clap_plugin_t *p, const char *text, int mult_now, int *spd, int *mult);   /* the SPD and MULT nearest to a typed one */
bool mt_ui_precise(const clap_plugin_t *p, int id);   /* the knob reads in real units too, in brackets */
int mt_ui_beside(const clap_plugin_t *p, int id);     /* the parameter that such a text also comes from, or -1 */
void mt_ui_text(const clap_plugin_t *p, int id, double v, double by, char *out, uint32_t cap);    /* as value_to_text; by: that parameter's value */
bool mt_ui_value(const clap_plugin_t *p, int id, const char *text, double by, double *v);         /* as text_to_value */
bool mt_ui_pattern_has(const clap_plugin_t *p, int k);   /* it has a trig, a lock, a length other than 16 or a speed other than 1X */
void mt_ui_copy_pattern(const clap_plugin_t *p, int k);
void mt_ui_paste_pattern(const clap_plugin_t *p, int k);   /* replaces all of it: one undo step */
bool mt_ui_precise_hidden(void);          /* a setting, every instance's: no text in brackets but the unit's own */
void mt_ui_hide_precise(bool hide);       /* and every instance's host reads its texts again */
void mt_ui_set_length(const clap_plugin_t *p, int length);   /* fills pages it reaches, as the unit does */
bool mt_ui_page_empty(const clap_plugin_t *p, int page);   /* no trig and no lock on it, past the length too */
void mt_ui_copy_lists(const clap_plugin_t *p, const MtPattern *q, int first, int count, MtListStep *dst);
void mt_ui_paste_lists(const clap_plugin_t *p, const MtPattern *q, int first, int count, const MtListStep *src);
int mt_ui_set_lock(const clap_plugin_t *p, MtPattern *q, int step, int id, int value);
void mt_ui_copy_page(const clap_plugin_t *p, int page);
void mt_ui_paste_page(const clap_plugin_t *p, int page, bool locks_only);   /* locks_only: the trigs stay */
int mt_ui_bipolar(const clap_plugin_t *p, int id);
int mt_ui_unused(const clap_plugin_t *p, int id);
bool mt_ui_onoff(const clap_plugin_t *p, int id);
double mt_ui_snap(const clap_plugin_t *p, int id, double value);   /* two stops on SYN's ON/OFF dials */
int mt_ui_machine(const clap_plugin_t *p);   /* MT_SIN.. of mono_track.h */
const char *mt_ui_machine_name(int machine);   /* "SWAVE SAW"; NULL past the last */
/* Mono Track SUPER: an editor is one track's. */
bool mt_ui_expanded(const clap_plugin_t *p);
int mt_ui_arp_length(const clap_plugin_t *p);
int mt_ui_tracking(const clap_plugin_t *p, int id);
void mt_ui_tracking_set(const clap_plugin_t *p, int id, int value);
bool mt_ui_extended(const clap_plugin_t *p);
void mt_ui_set_extended(const clap_plugin_t *p, bool enabled);
bool mt_ui_extended_knob(const clap_plugin_t *p, int id);
int mt_ui_track(const clap_plugin_t *p);                   /* which, 0-5; -1 for a plug-in of one track */
const clap_plugin_t *mt_ui_channel(const clap_plugin_t *p, int t);   /* a strip's track, for LEVEL gestures without changing EDIT TRACK */
double mt_ui_level_mod(const clap_plugin_t *p);
int mt_ui_scale_page(const clap_plugin_t *p);             /* the window's SCALE page, 0-3 */
void mt_ui_set_scale_page(const clap_plugin_t *p, int page);
int mt_ui_take_setup(const clap_plugin_t *p);
void mt_ui_show_track(const clap_plugin_t *p, int track, int setup);  /* asks for that track's editor in this one's place: this one is destroyed soon after */
void mt_ui_set_machine(const clap_plugin_t *p, int machine, bool reset_track);   /* SYN by default, all seven data pages on request */
#define MT_UI_SYSEX 16384   /* room for a kit's or a pattern's dump */
int mt_ui_sysex_import(const clap_plugin_t *p, const uint8_t *bytes, size_t n);   /* a .syx file's kits, patterns and DigiPRO waveforms into the unit's memory; how many were taken. One kit alone is loaded too; the editor is made anew soon after */
enum { MT_SX_ALL, MT_SX_KITS, MT_SX_PAT_KITS, MT_SX_PATTERNS };
/* One file, kits first. lo and hi are zero-based and inclusive, ignored for MT_SX_ALL. The caller frees the bytes. */
uint8_t *mt_ui_sysex_bulk(const clap_plugin_t *p, int what, int lo, int hi, size_t *size);
uint64_t mt_ui_track_mask(const clap_plugin_t *p, int which);   /* the shown pattern's slide (0) or swing (1) track of this track, a bit a step; 0 for a plug-in of one track */
void mt_ui_track_toggle(const clap_plugin_t *p, int which, int step);   /* a step of it switched: an undo step */
int mt_ui_kit(const clap_plugin_t *p);                 /* the number of the kit being played, 0-127; -1 for a plug-in of one track */
bool mt_ui_kit_load(const clap_plugin_t *p, int n);    /* kit n of the memory is played; false if nothing was put there. The editor is made anew soon after */
bool mt_ui_kit_save(const clap_plugin_t *p, int n);    /* the kit being played is saved as kit n */
bool mt_ui_kit_clear(const clap_plugin_t *p, int n);   /* kit n of the memory is emptied (the unit's CLEAR KIT); the kit being played stays */
/* Links are shared by both ranges. -1 leaves the playing kit alone. */
enum { MT_KITS = 128, MT_KIT_NAME = 11 };
bool mt_ui_kit_info(const clap_plugin_t *p, int n, char *name);  /* optional name has MT_KIT_NAME + 1 bytes */
int mt_ui_pattern_kit(const clap_plugin_t *p, int pattern);
bool mt_ui_link_kit(const clap_plugin_t *p, int pattern, int kit);
bool mt_ui_save_link(const clap_plugin_t *p, int pattern, int kit);
bool mt_ui_pattern_occupied(const clap_plugin_t *p, int pattern);   /* whole slot, including links, scenes and imported MIDI data */
bool mt_ui_pattern_content(const clap_plugin_t *p, int pattern);    /* grid fill, separate from the kit dot */
bool mt_ui_pattern_trigs(const clap_plugin_t *p, int pattern);      /* OS test for a queued kit change */
int *mt_ui_grid_cursor(const clap_plugin_t *p);    /* survives a rebuild during linked playback, -1 if closed */
void mt_ui_grid_set(const clap_plugin_t *p, int id, int value);
/* File review. Source indexes and destinations are zero based. Only
 * selected, dest and include_kits are edited while the panel is open. */
enum { MT_IN_KIT, MT_IN_PATTERN, MT_IN_WAVE, MT_IN_KINDS };
typedef struct {
   int version, dest, kit, steps;  /* version 0 absent, kit -1 unlinked */
   bool selected, keep_link;   /* a short pattern ending before its kit number */
   char name[MT_KIT_NAME + 1];
} MtImportItem;
typedef struct {
   MtImportItem item[MT_IN_KINDS][UI_PATTERNS];
   int count[MT_IN_KINDS], skipped, repeats, partial, playing, current;
   bool occupied[MT_IN_KINDS][UI_PATTERNS], include_kits;
   char kit_name[MT_KITS][MT_KIT_NAME + 1];
   int links[UI_PATTERNS];
} MtImport;
typedef struct {
   int source[MT_IN_KINDS][UI_PATTERNS];    /* destination -> selected source, -1 unused */
   int link[UI_PATTERNS];                   /* source pattern -> new kit number */
   bool needed[MT_KITS], missing[UI_PATTERNS], existing[UI_PATTERNS], conflict[MT_IN_KINDS][UI_PATTERNS];
   bool referenced[MT_KITS];                /* do not auto-place over an existing or unresolved link */
   int collision;                          /* first unresolved link receiving a different kit, -1 if none */
   int count[MT_IN_KINDS], total, replacements, affected, unresolved, load;
} MtImportMap;
MtImport *mt_ui_import_read(const clap_plugin_t *p, const uint8_t *bytes, size_t size);  /* caller frees */
bool mt_ui_import_map(const MtImport *file, MtImportMap *map);   /* false if empty or invalid */
int mt_ui_import_apply(const clap_plugin_t *p, const MtImport *file, bool load);
/* A file and its compatibility report come from the same export.
 * Preparing a file is read-only. Save the working kit after a successful
 * write only, provided it still matches the reviewed image. */
enum { MT_SX_ONE_KIT = MT_SX_PATTERNS + 1, MT_SX_ONE_PATTERN };
enum { MT_SX_LOCKS = 62, MT_SX_CHORDS = 192 };
typedef struct {
   bool included, missing, unlinked, used, unsaved;
   int kit, locks, notes, length[SU_TRACKS], speed[SU_TRACKS], machine[SU_TRACKS];
   uint64_t dropped[SU_TRACKS], reserved[SU_TRACKS];    /* bit = page * 8 + parameter, including MIDI */
   uint16_t *omitted;    /* note << 9 | track << 6 | step, after MT_SX_CHORDS */
   int swing, file_swing, arp_speed[SU_TRACKS], arp_len[SU_TRACKS], file_speed[SU_TRACKS], file_len[SU_TRACKS];
   unsigned rhythm;      /* tracks with edits beyond the first 16 rhythm steps */
} MtPatternReport;
typedef struct {
   uint8_t *bytes;
   size_t size;
   int playing;
   bool store, with_kits, extended, wide, has_digipro;
   uint64_t user_waves, used_waves;
   unsigned tracking;
   MtPatternReport pattern[UI_PATTERNS];
} MtExport;
MtExport *mt_ui_export_make(const clap_plugin_t *p, int what, int lo, int hi);
bool mt_ui_export_store(const clap_plugin_t *p, const MtExport *file);
void mt_ui_export_free(MtExport *file);
const char *mt_ui_export_label(int machine, int id);
/* The unit's SUPER COPY between tracks: t is the track whose cell was used, in the pattern its editor shows. */
enum { MT_CP_TRACK, MT_CP_MELODY, MT_CP_MACHINE, MT_CP_KINDS };
int mt_ui_track_clip(const clap_plugin_t *p, int what);   /* the track it was copied from, 0-5; -1 nothing copied */
void mt_ui_track_copy(const clap_plugin_t *p, int t, int what);
void mt_ui_track_paste(const clap_plugin_t *p, int t, int what);   /* MELODY: trigs and notes, its locks cleared first */
void mt_ui_track_clear(const clap_plugin_t *p, int t, int what);   /* TRACK: its steps; MELODY: CLEAR LOCKS; MACHINE: GND SIN anew */
void mt_ui_clear_pattern(const clap_plugin_t *p, int k);   /* CLEAR PATTERN, its kit kept; at PER TRACK this track's part only */
int mt_ui_waves(const clap_plugin_t *p);   /* how many of the 64 DigiPRO places hold a user's waveform */
uint8_t *mt_ui_sysex_waves(const clap_plugin_t *p, size_t *size);   /* the user's waveforms as their dumps (a buffer to free; NULL with none) */
void mt_ui_waves_erase(const clap_plugin_t *p);   /* the factory's waveforms again: one undo step */
/* DigiPRO Manager. Slots are zero based. The editor numbers them 01–64. */
enum { MT_WAVE_SLOTS = 64, MT_WAVE_CYCLE = 1024, MT_WAVE_DUMP = 19 + 2044 * 3 / 7 * 8 };
typedef struct {
   int slot, octave;
   bool automatic, open;
#ifndef __APPLE__
   char folder[4096];   /* last SysEx folder for this instance, shared across editor rebuilds */
#endif
} MtWaveBrowser;
MtWaveBrowser *mt_ui_wave_browser(const clap_plugin_t *p);   /* main thread, shared by the six editors */
bool mt_ui_wave_info(const clap_plugin_t *p, int slot, char label[5], float *cycle);   /* true for a user slot */
bool mt_ui_wave_rename(const clap_plugin_t *p, int slot, const char *name);
bool mt_ui_wave_move(const clap_plugin_t *p, int from, int to);   /* swap if both hold user waves */
bool mt_ui_wave_erase(const clap_plugin_t *p, int slot);
int mt_ui_wave_source(const uint8_t *msg, size_t n, char label[5]);   /* -1 for an invalid dump */
bool mt_ui_wave_replace(const clap_plugin_t *p, int slot, const uint8_t *msg, size_t n);
bool mt_ui_wave_dump(const clap_plugin_t *p, int slot, uint8_t out[MT_WAVE_DUMP]);
bool mt_ui_wave_play(const clap_plugin_t *p, int slot, int octave);   /* C2–C5, slot -1 stops */
bool mt_ui_wave_playing(const clap_plugin_t *p);
int mt_ui_sysex_pattern(const clap_plugin_t *p, uint8_t *out);   /* the pattern playing as its dump (MT_UI_SYSEX bytes at most); 0 for a plug-in of one track */
/* Mono Super's own parameter k (SU_..), from any track's editor; for a plug-in of one track there is none (hi 0). */
int mt_ui_own_hi(const clap_plugin_t *p, int k);       /* its largest value; they all start at 0 and go by whole steps */
int mt_ui_own_def(const clap_plugin_t *p, int k);
int mt_ui_own(const clap_plugin_t *p, int k);
uint64_t mt_ui_env(const clap_plugin_t *p);   /* the two sounding ADSRs, one byte per knob, track 1 in the low half */
void mt_ui_own_begin(const clap_plugin_t *p, int k);   /* as mt_ui_begin, mt_ui_set and mt_ui_end: the host is told, as of a knob */
void mt_ui_own_set(const clap_plugin_t *p, int k, int v);
void mt_ui_own_end(const clap_plugin_t *p, int k);
void mt_ui_own_text(const clap_plugin_t *p, int k, int v, char *out, uint32_t cap);   /* a joystick row's DEST by its parameter's name */
bool mt_ui_own_value(const clap_plugin_t *p, int k, const char *text, double *v);
void mt_ui_meter(const clap_plugin_t *p, float peak[SU_TRACKS][2]);   /* each track's largest output sample since the last call, 1 full scale */
/* The arpeggiators use track 1's pattern even at PER TRACK. Keep that pattern for the duration of an edit.
 * The rhythm track has 16 or 64 steps. -1 is a rest, else the offset + 64. */
int mt_ui_arp_pattern(const clap_plugin_t *p);
int mt_ui_arp_step(const clap_plugin_t *p, int pattern, int i);
void mt_ui_arp_step_set(const clap_plugin_t *p, int pattern, int i, int v);   /* an undo step, unless a change is open */
int mt_ui_sysex_kit(const clap_plugin_t *p, uint8_t *out);   /* the kit being played, saved in the memory, as its dump (MT_UI_SYSEX bytes at most); 0 for a plug-in of one track */

/* Editors work in the same design coordinates on every host. */
#if defined(__APPLE__)
#define MT_WINDOW_API CLAP_WINDOW_API_COCOA
#elif defined(_WIN32)
#define MT_WINDOW_API CLAP_WINDOW_API_WIN32
/* Keep the embedded window when changing the track it displays. */
void mt_gui_rebind(void *gui, const clap_plugin_t *p, MtUi *ui);
#ifdef MT_VST3
void *mt_vst3_window(const clap_plugin_t *instrument);
void mt_vst3_drag(const clap_plugin_t *track);
bool mt_gui_host_key(void *gui, bool down, uint16_t ch, int code, unsigned mods);
void mt_gui_host_focus(void *gui, bool focused);
bool mt_gui_host_wheel(void *gui, double distance);
#endif
#else
#define MT_WINDOW_API CLAP_WINDOW_API_X11
void mt_gui_pump(void *gui, clap_id timer);
const clap_host_t *mt_ui_host(const clap_plugin_t *p);
#endif
enum { MT_GUI_W = 1368, MT_GUI_H = 552 };   /* 388 before 0.23.0, when the trig lanes came above the pads; 432 before Mono Super 0.16.0, when the six tracks came under them */
void mt_gui_read_settings(void);
uint32_t mt_gui_default_width(void);   /* what the user set for new instances, or MT_GUI_W; reads the settings file */
void *mt_gui_create(const clap_plugin_t *p, MtUi *ui);
void mt_gui_destroy(void *gui);
bool mt_gui_set_parent(void *gui, void *parent);
void mt_gui_set_size(void *gui, uint32_t w, uint32_t h);
int mt_gui_dragged(void *gui, uint32_t width, uint32_t height);   /* proposed size, returns 1 for width, 2 height, 3 corner, 0 to fit */
void mt_gui_resized(void *gui);   /* the host gave it a new size */
void mt_gui_loaded(void *gui);   /* a state was loaded under it */
void mt_gui_show(void *gui);
void mt_gui_hide(void *gui);

#endif
