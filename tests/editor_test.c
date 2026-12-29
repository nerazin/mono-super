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
static Result VCALL resize(void *self, IPlugView *v, ViewRect *r) { (void)self; return v->lpVtbl->onSize(v,r); }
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
static const void *extensions(const clap_host_t *h, const char *name) {
   (void)h;
   static const clap_host_timer_support_t timers = {set_timer,kill_timer};
   return !strcmp(name,CLAP_EXT_TIMER_SUPPORT) ? &timers : NULL;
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
static void capture(const char *stage) {
   char path[4096];
   const char *dir = getenv("MONO_CAPTURE_DIR");
   if (dir) snprintf(path,sizeof path,"%s/%s-%s",dir,vst ? "vst3" : "clap",stage);
   parent_capture(dir ? path : NULL);
}
#ifndef __APPLE__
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
   if (vst) CHECK(started == 1 && moved >= 1 && ended == 1,"host gesture %d/%d/%d",started,moved,ended);
   parent_input(KEY_DOWN,'1',0); parent_input(KEY_UP,'1',0); pump();
   click(97,363);
   click(1270,147); capture("patterns"); click(1270,147);
#ifndef __APPLE__
   file_round_trip();
#endif
   click(115,28); capture("machine");
   click(91,55);
   CHECK(read_value(MACHINE_ID) == 0,"choose GND SIN, got %g",read_value(MACHINE_ID));
   click(236,453);
   CHECK(read_value(EDIT_ID) == 1,"switch to track 2, got %g",read_value(EDIT_ID));
   capture("track");
   click(55,453);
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
   CHECK(g->create(p,api,false) && g->set_parent(p,&w) && g->show(p),"CLAP editor");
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
      CHECK(parent && !v->lpVtbl->setFrame(v,&frame) && !v->lpVtbl->attached(v,parent,VIEW_API),"VST3 attach");
      ViewRect r;
      CHECK(!v->lpVtbl->getSize(v,&r) && !v->lpVtbl->canResize(v),"VST3 editor size");
      if (!pass) {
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
int editor_test(int argc, char **argv) {
   CHECK(argc == 3 && temporary_settings(),"usage: editor_test CLAP VST3");
#ifdef _WIN32
   CHECK(!_putenv_s("USERPROFILE",test_home),"test profile");
#elif defined(__linux__)
   host.get_extension = extensions;
#endif
   pair = open_pair(argv[1],argv[2]);
   test_clap();
   test_vst3();
   close_pair(&pair);
   CHECK(clean_settings(),"clean editor settings");
   puts("PASS native CLAP and VST3 views, host gestures, edits, resizing and reattachment");
   return 0;
}
