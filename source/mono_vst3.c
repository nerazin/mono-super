/* Mono Super VST3. A single-component instrument. Both formats link
 * the same C engine, editor and state codec. No installed CLAP needed.
 * SPDX-License-Identifier: GPL-3.0-only */
#include <clap/clap.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include "mono_version.h"
#include "mono_diagnostics.h"
#include "vst3/api.h"

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#elif defined(_WIN32)
#include "mono_track_ui.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

void mt_vst3_edits(const clap_plugin_t *, const clap_output_events_t *);

/* 0..4095 are Super's sparse, persistent CLAP IDs. The extra hidden
 * lanes carry pitch wheel and CC 1/2 on all channels, CC 3 on 1..6.
 * MIDI controller events arrive in parameter queues in VST3. */
enum { V_MIDI = 4096, V_CC_COUNT = 16 * 3 + 6, V_IDS = V_MIDI + V_CC_COUNT };
enum { V_UNITS = 256 };
typedef struct { int32_t parent; char name[32]; } Group;
typedef struct {
   double lo, hi;
   int index;                   /* one-based, zero means no such parameter */
   bool stepped;
   _Atomic bool pending;        /* controller update awaiting processor data */
   double display;              /* main thread only */
} Control;

typedef union {
   clap_event_header_t header;
   clap_event_param_value_t param;
   clap_event_midi_t midi;
   clap_event_note_t note;
   clap_event_midi_sysex_t sysex;
} Input;
typedef struct {
   IParamValueQueue *queue;      /* NULL is the note list */
   ParamID id;
   int index, count, order;
   uint32_t time;
   double value;
} Cursor;
typedef struct {
   Cursor heap[V_IDS + 1];
   uint32_t count, next;
   int queues, frames;
   IEventList *notes, *replies;
   Event note;
   Input current;
} Block;

typedef struct Instrument Instrument;
typedef struct {
   IPluginFactory3 factory;
   _Atomic uint32_t refs;
#if defined(__linux__)
   Linux_IRunLoop *context;
#endif
} Factory;
typedef struct {
   IPlugView view;
   _Atomic uint32_t refs;
   Instrument *s;
   IPlugFrame *frame;
   bool created, attached;
#if !defined(__APPLE__)
   IPlugViewContentScaleSupport density;
   double scale;
#endif
} Editor;

struct Instrument {
   IComponent component;
   IAudioProcessor processor;
   IEditController controller;
   IMidiMapping mapping;
   IUnitInfo groups;
   IProcessContextRequirements requirements;
   _Atomic uint32_t refs;
   clap_host_t host;
   const clap_plugin_t *p;
   const clap_plugin_gui_t *gui;
   const clap_plugin_state_t *state;
   const clap_plugin_params_t *params;
   int controls;
   Group units[V_UNITS];
   int unit_count, selected;
   Control control[V_IDS];
   _Atomic int midi[V_CC_COUNT];
   IComponentHandler *handler;
   Editor *editor;
   _Atomic bool callback, edits, dirty;
   _Atomic int restart;
   bool dispatching;
   unsigned gestures;           /* open beginEdit/endEdit pairs on the controller thread */
   ProcessSetup setup;
   bool active;
   _Atomic bool processing;
   bool input, output[3], notes, replies;
   Block block;
   void *discard;
   double bpm;
   int64_t steady;
#if defined(__APPLE__)
   CFRunLoopTimerRef timer;
#elif defined(_WIN32)
   HWND timer;
#else
   Linux_ITimerHandler tick;
   Linux_IRunLoop *context, *loop;
   bool timer;
#endif
};

#define OWNER(t, ptr, member) ((t *)((char *)(ptr) - offsetof(t, member)))
#define COMPONENT(ptr) OWNER(Instrument, ptr, component)
#define CONTROLLER(ptr) OWNER(Instrument, ptr, controller)
#define PROCESSOR(ptr) OWNER(Instrument, ptr, processor)

static Result VCALL query(void *self, const UID iid, void **out);
static uint32_t VCALL retain(void *self);
static uint32_t VCALL drop(void *self);
static void dispatch(Instrument *s);
static void stop_clock(Instrument *s);
static bool start_clock(Instrument *s);
static Result VCALL detach(void *self);
static IPlugView *VCALL create_view(void *self, const char *name);
static Result VCALL handler_set(void *self, IComponentHandler *handler);

static double unit(double v) { return !isfinite(v) || v < 0 ? 0 : v > 1 ? 1 : v; }
static Control *control(Instrument *s, ParamID id) {
   return id < V_IDS && s->control[id].index ? &s->control[id] : NULL;
}
static double normalize(const Control *c, double v) {
   return c ? unit((v - c->lo) / (c->hi - c->lo)) : 0;
}
static double expand(const Control *c, double v) {
   if (!c) return 0;
   double x = c->lo + unit(v) * (c->hi - c->lo);
   return c->stepped ? round(x) : x;
}

#include "vst3/parameters.h"
#include "vst3/process.h"
#include "vst3/editor.h"
#include "vst3/component.h"
