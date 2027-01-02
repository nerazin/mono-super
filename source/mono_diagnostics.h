/* Private, local measurements in the opt-in Windows test instrument.
 * No recording of audio, MIDI, key codes, text, paths or parameter values.
 * SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#ifdef MT_DIAGNOSTICS
#include <stdatomic.h>

enum { MT_DIAG_QUEUE = 256, MT_DIAG_BUCKETS = 101 };
typedef struct {
   uint64_t frames, ticks, adapter, end;
   double rate, worst;
   unsigned blocks, min, max, playing, events, overruns, bits, outputs;
   unsigned hist[MT_DIAG_BUCKETS];
   bool visible, offline;
} MtTiming;
typedef struct {
   unsigned paints, reused, ticks, focusIn, focusOut, hostFocus, presses[2], releases[2], took[2], repeats;
   unsigned clicks, captures, unknown, grid, cancel, applied;
   unsigned reserved, shortcutDown, shortcutUp, shortcutRepeat, anonymousUp, unknownUp;
   unsigned switches, refreshes, focusLost, repaints;
   unsigned nativeWheel, hostWheel, horizontal, accepted, partial, reverse, held, fast;
   unsigned resize[4], requestW, requestH, resultW, resultH, setSize, distorted;
   double paintMs, maxPaint, tickMs, raw, motion, maxGain, maxDelta;
} MtUiTiming;
typedef struct {
   _Atomic unsigned state, head, tail, dropped;  /* 0 unarmed, 1 hidden, 2 visible */
   uint64_t hz, origin;
   MtTiming queue[MT_DIAG_QUEUE], accumulating;
   uint64_t adapterStart;
   unsigned outputs;
   /* Below here, only the UI thread reads or writes. */
   unsigned id;
   uint64_t next, last;
   bool temp, started, written;
   const char *family; /* fixed category, never the supplied name */
   MtUiTiming ui;
} MtDiagnostics;
MtDiagnostics *mt_diag_track(const clap_plugin_t *track);
MtDiagnostics *mt_diag_instrument(const clap_plugin_t *instrument);
uint64_t mt_diag_clock(void);
void mt_diag_init(MtDiagnostics *d);
void mt_diag_host(MtDiagnostics *d, const char *name);
void mt_diag_stop(MtDiagnostics *d);
bool mt_diag_folder(void *gui);
#endif
