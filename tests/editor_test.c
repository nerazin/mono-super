/* Exercise the native editor through both shipping binaries.
 * SPDX-License-Identifier: GPL-3.0-only */
#include "host.h"
#include "window.h"
enum { LEVEL_ID = 56, MACHINE_ID = 1536, EDIT_ID = 1536+31 };
static Pair pair;
static bool vst;
static int refs, started, moved, ended, restarts;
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
static Result VCALL begin(void *self, ParamID id) { (void)self; if (id == LEVEL_ID) ++started; return OK; }
static Result VCALL end(void *self, ParamID id) { (void)self; if (id == LEVEL_ID) ++ended; return OK; }
static Result VCALL perform(void *self, ParamID id, double value) {
   (void)self;
   if (id == LEVEL_ID) { ++moved; CHECK(value >= 0 && value <= 1,"invalid normalized gesture"); }
   return OK;
}
static Result VCALL restart(void *self, int32_t flags) { (void)self; if (flags) ++restarts; return OK; }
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
   /* The value changes on mouse-down. The new editor arrives later,
    * with the VST3 parameter rescan, on the host's UI event loop. */
   const int before = restarts;
   click(x,y);
   if (!vst) return;
   for (int i = 0; i < 50 && restarts == before; ++i) pump();
   CHECK(restarts > before,"no VST3 callback after selection at %d,%d",x,y);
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
static void check_density(IPlugView *v) {
   check_size(v,1710,690,true);
   capture("125");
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
static void file_round_trip(void) {
   char path[4352];
   snprintf(path,sizeof path,"%s/Mono Super Kit.syx",test_home);
   click(28,27); capture("menu");
   click(132,374); capture("review");
   click(1050,493); capture("save");
   click(1050,493);
   FILE *file = fopen(path,"rb");
   CHECK(file,"missing kit export in test directory");
   CHECK(fgetc(file) == 0xf0 && !fseek(file,-1,SEEK_END) && fgetc(file) == 0xf7 && !fclose(file),"kit dump framing");
   click(28,27); click(120,350);
   click(319,129); click(1050,493); capture("import");
   click(1050,493);
   CHECK(!remove(path),"cleanup kit export");
   click(28,27); click(122,450); capture("waves");
   click(333,106); click(1098,53);
}
#endif
static void exercise(void) {
   pump(); capture("panel");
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
   file_round_trip();
#endif
   click(115,28); capture("machine");
   select_and_wait(91,55);
   CHECK(read_value(MACHINE_ID) == 0,"choose GND SIN, got %g",read_value(MACHINE_ID));
   select_and_wait(236,453);
   CHECK(read_value(EDIT_ID) == 1,"switch to track 2, got %g",read_value(EDIT_ID));
   capture("track");
   select_and_wait(55,453);
   CHECK(read_value(EDIT_ID) == 0,"switch to track 1");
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
   uint32_t width = 1026, height = 414;
   CHECK(g->can_resize(p) && g->adjust_size(p,&width,&height) && g->set_size(p,width,height),"CLAP resize");
   pump(); capture("scaled");
   CHECK(g->hide(p) && g->show(p),"CLAP reshow");
   pump();
   g->destroy(p);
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
#endif
         exercise();
         r = (ViewRect){0,0,1026,414};
         CHECK(!v->lpVtbl->checkSizeConstraint(v,&r) && !v->lpVtbl->onSize(v,&r),"VST3 resize");
      } else CHECK(r.right == 1026 && r.bottom == 414,"reattach size %d x %d",r.right,r.bottom);
      pump(); capture("scaled");
      CHECK(!v->lpVtbl->removed(v) && !v->lpVtbl->setFrame(v,NULL) && !child_count(),"VST3 detach");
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
   pair = open_pair_with_context(clap,vst3,(FUnknown *)&frame);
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
#endif
#ifndef __APPLE__
   host.get_extension = extensions;
#endif
   pair = open_pair(argv[1],argv[2]);
   test_clap();
   test_vst3();
   close_pair(&pair);
   closed_editor(argv[1],argv[2]);
   CHECK(clean_settings(),"clean editor settings");
   puts("PASS native CLAP and VST3 views, host gestures, edits, resizing and reattachment");
   return 0;
}
