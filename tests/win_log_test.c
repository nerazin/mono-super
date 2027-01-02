/* A scan or an unopened project must not create a diagnostic file.
 * Check both real modules, including samples rendered with no editor.
 * SPDX-License-Identifier: GPL-3.0-only */
#include "host.h"
static bool includes(const char *text, const char *tag) { return strstr(text,tag) != NULL; }
static unsigned refs = 1;
static uint32_t VCALL retain(void *p) { (void)p; return ++refs; }
static uint32_t VCALL drop(void *p) { (void)p; return --refs; }
static Result VCALL query(void *p, const UID id, void **out) {
   *out = NULL;
   if (!VST_IS(id,IHostApplication) && !UID_IS(id,FUnknown)) return UNSUPPORTED;
   retain(p);
   *out = p;
   return OK;
}
static Result VCALL get_name(void *p, String128 name) {
   (void)p;
   const char label[] = "Ableton Live PRIVATE_SUFFIX";
   for (size_t i = 0; i < sizeof label; ++i) name[i] = label[i];
   return OK;
}
static void audio(const clap_plugin_t *p, unsigned blocks, bool large) {
   float left[128],right[128],*out[] = {left,right};
   clap_audio_buffer_t bus = {.data32=out,.channel_count=2};
   clap_process_t pr = {.steady_time=-1,.frames_count=large ? 128 : 64,.audio_outputs=&bus,.audio_outputs_count=1};
   for (unsigned i = 0; i < blocks; ++i) CHECK(p->process(p,&pr) == CLAP_PROCESS_CONTINUE,"block %u",i);
}
int main(int argc, char **argv) {
   CHECK(argc == 3 && temporary_settings(),"usage: win_log_test CLAP VST3");
   char path[4352];
   snprintf(path,sizeof path,"%s/Mono Super Test/Mono Super Test.log",test_home);
   host.name = "PRIVATE_HOST_NAME";
   static Steinberg_Vst_IHostApplicationVtbl api = {query,retain,drop,get_name,NULL};
   Steinberg_Vst_IHostApplication app = {&api};
   Pair pair = open_pair_with_context(argv[1],argv[2],NULL,(FUnknown *)&app);
   CHECK(refs == 1,"host reference");
   const clap_plugin_t *p = pair.p;
   const clap_plugin_gui_t *g = p->get_extension(p,CLAP_EXT_GUI);
   CHECK(g && p->activate(p,48000,1,128) && p->start_processing(p),"activate");
   audio(p,375,true);
   CHECK(GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES,"logging before editor opened");
   HWND parent = CreateWindowExW(0,L"STATIC",L"PRIVATE_WINDOW_TITLE",WS_POPUP,-6000,-6000,1368,552,NULL,NULL,NULL,NULL);
   clap_window_t w = {.api=CLAP_WINDOW_API_WIN32,.win32=parent};
   CHECK(parent && g->create(p,w.api,false) && g->set_parent(p,&w) && g->show(p),"show");
   HWND h = GetWindow(parent,GW_CHILD);
   CHECK(h && GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES,"missing log");
   SendMessageW(h,WM_KEYDOWN,'Q',1);
   SendMessageW(h,WM_KEYUP,'Q',1);
   for (int i = 0; i < 2; ++i) {
      LPARAM at = MAKELPARAM(i ? 55 : 236,453);
      SendMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,at);
      SendMessageW(h,WM_LBUTTONUP,0,at);
      p->on_main_thread(p);
      CHECK(GetWindow(parent,GW_CHILD) == h,"track switch replaced CLAP window");
   }
   audio(p,375,true);
   CHECK(g->hide(p),"hide");
   g->destroy(p);
   audio(p,750,false);
   CHECK(g->create(p,w.api,false) && g->set_parent(p,&w) && g->show(p),"reopen");
   audio(p,7,true);
   p->stop_processing(p);
   p->deactivate(p);
   g->destroy(p);
   IPlugView *v = pair.edit->lpVtbl->createView(pair.edit,"editor");
   CHECK(v && !v->lpVtbl->attached(v,parent,VIEW_API),"attach VST3");
   CHECK(!v->lpVtbl->onKeyDown(v,'1',0,0) && !v->lpVtbl->onKeyUp(v,'1',0,0),"forwarded key");
   for (int i = 0; i < 2; ++i) {
      CHECK(!v->lpVtbl->onKeyDown(v,'/',0,0) && !v->lpVtbl->onKeyDown(v,'/',0,0),"toggle and repeat");
      CHECK(!v->lpVtbl->onKeyUp(v,0,0,0),"anonymous release");
      CHECK((v->lpVtbl->onKeyDown(v,'j',0,0) == OK) == !!i,"typing key");
      CHECK((v->lpVtbl->onKeyUp(v,'j',0,0) == OK) == !!i,"typing key release");
   }
   CHECK(!v->lpVtbl->removed(v) && !v->lpVtbl->release(v),"detach VST3");
   DestroyWindow(parent);
   close_pair(&pair);
   FILE *f = fopen(path,"rb");
   char log[16384] = {0};
   CHECK(f && fread(log,1,sizeof log-1,f) && feof(f) && !fclose(f),"read log");
   CHECK(includes(log,"CLAP x64 daw=other") && includes(log,"VST3 x64 daw=Live"),"one log, fixed DAW categories");
   CHECK(includes(log,"native_handled_down=1") && includes(log,"host_handled_down=6 "),"key counters");
   CHECK(includes(log,"view track_switches=2 other_refreshes=0 lost_child_focus=0 "),"track switch counters");
   CHECK(includes(log,"capture_changes=2") &&
         includes(log,"reserved=1 shortcut_down=4 shortcut_up=2 shortcut_repeat=2 anonymous_up=2 unknown_up=0"),
         "capture and release counters");
   CHECK(includes(log,"audio editor=open") && includes(log,"block=128..128 calls=375 ") &&
         includes(log,"audio editor=closed") && includes(log,"block=64..64 calls=750 ") &&
         includes(log,"block=128..128 calls=7 "),"lost timings across editor changes or deactivate");
   CHECK(!includes(log,"PRIVATE_") && !includes(log,test_home) && !includes(log,"keyCode") &&
         !includes(log,"key=Q") && !includes(log,"key=j") && !includes(log,"key=/") &&
         !includes(log,"WM_KEY"),"unexpected identifying fields");
   CHECK(clean_settings(),"clean log test");
   puts("PASS opt-in diagnostics, one local file, open, closed and final audio records, aggregate key counts");
   return 0;
}
