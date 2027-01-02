/* Record the gestures a host actually receives. Replay the two ends of
 * each edit via the public parameter interfaces, never the editor.
 * SPDX-License-Identifier: GPL-3.0-only */
enum { FILTER_BASE = 16 };
#include "state_stream.h"
static double read_value(ParamID id);
static void pump(void);
static struct {
   ParamID id;
   bool watch, open;
   int begins, values, ends, restarts, dirty;
   double before[8], after[8];
} edits;
static void watch_edits(ParamID id) {
   memset(&edits,0,sizeof edits);
   edits.watch = true;
   edits.id = id;
}
static void observe_begin(ParamID id) {
   if (!edits.watch) return;
   CHECK(id == edits.id && !edits.open && edits.begins < 8,"unexpected begin %u",id);
   edits.before[edits.begins++] = read_value(id);
   edits.open = true;
}
static void observe_move(ParamID id, double plain) {
   if (!edits.watch) return;
   CHECK(id == edits.id && edits.open,"move outside gesture %u",id);
   ++edits.values;
   edits.after[edits.ends] = plain;
}
static void observe_end(ParamID id) {
   if (!edits.watch) return;
   CHECK(id == edits.id && edits.open,"unmatched end %u",id);
   edits.open = false;
   ++edits.ends;
}
static bool clap_move(const clap_output_events_t *out, const clap_event_header_t *event) {
   (void)out;
   if (event->type == CLAP_EVENT_PARAM_VALUE) {
      const clap_event_param_value_t *e = (const void *)event;
      observe_move(e->param_id,e->value);
   } else if (event->type == CLAP_EVENT_PARAM_GESTURE_BEGIN || event->type == CLAP_EVENT_PARAM_GESTURE_END) {
      const clap_event_param_gesture_t *e = (const void *)event;
      if (event->type == CLAP_EVENT_PARAM_GESTURE_BEGIN) observe_begin(e->param_id);
      else observe_end(e->param_id);
   }
   return true;
}
static void flush_gestures(void) {
   if (vst) return;
   const clap_output_events_t out = {NULL,clap_move};
   pair.params->flush(pair.p,NULL,&out);
}
static uint32_t move_count(const clap_input_events_t *in) { (void)in; return 1; }
static const clap_event_header_t *move_event(const clap_input_events_t *in, uint32_t i) { return i ? NULL : in->ctx; }
static void replay(double plain) {
   int before = edits.begins;
   if (vst) {
      const double x = pair.edit->lpVtbl->plainParamToNormalized(pair.edit,edits.id,plain);
      CHECK(!pair.edit->lpVtbl->setParamNormalized(pair.edit,edits.id,x),"host undo/redo");
   } else {
      clap_event_param_value_t e = {{sizeof e,0,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_PARAM_VALUE,0},
         edits.id,NULL,-1,-1,-1,-1,plain};
      const clap_input_events_t input = {&e,move_count,move_event};
      pair.params->flush(pair.p,&input,NULL);
   }
   pump();
   flush_gestures();
   CHECK(edits.begins == before && fabs(read_value(edits.id)-plain)<1e-6,
         "unexpected edit or incorrect value on replay: %g, expected %g",read_value(edits.id),plain);
}
static void gesture_test(void) {
   pump();
   flush_gestures();
   /* BASE changes another dial's text. Run enough blocks to exercise
    * several text refreshes while the mouse is still down. */
   ProcessSetup setup = {0,V_F32,256,48000};
   if (vst) {
      CHECK(!pair.proc->lpVtbl->setupProcessing(pair.proc,&setup) &&
            !pair.c->lpVtbl->setActive(pair.c,true) && !pair.proc->lpVtbl->setProcessing(pair.proc,true),"start drag audio");
   }
   watch_edits(FILTER_BASE);
   const double original = read_value(FILTER_BASE);
   const int sign = original < 64 ? -1 : 1;
   parent_input(DOWN,529,102);
   pump(); flush_gestures();
   for (int i = 1; i <= 15; ++i) {
      parent_input(DRAG,529,102+sign*4*i);
      if (vst) {
         ProcessData data = {.symbolicSampleSize=V_F32,.numSamples=256};
         for (int j = 0; j < 12; ++j) CHECK(!pair.proc->lpVtbl->process(pair.proc,&data),"drag audio");
      }
      /* Allow the controller's UI timer to run even when a redraw
       * consumed an entire iteration of the host event loop. */
      for (int j = 0; j < 12; ++j) {
         pump(); flush_gestures();
         if (edits.values >= i) break;
      }
      CHECK(edits.begins == 1 && edits.open && !edits.ends && edits.values == i &&
            !edits.restarts && !edits.dirty,"split or missing edit on move %d (%d/%d/%d, refresh %d, dirty %d)",
            i,edits.begins,edits.values,edits.ends,edits.restarts,edits.dirty);
   }
   parent_input(UP,529,102+sign*60);
   pump(); flush_gestures();
   if (vst) CHECK(!pair.proc->lpVtbl->setProcessing(pair.proc,false) && !pair.c->lpVtbl->setActive(pair.c,false),"end drag audio");
   double final = read_value(FILTER_BASE);
   CHECK(edits.ends == 1 && !edits.open && fabs(original-edits.before[0])<1e-6 &&
         fabs(final-edits.after[0])<1e-6 && fabs(final-original)>10,"incomplete drag");
   replay(original);
   replay(final);
   if (vst) {
      /* Two whole drags between controller timer ticks. */
      for (int i = 0; i < 2; ++i) {
         parent_input(DOWN,529,102);
         parent_input(DRAG,529,102+sign*12);
         parent_input(UP,529,102+sign*12);
      }
      pump();
      CHECK(edits.begins == 3 && edits.ends == 3 && edits.values == 17 &&
            fabs(edits.before[1]-final)<1e-6 && fabs(edits.before[2]-edits.after[1])<1e-6 &&
            fabs(edits.after[2]-read_value(FILTER_BASE))<1e-6,"rapid drags lost their boundaries");
      replay(edits.before[2]); replay(edits.before[1]);
      replay(edits.after[1]); replay(edits.after[2]);
   }
#ifdef _WIN32
   int ended = edits.ends;
   parent_input(DOWN,529,102);
   parent_input(DRAG,529,102-sign*17);
   pump(); flush_gestures();
   CHECK(GetCapture() == child_window() && ReleaseCapture(),"take capture during knob drag");
   SendMessageW(child_window(),WM_CANCELMODE,0,0);
   parent_input(UP,529,102-sign*17);
   pump(); flush_gestures();
   CHECK(!edits.open && edits.ends == ended+1 && edits.begins == edits.ends,"capture loss or late up");
#endif
   replay(original);
   edits.watch = false;
   printf("PASS %s knob gesture, 15 updates and host undo/redo\n",vst ? "VST3" : "CLAP");
}
static State project_snapshot(void) {
   static Steinberg_IBStreamVtbl api = {.read = stream_read, .write = stream_write};
   State snapshot = {{&api},0,0,0,NULL};
   CHECK(!pair.c->lpVtbl->getState(pair.c,&snapshot.stream),"editor snapshot");
   return snapshot;
}
/* The DAW can take the view away before button-up. */
static double interrupted_value;
static void interrupted_drag(void) {
   pump(); flush_gestures();
   watch_edits(FILTER_BASE);
   const double original = read_value(FILTER_BASE);
   parent_input(DOWN,529,102);
   parent_input(DRAG,529,original < 64 ? 89 : 115);
#ifdef __linux__
   pump();  /* deliver queued X events */
#endif
   flush_gestures();
   interrupted_value = read_value(FILTER_BASE);
   /* The move may still be queued until the next timer or removal. */
   CHECK(edits.open && edits.begins == 1 && edits.values <= 1 && original != interrupted_value,
         "start interrupted drag %d/%d/%d, %g -> %g",edits.begins,edits.values,edits.ends,original,interrupted_value);
}
static void check_interrupted_drag(void) {
   flush_gestures();
   CHECK(!edits.open && edits.begins == 1 && edits.values == 1 && edits.ends == 1 &&
         fabs(edits.after[0]-interrupted_value) < 1e-6,
         "interrupted drag %d/%d/%d, final %g expected %g",edits.begins,edits.values,edits.ends,
         edits.after[0],interrupted_value);
   edits.watch = false;
}
static void recall(State *snapshot) {
   snapshot->at = 0;
   CHECK(!pair.c->lpVtbl->setState(pair.c,&snapshot->stream),"host restore");
   pump();
   State check = project_snapshot();
   CHECK(check.size == snapshot->size && !memcmp(check.data,snapshot->data,check.size),"inexact editor restore");
   free(check.data);
}
static void lock_test(void) {
   if (!vst) return;
   State before = project_snapshot();
   double value = read_value(FILTER_BASE);
   watch_edits(FILTER_BASE);
   for (int x = 43; x <= 97; x += 54) {
      parent_input(RIGHT_DOWN,x,373);
      parent_input(RIGHT_UP,x,373);
      pump();
   }
   parent_input(DOWN,529,102);
   pump();
   for (int i = 1; i <= 6; ++i) {
      parent_input(DRAG,529,102-5*i);
      pump();
   }
   parent_input(UP,529,72);
   pump();
   State locked = project_snapshot();
   CHECK((locked.size != before.size || memcmp(locked.data,before.data,before.size)) &&
         read_value(FILTER_BASE) == value && !edits.begins && edits.dirty == 1,
         "two-step lock drag touched the knob or sent %d dirty notifications",edits.dirty);
   /* Lock both pads at the lower end. A second drag against the
    * same stop leaves every byte as it was. */
   State limit;
   for (int i = 0; i < 2; ++i) {
      parent_input(DOWN,529,102);
      parent_input(DRAG,529,333);
      parent_input(UP,529,333);
      pump();
      State now = project_snapshot();
      if (!i) limit = now;
      else {
         CHECK(limit.size == now.size && !memcmp(limit.data,now.data,now.size),"identical locks changed state");
         free(now.data);
      }
   }
   free(limit.data);
   CHECK(edits.dirty == 2,"identical locks sent another edit (%d total)",edits.dirty);
   recall(&before);
   recall(&locked);
   recall(&before);
   CHECK(!edits.begins && edits.dirty == 2,"restore produced new history");
   edits.watch = false;
   free(before.data);
   free(locked.data);
   puts("PASS VST3 multi-step lock drag, state undo and redo");
}

static void routing_test(void) {
   if (!vst) return;
   watch_edits(MACHINE_ID+2);   /* OUT CD, track 1 */
   for (int press = 0; press < 2; ++press) {
      parent_input(DOWN,104,478);
      parent_input(UP,104,478);
   }
   pump();
   CHECK(edits.begins == 2 && edits.ends == 2 && edits.values == 2 &&
         edits.before[0] == 0 && edits.after[0] == 1 && edits.before[1] == 1 && edits.after[1] == 0,
         "two output toggles became %d/%d/%d",edits.begins,edits.values,edits.ends);
   replay(1); replay(0);
   edits.watch = false;
}
