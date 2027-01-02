/* A host for the two shipping modules. No engine internals.
 * SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <clap/clap.h>
#include <math.h>
#include "settings.h"
#include "../source/vst3/api.h"
#include "../source/mono_version.h"
#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#endif
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, "%s:%d: ", __FILE__, __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); exit(1); } } while (0)
typedef struct {
   const clap_plugin_entry_t *entry;
   const clap_plugin_t *p;
   const clap_plugin_params_t *params;
   const clap_plugin_state_t *state;
   IPluginFactory2 *f;
   IComponent *c;
   IEditController *edit;
   IAudioProcessor *proc;
   IMidiMapping *map;
   bool (*leave)(void);
#if defined(__APPLE__)
   CFBundleRef bundle;
#endif
} Pair;
static void idle(const clap_host_t *h) { (void)h; }
static const void *no_extension(const clap_host_t *h, const char *id) { (void)h; (void)id; return NULL; }
static clap_host_t host = {CLAP_VERSION_INIT, NULL, "Mono Super tests", "Independent DSP", MT_REPO, MT_VERSION,
                           no_extension, idle, idle, idle};
static Pair open_pair_with_context(const char *clap, const char *vst3, FUnknown *context, FUnknown *component_context) {
   Pair t = {0};
   void *a = module_open(clap), *b = module_open(vst3);
   CHECK(a && b, "module load");
   CHECK(!module_symbol(a, "GetPluginFactory") && !module_symbol(b, "clap_entry"), "format-specific exports");
   t.entry = module_symbol(a, "clap_entry");
   CHECK(t.entry && t.entry->init(clap), "CLAP entry");
   const clap_plugin_factory_t *f = t.entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
   CHECK(f && f->get_plugin_count(f) == 1, "CLAP factory");
   t.p = f->create_plugin(f, &host, MT_CLAP_ID);
   CHECK(t.p && !strcmp(t.p->desc->id, MT_CLAP_ID) && !strcmp(t.p->desc->name, MT_NAME) &&
         !strcmp(t.p->desc->version, MT_VERSION) && t.p->init(t.p), "CLAP identity");
   t.params = t.p->get_extension(t.p, CLAP_EXT_PARAMS);
   t.state = t.p->get_extension(t.p, CLAP_EXT_STATE);
#if defined(_WIN32)
   bool (*enter)(void) = module_symbol(b, "InitDll");
   t.leave = module_symbol(b, "ExitDll");
   CHECK(enter && enter() && t.leave, "DLL entry");
#elif defined(__APPLE__)
   bool (*enter)(CFBundleRef) = module_symbol(b, "bundleEntry");
   t.leave = module_symbol(b, "bundleExit");
   CFURLRef path = CFURLCreateFromFileSystemRepresentation(NULL,(const UInt8 *)vst3,(CFIndex)strlen(vst3),true);
   CHECK(path,"VST3 bundle path");
   t.bundle = CFBundleCreate(NULL,path);
   CFRelease(path);
   CHECK(enter && t.bundle && enter(t.bundle) && t.leave, "VST3 bundle entry");
#else
   bool (*enter)(void *) = module_symbol(b, "ModuleEntry");
   t.leave = module_symbol(b, "ModuleExit");
   CHECK(enter && enter(b) && t.leave, "VST3 entry");
#endif
   IPluginFactory *(VCALL *factory)(void) = module_symbol(b, "GetPluginFactory");
   CHECK(factory, "VST3 factory export");
   IPluginFactory *base = factory();
   CHECK(base && !base->lpVtbl->queryInterface(base, Steinberg_IPluginFactory2_iid, (void **)&t.f), "factory2");
   base->lpVtbl->release(base);
   PClassInfo2 info;
   CHECK(t.f->lpVtbl->countClasses(t.f) == 1 && !t.f->lpVtbl->getClassInfo2(t.f, 0, &info) &&
         !memcmp(info.cid, mono_super_cid, 16) && !strcmp(info.version, MT_VERSION) && !strcmp(info.name, MT_NAME) &&
         !strcmp(info.subCategories, "Instrument|Synth"), "VST3 identity");
   IPluginFactory3 *modern = NULL;
   PClassInfoW unicode;
   CHECK(!t.f->lpVtbl->queryInterface(t.f,Steinberg_IPluginFactory3_iid,(void **)&modern) && modern,"factory3");
   CHECK(!modern->lpVtbl->getClassInfoUnicode(modern,0,&unicode) && !memcmp(info.cid,unicode.cid,16) &&
         !strcmp(info.category,unicode.category) && !strcmp(info.subCategories,unicode.subCategories),"Unicode identity");
   for (size_t i = 0; i <= strlen(info.name); ++i) CHECK(info.name[i] == unicode.name[i],"Unicode name");
   for (size_t i = 0; i <= strlen(info.version); ++i) CHECK(info.version[i] == unicode.version[i],"Unicode version");
   CHECK(!modern->lpVtbl->setHostContext(modern,context),"supply host context");
   CHECK(!t.f->lpVtbl->createInstance(t.f, info.cid, Steinberg_Vst_IComponent_iid, (void **)&t.c), "component");
   CHECK(!modern->lpVtbl->setHostContext(modern,NULL),"release host context");
   modern->lpVtbl->release(modern);
   CHECK(!t.c->lpVtbl->initialize(t.c, component_context), "initialize");
   CHECK(!t.c->lpVtbl->queryInterface(t.c, Steinberg_Vst_IEditController_iid, (void **)&t.edit), "controller");
   CHECK(!t.c->lpVtbl->queryInterface(t.c, Steinberg_Vst_IAudioProcessor_iid, (void **)&t.proc), "processor");
   CHECK(!t.edit->lpVtbl->queryInterface(t.edit, Steinberg_Vst_IMidiMapping_iid, (void **)&t.map), "MIDI mapping");
   return t;
}
static Pair open_pair(const char *clap, const char *vst3) { return open_pair_with_context(clap,vst3,NULL,NULL); }
static void close_pair(Pair *t) {
   t->p->destroy(t->p);
   t->entry->deinit();
   t->map->lpVtbl->release(t->map);
   t->edit->lpVtbl->release(t->edit);
   t->proc->lpVtbl->release(t->proc);
   CHECK(!t->c->lpVtbl->terminate(t->c) && !t->c->lpVtbl->release(t->c), "terminate");
   t->f->lpVtbl->release(t->f);
   CHECK(t->leave(), "VST3 module exit");
#if defined(__APPLE__)
   CFRelease(t->bundle);
#endif
}
