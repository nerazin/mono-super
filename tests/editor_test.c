/* Exercise the native editor through both shipping binaries.
 * SPDX-License-Identifier: GPL-3.0-only */
#include "host.h"
#include "window.h"
enum { LEVEL_ID = 56, MACHINE_ID = 1536, EDIT_ID = 1536+31 };
static Pair pair;
static bool vst;
#include "gestures.h"
static int refs, started, moved, ended, restarts;
static double last_level;
static uint32_t VCALL add(void *self) { (void)self; return ++refs; }
static uint32_t VCALL drop(void *self) { (void)self; CHECK(refs > 0,"unbalanced host release"); return --refs; }
static Result VCALL query(void *,const UID,void **);
static int resizes;
static bool decline;
static Result VCALL resize(void *self, IPlugView *v, ViewRect *r) {
   (void)self;
   ++resizes;
   if (decline) return NO;
#if !defined(__APPLE__)
   parent_size(r->right,r->bottom);
#endif
   return v->lpVtbl->onSize(v,r);
}
static Result VCALL begin(void *self, ParamID id) { (void)self; observe_begin(id); if (id == LEVEL_ID) ++started; return OK; }
static Result VCALL end(void *self, ParamID id) { (void)self; observe_end(id); if (id == LEVEL_ID) ++ended; return OK; }
static Result VCALL perform(void *self, ParamID id, double value) {
   (void)self;
   if (edits.watch) observe_move(id,pair.edit->lpVtbl->normalizedParamToPlain(pair.edit,id,value));
   if (id == LEVEL_ID) { ++moved; last_level = value; CHECK(value >= 0 && value <= 1,"invalid normalized gesture"); }
   return OK;
}
static Result VCALL restart(void *self, int32_t flags) {
   (void)self;
   if (flags) ++restarts;
   if (edits.open && flags) ++edits.restarts;
   return OK;
}
static Result VCALL dirty(void *self, VBool state) {
   (void)self;
   if (edits.watch && state) ++edits.dirty;
   return OK;
}
static Steinberg_Vst_IComponentHandler2Vtbl handler2_vt = {query,add,drop,dirty,NULL,NULL,NULL};
static IComponentHandler2 handler2 = {&handler2_vt};
static Steinberg_Vst_IComponentHandlerVtbl handler_vt = {query,add,drop,begin,perform,end,restart};
static IComponentHandler handler = {&handler_vt};
static Steinberg_IPlugFrameVtbl frame_vt = {query,add,drop,resize};
static IPlugFrame frame = {&frame_vt};
#ifdef __linux__
static Linux_ITimerHandler *pulse;
static bool has_timer;
static Result VCALL register_tick(void *self, Linux_ITimerHandler *h, Steinberg_Linux_TimerInterval ms) {
   (void)self;
   CHECK(ms && ms <= 50 && !pulse,"register VST3 timer");
   h->lpVtbl->addRef(h);
   pulse = h;
   return OK;
}
static Result VCALL unregister_tick(void *self, Linux_ITimerHandler *h) {
   (void)self;
   CHECK(h == pulse,"unregister VST3 timer");
   pulse = NULL;
   h->lpVtbl->release(h);
   return OK;
}
static Steinberg_Linux_IRunLoopVtbl loop_vt = {query,add,drop,NULL,NULL,register_tick,unregister_tick};
static Linux_IRunLoop loop = {&loop_vt};
static bool set_timer(const clap_host_t *h, uint32_t period, clap_id *id) {
   (void)h;
   CHECK(!has_timer && period && period <= 50,"register CLAP timer");
   *id = 777;
   return has_timer = true;
}
static bool kill_timer(const clap_host_t *h, clap_id id) {
   (void)h;
   CHECK(has_timer && id == 777,"unregister CLAP timer");
   has_timer = false;
   return true;
}
#endif
#ifndef __APPLE__
static bool clap_resize(const clap_host_t *h, uint32_t w, uint32_t height) {
   (void)h;
   ++resizes;
   if (decline) return false;
   parent_size((int)w,(int)height);
   /* Exercise both valid CLAP host responses. */
   const clap_plugin_gui_t *g = pair.p->get_extension(pair.p,CLAP_EXT_GUI);
   return resizes % 2 || g->set_size(pair.p,w,height);
}
static const void *extensions(const clap_host_t *h, const char *name) {
   (void)h;
   static const clap_host_gui_t gui = {.request_resize = clap_resize};
   if (!strcmp(name,CLAP_EXT_GUI)) return &gui;
#ifdef __linux__
   static const clap_host_timer_support_t timers = {set_timer,kill_timer};
   if (!strcmp(name,CLAP_EXT_TIMER_SUPPORT)) return &timers;
#endif
   return NULL;
}
#endif
static Result VCALL query(void *self, const UID id, void **out) {
   *out = NULL;
   if (UID_IS(id,FUnknown)) *out = self;
   else if (VST_IS(id,IComponentHandler2) && self == &handler) *out = &handler2;
#ifdef __linux__
   if (UID_IS(id,Linux_IRunLoop) && self == &frame) *out = &loop;
#endif
   if (!*out) return UNSUPPORTED;
   add(self);
   return OK;
}
static void pump(void) {
   parent_idle();
#ifdef __linux__
   if (vst) {
      CHECK(pulse,"missing VST3 run loop");
      pulse->lpVtbl->onTimer(pulse);
   } else {
      const clap_plugin_timer_support_t *timer = pair.p->get_extension(pair.p,CLAP_EXT_TIMER_SUPPORT);
      CHECK(timer && has_timer,"missing CLAP timer");
      timer->on_timer(pair.p,777);
   }
#endif
   if (!vst) pair.p->on_main_thread(pair.p);
   CHECK(child_count() == 1,"expected one embedded %s child",vst ? "VST3" : "CLAP");
}
static double read_value(ParamID id) {
   if (vst) return pair.edit->lpVtbl->normalizedParamToPlain(pair.edit,id,pair.edit->lpVtbl->getParamNormalized(pair.edit,id));
   double val;
   CHECK(pair.params->get_value(pair.p,id,&val),"CLAP param %d",id);
   return val;
}
static void click(int x, int y) { parent_input(DOWN,x,y); parent_input(UP,x,y); pump(); }
static void select_and_wait(int x, int y) {
   /* The value changes on mouse-down. The new controls arrive later,
    * with the VST3 parameter rescan, on the host's UI event loop. */
#ifdef _WIN32
   /* A numeric window handle can be recycled. The host property must
    * also survive a track or machine change on this exact child. */
   HWND beforeWindow = child_window();
   CHECK(beforeWindow && SetPropW(beforeWindow,L"MonoSuperTestMarker",beforeWindow),"mark attached window");
#endif
   const int before = restarts;
   click(x,y);
   if (vst) {
      for (int i = 0; i < 50 && restarts == before; ++i) pump();
      CHECK(restarts > before,"no VST3 callback after selection at %d,%d",x,y);
   }
#ifdef _WIN32
   CHECK(child_window() == beforeWindow && RemovePropW(beforeWindow,L"MonoSuperTestMarker") == beforeWindow,
         "replaced child at %d,%d",x,y);
   CHECK(GetFocus() == beforeWindow,"lost focus at %d,%d",x,y);
#endif
}
static void capture(const char *stage) {
   char path[4096];
   const char *dir = getenv("MONO_CAPTURE_DIR");
   if (dir) snprintf(path,sizeof path,"%s/%s-%s",dir,vst ? "vst3" : "clap",stage);
   parent_capture(dir ? path : NULL);
}
#ifndef __APPLE__
static bool apply_scale(IPlugView *v, float scale) {
   if (!v) {
      const clap_plugin_gui_t *g = pair.p->get_extension(pair.p,CLAP_EXT_GUI);
      return g->set_scale(pair.p,scale);
   }
   IPlugViewContentScaleSupport *dpi = NULL;
   CHECK(!v->lpVtbl->queryInterface(v,Steinberg_IPlugViewContentScaleSupport_iid,(void **)&dpi) && dpi,"scale interface");
   IPlugView *view = NULL;
   CHECK(!dpi->lpVtbl->queryInterface(dpi,Steinberg_IPlugView_iid,(void **)&view) && view == v,"scale interface identity");
   view->lpVtbl->release(view);
   bool ok = dpi->lpVtbl->setContentScaleFactor(dpi,scale) == OK;
   dpi->lpVtbl->release(dpi);
   return ok;
}
static void check_size(IPlugView *v, int w, int h, bool attached) {
   if (!v) {
      const clap_plugin_gui_t *g = pair.p->get_extension(pair.p,CLAP_EXT_GUI);
      uint32_t x = 0, y = 0;
      CHECK(g->get_size(pair.p,&x,&y) && (int)x == w && (int)y == h,"CLAP size %u x %u expected %d x %d",x,y,w,h);
      CHECK(g->adjust_size(pair.p,&x,&y) && (int)x == w && (int)y == h,"CLAP adjusted a valid size");
   } else {
      ViewRect r = {0};
      CHECK(!v->lpVtbl->getSize(v,&r) && r.right == w && r.bottom == h,"VST3 size %d x %d expected %d x %d",r.right,r.bottom,w,h);
      CHECK(!v->lpVtbl->checkSizeConstraint(v,&r) && r.right == w && r.bottom == h,"VST3 adjusted a valid size");
   }
   if (attached) {
      pump();
      CHECK(child_size(w,h),"native child size or DPI context mismatch at %d x %d",w,h);
   }
}
static void initial_density(IPlugView *v) {
   int before = resizes;
   CHECK(!apply_scale(v,0) && !apply_scale(v,NAN) && !apply_scale(v,INFINITY),"invalid display density");
   CHECK(apply_scale(v,1.25f),"125%% before attachment");
   check_size(v,1710,690,false);
   CHECK(resizes == before,"resize request without a parent");
   parent_size(1710,690);
}
/* Hosts can constrain a side before they notify the plug-in of its
 * new size. Exercise repeated inward and outward moves of each edge. */
static void side_resize(IPlugView *v) {
   const clap_plugin_gui_t *g = pair.p->get_extension(pair.p,CLAP_EXT_GUI);
   const int shift[] = {2,3,-2,-1,0};
   for (int edge = 0; edge < 4; ++edge) {
      int oldW = 1710, oldH = 690;
      for (size_t n = 0; n < sizeof shift/sizeof *shift; ++n) {
         int wantW = 1710+57*shift[n], wantH = 690+23*shift[n];
         uint32_t w = edge < 2 ? wantW : (edge == 2 ? 1710 : oldW);
         uint32_t h = edge < 2 ? (edge == 0 ? 690 : oldH) : wantH;
         int x = edge == 0 ? oldW-(int)w : 0, y = edge == 2 ? oldH-(int)h : 0;
         if (v) {
            ViewRect r = {x,y,x+(int)w,y+(int)h};
            CHECK(!v->lpVtbl->checkSizeConstraint(v,&r) && r.left == x && r.top == y, "side origin");
            w = r.right-r.left; h = r.bottom-r.top;
            CHECK(!v->lpVtbl->onSize(v,&r),"VST3 apply size");
         } else CHECK(g->adjust_size(pair.p,&w,&h) && g->set_size(pair.p,w,h),"CLAP apply size");
         CHECK((int)w == wantW && (int)h == wantH,"side %d step %d got %ux%u, want %dx%d",edge,(int)n,w,h,wantW,wantH);
         parent_size(wantW,wantH);
         check_size(v,wantW,wantH,true);
         oldW = wantW; oldH = wantH;
      }
   }
}
static void native_key(int k) {
   parent_input(KEY_DOWN,k,0);
   parent_input(KEY_UP,k,0);
}
static void kit_grid(void) {
   const double before = read_value(LEVEL_ID);
   click(28,27); click(120,294);  /* Save Kit As */
   native_key('1'); native_key('2'); native_key('8'); pump(); capture("kit-grid");
   native_key(13); pump();
   parent_input(DOWN,1256,37); parent_input(DRAG,1300,37); parent_input(UP,1300,37); pump();
   double edited = read_value(LEVEL_ID);
   CHECK(fabs(edited-before) > 5,"kit test level change");
   click(28,27); click(120,318);  /* Clear Kit */
   click(1118,399); click(1046,490); capture("kit-confirm");
   native_key(27); native_key(27); pump();
   click(28,27); click(120,270);  /* Load Kit */
   click(1118,399); native_key(27); pump();
   CHECK(read_value(LEVEL_ID) == edited,"Escape loaded the selected kit");
   click(28,27); click(120,270);
   click(1118,399); native_key(13); pump();
   CHECK(fabs(read_value(LEVEL_ID)-before) < 1.01,"cancelled clear lost kit 128 or load failed: %g / %g",before,read_value(LEVEL_ID));
}
#ifdef _WIN32
typedef struct { IBStream stream; uint64_t hash; } EditorState;
static Result VCALL digest(void *ctx, void *b, int32_t n, int32_t *done) {
   EditorState *s = ctx;
   for (int32_t i = 0; i < n; ++i) s->hash = (s->hash ^ ((uint8_t *)b)[i])*1099511628211ULL;
   *done = n;
   return OK;
}
static uint64_t state_digest(void) {
   static Steinberg_IBStreamVtbl api = {.write = digest};
   EditorState s = {{&api},14695981039346656037ULL};
   CHECK(!pair.c->lpVtbl->getState(pair.c,&s.stream),"keyboard project");
   return s.hash;
}
static bool host_key(IPlugView *v, int ch, int code, int mods) {
   Result a = v->lpVtbl->onKeyDown(v,ch,code,mods);
   Result b = v->lpVtbl->onKeyUp(v,ch,code,mods);
   CHECK(a == b, "key down/up mismatch");
   return a == OK;
}
static void history_keys(IPlugView *v) {
   CHECK(!host_key(v,'z',0,4) && !host_key(v,'y',0,4) && !host_key(v,'Z',0,5) &&
         !host_key(v,26,0,4) && !host_key(v,0,128+'Z'-'0',4) && !host_key(v,0,128+'Y'-'0',4),
         "host undo or redo consumed");
}
static void typing_rows(IPlugView *v) {
   const char *silent = "90-=op[]\\fghjkl;'zxcvbnm,.`";
   uint64_t before = state_digest();
   for (const char *k = silent; *k; ++k)
      CHECK(host_key(v,*k,0,0),"typing key passed to host: %c",*k);
   for (int c = 'J'; c <= 'L'; ++c) {
      CHECK(host_key(v,0,128+c-'0',0),"virtual typing key %c",c);
      for (int m = 1; m <= 8; m <<= 1)
         CHECK(!host_key(v,c,0,m),"claimed a modified shortcut %c %d",c,m);
   }
   CHECK(!host_key(v,0,7,0) && !host_key(v,0,40,0) && !host_key(v,0,51,0) &&
         !host_key(v,'q',0,4) && !host_key(v,'/',0,4),"host shortcut consumed");
   CHECK(!v->lpVtbl->onKeyDown(v,',',0,0) && !v->lpVtbl->onKeyUp(v,0,0,0),"unlabelled punctuation release");
   CHECK(!host_key(v,',',0,4),"punctuation kept reserved after release");
   CHECK(!v->lpVtbl->onKeyDown(v,'j',0,0) && !v->lpVtbl->onKeyUp(v,0,0,0),"unlabelled silent release");
   CHECK(!host_key(v,'j',0,4),"stale J blocked Ctrl+J");
   CHECK(!v->lpVtbl->onKeyDown(v,'j',0,0) && !v->lpVtbl->onKeyDown(v,'k',0,0),"reserved chord");
   CHECK(host_key(v,'/',0,0),"disable during chord");
   CHECK(!v->lpVtbl->onKeyUp(v,0,128+'K'-'0',1) && !v->lpVtbl->onKeyUp(v,'J',0,0),"reserved releases");
   for (const char *k = silent; *k; ++k)
      CHECK(!host_key(v,*k,0,0),"typing key captured while off: %c",*k);
   CHECK(!host_key(v,'a',0,0) && !host_key(v,'s',0,0) && !host_key(v,'1',0,0),"capture off");
   CHECK(host_key(v,0,39,0),"keypad divide");
   child_double_click(1339,18);
   CHECK(!v->lpVtbl->onKeyDown(v,'/',0,0) && !v->lpVtbl->onKeyUp(v,0,0,0),"slash in text");
   CHECK(host_key(v,'k',0,0) && host_key(v,0,6,0),"typing in a field, Escape");
   CHECK(host_key(v,'j',0,0),"typing a slash disabled capture");
   CHECK(host_key(v,'/',0,0) && !host_key(v,'k',0,0) && host_key(v,'/',0,0),"shortcut stuck after typing");
   CHECK(state_digest() == before,"silent keys changed project");
}
static void capture_shortcut(IPlugView *v) {
   /* Some hosts return no character and no virtual key for punctuation
    * releases. A repeat before release must still be a single toggle. */
   for (int i = 0; i < 8; ++i) {
      CHECK(!v->lpVtbl->onKeyDown(v,'/',0,0),"toggle down");
      CHECK(v->lpVtbl->onKeyUp(v,0,40,0),"F1 release claimed");
      CHECK(!v->lpVtbl->onKeyDown(v,'/',0,0),"toggle repeat");
      CHECK(!v->lpVtbl->onKeyUp(v,0,0,0),"unlabelled toggle release");
      CHECK(v->lpVtbl->onKeyUp(v,0,0,0),"unmatched release claimed");
      CHECK(host_key(v,'j',0,0) == (i%2 != 0),"toggle stuck on press %d",i+1);
   }
   CHECK(!v->lpVtbl->onKeyDown(v,'/',0,0) && !v->lpVtbl->onKeyUp(v,'?',0,1),"shift during toggle");
   CHECK(!host_key(v,'q',0,0) && host_key(v,'/',0,0),"re-enable after shifted release");
   parent_input(KEY_DOWN,VK_OEM_2,0);
   CHECK(!v->lpVtbl->onKeyDown(v,'/',0,0) && !v->lpVtbl->onKeyUp(v,0,0,0),"window down and VST3 release");
   CHECK(!host_key(v,'j',0,0),"duplicate window and host press toggled twice");
   CHECK(!v->lpVtbl->onKeyDown(v,'/',0,0) && !v->lpVtbl->onKeyUp(v,UINT16_MAX,-1,0),"empty release");
   CHECK(host_key(v,'k',0,0),"mixed delivery stuck");
   CHECK(!v->lpVtbl->onKeyDown(v,'/',0,0),"VST3 down");
   parent_input(KEY_UP,VK_OEM_2,0);
   CHECK(!host_key(v,'j',0,0) && host_key(v,'/',0,0) && host_key(v,'j',0,0),"window release after VST3 down");
   CHECK(!v->lpVtbl->onKeyDown(v,'q',0,0) && v->lpVtbl->onKeyUp(v,0,0,0),"orphan released trig");
   CHECK(!v->lpVtbl->onFocus(v,false) && !v->lpVtbl->onFocus(v,true),"focus reset");
   CHECK(!v->lpVtbl->onKeyDown(v,'/',0,0) && !v->lpVtbl->onFocus(v,false),"blur during toggle");
   CHECK(v->lpVtbl->onKeyUp(v,0,0,0) && !v->lpVtbl->onFocus(v,true),"stale shortcut after blur");
   CHECK(host_key(v,'/',0,0) && host_key(v,'k',0,0),"capture after focus loss");
}
static void forwarded_keys(IPlugView *v) {
   CHECK(!v->lpVtbl->onFocus(v,true),"focus");
   history_keys(v);
   typing_rows(v);
   capture_shortcut(v);
   CHECK(!v->lpVtbl->onKeyDown(v,'/',0,0),"disable capture");
   CHECK(!host_key(v,'q',0,0),"capture off");
   history_keys(v);
   select_and_wait(236,453);
   CHECK(!v->lpVtbl->onKeyDown(v,'/',0,0) && !v->lpVtbl->onKeyUp(v,0,0,0),"held shortcut across track change");
   CHECK(!host_key(v,'1',0,0),"capture re-enabled on track change");
   CHECK(host_key(v,'/',0,0) && host_key(v,'j',0,0),"shortcut after changing track");
   history_keys(v);
   native_key(VK_OEM_2);
   CHECK(!host_key(v,'j',0,0),"native shortcut after changing track");
   select_and_wait(55,453);
   CHECK(host_key(v,'/',0,0),"enable capture");
   uint64_t beforeHeld = state_digest();
   CHECK(!v->lpVtbl->onKeyDown(v,'q',0,0),"hold step");
   select_and_wait(236,453);
   CHECK(!v->lpVtbl->onKeyDown(v,'q',0,0) && !v->lpVtbl->onKeyUp(v,'q',0,0),"hold through track switch");
   select_and_wait(55,453);
   CHECK(state_digest() == beforeHeld,"held key edited a step on track switch");
   uint64_t initial = state_digest();
   CHECK(host_key(v,'q',0,0) && state_digest() != initial,"forwarded press did not change the pattern");
   uint64_t changed = state_digest();
   CHECK(!v->lpVtbl->onKeyDown(v,0,129,0) && !v->lpVtbl->onKeyDown(v,0,129,0),"virtual key and repeat");
   CHECK(!v->lpVtbl->onFocus(v,false) && v->lpVtbl->onKeyUp(v,0,129,0),"lost key release on blur");
   CHECK(!v->lpVtbl->onFocus(v,true) && state_digest() == changed,"focus loss placed a step");
   click(28,27); click(120,294);
   CHECK(host_key(v,'j',0,0) && host_key(v,0,13,0) && host_key(v,0,6,0),"kit typing, arrow and Esc");
   CHECK(!host_key(v,0,6,0) && state_digest() == changed,"kit Esc leaked or changed the project");
}
static void wheel_input(void) {
   const int begins = started, ends = ended;
   double before = read_value(LEVEL_ID);
   for (int i = 0; i < 6; ++i) child_wheel(1280,37,120,false);
   double fast = read_value(LEVEL_ID);
   CHECK(fast-before > 10,"no acceleration: %g / %g",before,fast);
   for (int i = 0; i < 8; ++i) child_wheel(1280,37,-120,true);
   double fine = read_value(LEVEL_ID);
   CHECK(fine < fast && fast-fine < 1.1,"fine wheel");
   for (int i = 0; i < 40; ++i) child_wheel(1280,37,3,false);
   double precise = read_value(LEVEL_ID);
   CHECK(precise-fine > .99 && precise-fine < 1.04,"fractional wheel: %g",precise-fine);
   child_wheel(1280,37,-3,false);
   CHECK(read_value(LEVEL_ID) == precise,"touchpad bounce");
   for (int i = 0; i < 9; ++i) child_wheel(1280,37,-3,false);
   double target = read_value(LEVEL_ID);
   CHECK(target < precise,"deliberate reversal");
   if (vst) {
      /* A delayed host update cannot replace the last editor move that
       * performEdit is about to send on the next timer tick. */
      int n = moved;
      CHECK(!pair.edit->lpVtbl->setParamNormalized(pair.edit,LEVEL_ID,before/127),"host update");
      for (int i = 0; i < 12 && moved == n; ++i) pump();
      CHECK(moved > n && fabs(last_level*127-target) < 1e-5,"stale edit %g instead of %g",last_level*127,target);
      for (int i = 0; i < 20 && ended == ends; ++i) pump();
      CHECK(started == begins+1 && ended == ends+1,"wheel burst split or never closed");
      child_wheel(1280,37,-120,false);
      CHECK(started == begins+2 && ended == ends+1,"second wheel burst did not begin independently");
      for (int i = 0; i < 20 && ended == ends+1; ++i) pump();
      CHECK(ended == ends+2,"wheel never closed");
   }
   pump();
}
#endif
static void check_density(IPlugView *v) {
   check_size(v,1710,690,true);
   capture("125");
   side_resize(v);
   const int before = resizes;
   CHECK(apply_scale(v,1.25f) && resizes == before,"redundant host resize");
   decline = true;
   CHECK(!apply_scale(v,2),"host declined a scale change");
   decline = false;
   check_size(v,1710,690,true);
   /* Fit a 1366-pixel laptop at 125% using the editor's 75% menu item.
    * Keep that zoom when moving to another monitor and back. */
   click(28,27); click(98,86);
   check_size(v,1283,518,true);
   capture("125-compact");
   CHECK(apply_scale(v,1),"move compact view to 100%%");
   check_size(v,1026,414,true);
   CHECK(apply_scale(v,1.25f),"return compact view to 125%%");
   check_size(v,1283,518,true);
   click(28,27); click(98,110);
   check_size(v,1710,690,true);
   const int factors[] = {100,150,175,200,125,100};
   for (size_t i = 0; i < sizeof factors / sizeof *factors; ++i) {
      const int percent = factors[i], n = resizes;
      CHECK(apply_scale(v,percent/100.f) && resizes == n + 1,"change to %d%%",percent);
      check_size(v,1368*percent/100,552*percent/100,true);
      if (percent == 125) {
         select_and_wait(236,453);
         CHECK(read_value(EDIT_ID) == 1,"scaled track 2 click");
         check_size(v,1710,690,true);
         select_and_wait(55,453);
         CHECK(read_value(EDIT_ID) == 0,"scaled track 1 click");
         check_size(v,1710,690,true);
      }
   }
}
#include "chooser.h"
static void check_export(const char *suggestion, int type) {
   choose_file("Save SysEx",suggestion,false);
   FILE *file = open_selection();
   uint8_t head[14];
   CHECK(file && fread(head,1,sizeof head,file) == sizeof head && head[0] == 0xf0 &&
         (!type || head[6] == type) && !fseek(file,-1,SEEK_END) && fgetc(file) == 0xf7 && !fclose(file),
         "invalid export: %s",suggestion);
   if (type == 0x5d) CHECK(!head[9] && !memcmp(head+10,"TEST",4),"wrong waveform or slot");
   remove_selection();
}
static void file_round_trip(void) {
   click(28,27); capture("menu");
   click(132,374); capture("review");
   if (!getenv("MONO_TEST_DIALOGS")) { native_key(27); pump(); return; }
   const double before = read_value(LEVEL_ID);
   click(1050,493);
   choose_file("Save SysEx","Mono Super Kit.syx",false);
   FILE *file = open_selection();
   CHECK(file,"missing kit export in test directory");
   CHECK(fgetc(file) == 0xf0 && !fseek(file,-1,SEEK_END) && fgetc(file) == 0xf7 && !fclose(file),"kit dump framing");
   parent_input(DOWN,1256,37); parent_input(DRAG,1300,37); parent_input(UP,1300,37); pump();
   double changed = read_value(LEVEL_ID);
   CHECK(fabs(changed-before) > 5,"change before reimport");
   click(28,27); click(120,350);
   choose_file("Import SysEx",NULL,true);
   CHECK(read_value(LEVEL_ID) == changed,"cancel changed the kit");
   click(28,27); click(120,350);
   choose_file("Import SysEx",NULL,false);
   capture("import");
   CHECK(read_value(LEVEL_ID) == changed,"selection skipped review");
   click(1050,493);
   CHECK(fabs(read_value(LEVEL_ID)-before) < 1.01,"imported kit did not restore level");
   remove_selection();
   click(28,27); click(122,450); capture("waves");
   click(930,322); choose_file("Load a DigiPRO waveform",NULL,true);
   /* Load a silent wave from slot 6 into 1. Both wave exports should
    * contain slot 1, with the original name and a valid frame. */
   enum { N = 14 + 2044 * 3 / 7 * 8 + 5, SUM = 'T'+'E'+'S'+'T' };
   uint8_t wave[N] = {0xf0,0,0x20,0x3c,3,0,0x5d,1,1,5,'T','E','S','T',
      [N-5] = SUM >> 7,SUM & 127,0x1b69 >> 7,0x1b69 & 127,0xf7};
#ifdef _WIN32
   file = _wfopen(selected_name,L"wbx");
#else
   file = fopen(selected_name,"wbx");
#endif
   CHECK(file && fwrite(wave,1,N,file) == N && !fclose(file),"wave fixture");
   click(930,322); choose_file("Load a DigiPRO waveform",NULL,false);
   click(1050,187); remove_selection();
   click(1060,322); check_export("Mono Super Wave 01.syx",0x5d);
   click(1098,53);
   click(28,27); click(132,473);
   check_export("Mono Super Waves.syx",0x5d);
   click(28,27); click(132,398); click(1050,493);
   check_export("Mono Super Pattern.syx",0x67);
   click(28,27); click(132,422); click(1050,493); click(1050,493);
   check_export("Mono Super Bank.syx",0);
   puts("PASS Unicode kit round trip, cancellation, DigiPRO load, wave, pattern and bulk exports");
}
static void track_menu(void) {
   parent_input(RIGHT_DOWN,55,453);
   parent_input(RIGHT_UP,55,453);
   pump();
}
static void paste_fx(void) {
   /* Pasting a machine or a whole track leaves the destination's
    * routing in place. A synth with no source needs the FX default. */
   for (int kind = 0; kind < 2; ++kind) {
      click(115,28); select_and_wait(91,199);
      if (vst) watch_edits(FILTER_BASE);
      track_menu();
      click(144,kind ? 390 : 230);
      if (vst) {
         CHECK(!edits.begins && !edits.dirty,"copy added history");
         edits.watch = false;
      }
      click(115,28); select_and_wait(91,55);
      CHECK(!read_value(MACHINE_ID) && !read_value(MACHINE_ID+4),"synth should have no assigned input");
      if (vst) watch_edits(FILTER_BASE);
      track_menu();
      select_and_wait(144,kind ? 414 : 254);
      CHECK(read_value(MACHINE_ID) == 8 && read_value(MACHINE_ID+4) == 3,
            "pasted FX machine %g, input %g",read_value(MACHINE_ID),read_value(MACHINE_ID+4));
      if (vst) {
         CHECK(!edits.begins && edits.dirty == 1,"paste added %d dirty notifications",edits.dirty);
         edits.watch = false;
      }
      click(115,28); select_and_wait(91,55);
   }
}
#endif
static void exercise(void) {
   pump(); capture("panel");
   gesture_test();
   routing_test();
   lock_test();
#ifndef __APPLE__
   if (vst) {
      /* Host project recall can also replace the whole active bank
       * of automation IDs before the mouse button comes back up. */
      State normal = project_snapshot();
      click(28,27); click(120,238);
      State other = project_snapshot();
      CHECK(other.size > normal.size && other.data[7] == 17,"extended project fixture");
      recall(&normal);
      interrupted_drag();
      recall(&other);
      check_interrupted_drag();
      parent_input(UP,529,89);
      pump();
      recall(&normal);
      free(other.data);
      free(normal.data);
   }
#endif
   double before = read_value(LEVEL_ID);
   parent_input(DOWN,1300,37);
   parent_input(DRAG,1256,37);
   parent_input(UP,1256,37);
   pump();
   CHECK(read_value(LEVEL_ID) < before,"level drag, %g -> %g",before,read_value(LEVEL_ID));
   if (vst) {
      for (int i = 0; i < 50 && !ended; ++i) pump();
      CHECK(started == 1 && moved >= 1 && ended == 1,"host gesture %d/%d/%d",started,moved,ended);
   }
   parent_input(KEY_DOWN,'1',0); parent_input(KEY_UP,'1',0); pump();
   click(97,363);
   click(1270,147); capture("patterns"); click(1270,147);
#ifndef __APPLE__
   kit_grid();
#ifdef _WIN32
   wheel_input();
#endif
   file_round_trip();
#endif
   click(115,28); capture("machine");
#ifdef __linux__
   pointer_focus_transition(); pump();
#endif
   select_and_wait(91,55);
   CHECK(read_value(MACHINE_ID) == 0,"choose GND SIN, got %g",read_value(MACHINE_ID));
   select_and_wait(236,453);
   CHECK(read_value(EDIT_ID) == 1,"switch to track 2, got %g",read_value(EDIT_ID));
   capture("track");
   select_and_wait(55,453);
   CHECK(read_value(EDIT_ID) == 0,"switch to track 1");
#ifndef __APPLE__
   paste_fx();
#endif
   /* Both ways to load all seven effects, including re-entering FX after
    * the preceding effect's input was cleared on return to a synth. */
   for (int reset = 0; reset < 2; ++reset) {
      for (int m = 8; m <= 14; ++m) {
         click(115,28);
         select_and_wait(reset ? 207 : 91,55 + 18*m);
         CHECK(read_value(MACHINE_ID) == m && read_value(MACHINE_ID+4) == 3 && read_value(7) == 64,
               "FX %d reset %d needs INP A+B, got %g",m,reset,read_value(MACHINE_ID+4));
         click(115,28);
         select_and_wait(91,55);
         CHECK(read_value(MACHINE_ID) == 0,"return to a synth after FX %d",m);
      }
   }
}
static void test_clap(void) {
   void *parent = parent_open();
   CHECK(parent,"CLAP parent");
   const clap_plugin_t *p = pair.p;
   const clap_plugin_gui_t *g = p->get_extension(p,CLAP_EXT_GUI);
   const char *api = NULL;
   bool floating = true;
   CHECK(g && g->get_preferred_api(p,&api,&floating) && !floating && g->is_api_supported(p,api,false),"preferred API");
   CHECK(!g->is_api_supported(p,api,true) && !g->is_api_supported(p,"invalid",false),"unsupported API");
   clap_window_t w = {.api = api};
#ifdef __linux__
   w.x11 = (unsigned long)(uintptr_t)parent;
#else
   w.ptr = parent;
#endif
   CHECK(g->create(p,api,false),"create CLAP view");
#ifndef __APPLE__
   initial_density(NULL);
#endif
   CHECK(g->set_parent(p,&w) && g->show(p),"CLAP editor");
#ifndef __APPLE__
   check_density(NULL);
#endif
   exercise();
   interrupted_drag();
   uint32_t width = 1026, height = 414;
   CHECK(g->can_resize(p) && g->adjust_size(p,&width,&height) && g->set_size(p,width,height),"CLAP resize");
   pump(); capture("scaled");
   CHECK(g->hide(p) && g->show(p),"CLAP reshow");
   check_interrupted_drag();
   pump();
#ifdef _WIN32
   HWND dialog = NULL, owner = GetAncestor(child_window(),GA_ROOT);
   if (getenv("MONO_TEST_DIALOGS")) {
      click(28,27); click(120,350);
      dialog = chooser_window("Import SysEx");
   }
#elif defined(__linux__)
   if (getenv("MONO_TEST_DIALOGS")) {
      click(28,27); click(120,350);
      hold_request();
   }
#endif
   g->destroy(p);
#ifdef _WIN32
   if (dialog) {
      for (int i = 0; i < 100 && (IsWindow(dialog) || !IsWindowEnabled(owner)); ++i) parent_idle();
      CHECK(!IsWindow(dialog) && IsWindowEnabled(owner),
            "after editor removal: dialog alive %d, visible %d, owner alive %d, enabled %d",
            IsWindow(dialog),IsWindowVisible(dialog),IsWindow(owner),IsWindowEnabled(owner));
   }
#elif defined(__linux__)
   if (getenv("MONO_TEST_DIALOGS")) check_request_closed();
#endif
   CHECK(!child_count(),"CLAP child left after destroy");
#ifdef __linux__
   CHECK(!has_timer,"CLAP timer leak");
#endif
   parent_close();
}
static void test_vst3(void) {
   vst = true;
   CHECK(!pair.edit->lpVtbl->setComponentHandler(pair.edit,&handler),"VST3 handler");
   IPlugView *v = pair.edit->lpVtbl->createView(pair.edit,"editor");
   CHECK(v && !v->lpVtbl->isPlatformTypeSupported(v,VIEW_API) && v->lpVtbl->isPlatformTypeSupported(v,"invalid"),"view platform");
   for (int pass = 0; pass <= 1; ++pass) {
      void *parent = parent_open();
      CHECK(parent,"VST3 host window on pass %d",pass);
#ifndef __APPLE__
      if (!pass) initial_density(v);
#endif
      CHECK(!v->lpVtbl->setFrame(v,&frame),"VST3 setFrame on pass %d",pass);
      CHECK(!v->lpVtbl->attached(v,parent,VIEW_API),"VST3 attach on pass %d",pass);
      ViewRect r;
      CHECK(!v->lpVtbl->getSize(v,&r) && !v->lpVtbl->canResize(v),"VST3 editor size");
      if (!pass) {
#ifndef __APPLE__
         check_density(v);
#ifdef _WIN32
         forwarded_keys(v);
#endif
#endif
         exercise();
         interrupted_drag();
         r = (ViewRect){0,0,1026,414};
         CHECK(!v->lpVtbl->checkSizeConstraint(v,&r) && !v->lpVtbl->onSize(v,&r),"VST3 resize");
      } else CHECK(r.right == 1026 && r.bottom == 414,"reattach size %d x %d",r.right,r.bottom);
      pump(); capture("scaled");
      CHECK(!v->lpVtbl->removed(v) && !v->lpVtbl->setFrame(v,NULL) && !child_count(),"VST3 detach");
      if (!pass) check_interrupted_drag();
#ifdef __linux__
      CHECK(!pulse,"VST3 timer leak");
#endif
      parent_close();
   }
   CHECK(v->lpVtbl->release(v) == 0,"view refs");
   CHECK(!pair.edit->lpVtbl->setComponentHandler(pair.edit,NULL) && refs == 0,"host refs %d",refs);
   CHECK(restarts > 0,"no host rescan on machine or track change");
}
static void closed_editor(const char *clap, const char *vst3) {
   /* Linux hosts may offer their UI loop on the factory before they
    * create any plug-in view. No frame or native window exists here. */
   pair = open_pair_with_context(clap,vst3,(FUnknown *)&frame,NULL);
   CHECK(!pair.edit->lpVtbl->setComponentHandler(pair.edit,&handler),"closed editor handler");
   for (int i = 0; i < 2; ++i) {
      int before = restarts;
      CHECK(!pair.edit->lpVtbl->setParamNormalized(pair.edit,EDIT_ID,i ? 0 : 1),"select track without a window");
      for (int j = 0; j < 50 && restarts == before; ++j) {
#ifdef __linux__
         CHECK(pulse,"no host context timer");
         pulse->lpVtbl->onTimer(pulse);
#else
         parent_idle();
#endif
      }
      CHECK(restarts > before && read_value(EDIT_ID) == (i ? 0 : 5),"no track rescan with editor closed");
   }
   close_pair(&pair);
   CHECK(!refs,"context refs after termination %d",refs);
#ifdef __linux__
   CHECK(!pulse,"host context timer leak");
#endif
}
int editor_test(int argc, char **argv) {
   CHECK(argc == 3 && temporary_settings(),"usage: editor_test CLAP VST3");
#ifdef _WIN32
   CHECK(!_putenv_s("USERPROFILE",test_home),"test profile");
#elif defined(__linux__)
   if (getenv("MONO_TEST_DIALOGS")) start_desktop();
#endif
#ifndef __APPLE__
   host.get_extension = extensions;
#endif
   pair = open_pair(argv[1],argv[2]);
   test_clap();
   test_vst3();
   close_pair(&pair);
   closed_editor(argv[1],argv[2]);
#ifdef __linux__
   sd_bus_close_unref(desktop);
#endif
#ifdef _WIN32
   CHECK(clean_chooser_profile(),"clean editor settings and shell folders");
#else
   CHECK(clean_settings(),"clean editor settings");
#endif
   puts("PASS native CLAP and VST3 views, host gestures, edits, resizing and reattachment");
   return 0;
}
