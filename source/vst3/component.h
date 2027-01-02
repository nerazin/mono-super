/* VST3 lifecycle, state, ports, interface tables and module entry points.
 * SPDX-License-Identifier: GPL-3.0-only */

static Result VCALL active_set(void *self, VBool on) {
   Instrument *s = COMPONENT(self);
   if (!s->p) return NO;
   if (s->active == !!on) return OK;
   if (on) {
      s->discard = calloc((size_t)s->setup.maxSamplesPerBlock, sizeof(double));
      if (!s->discard) return Steinberg_kOutOfMemory;
      if (!s->p->activate(s->p, s->setup.sampleRate, 1, (uint32_t)s->setup.maxSamplesPerBlock)) {
         free(s->discard);
         s->discard = NULL;
         return NO;
      }
      s->steady = 0;
      s->bpm = 120;
   } else {
      if (s->processing) processing(&s->processor, 0);
      s->p->deactivate(s->p);
      free(s->discard);
      s->discard = NULL;
   }
   s->active = !!on;
   return OK;
}
static Result VCALL initialize(void *self, FUnknown *context) {
   (void)context;
   Instrument *s = COMPONENT(self);
   if (s->p) return NO;
   s->host = (clap_host_t){CLAP_VERSION_INIT, s, "Mono Super VST3", MT_VENDOR, MT_REPO, MT_VERSION,
                           host_extension, request_callback, request_callback, request_callback};
   const clap_plugin_factory_t *f = clap_entry.get_factory(CLAP_PLUGIN_FACTORY_ID);
   const clap_plugin_descriptor_t *d = f->get_plugin_descriptor(f, 0);
   s->p = f->create_plugin(f, &s->host, d->id);
   if (!s->p) return Steinberg_kOutOfMemory;
   if (s->p->init(s->p)) {
      s->gui = s->p->get_extension(s->p, CLAP_EXT_GUI);
      s->params = s->p->get_extension(s->p, CLAP_EXT_PARAMS);
      s->state = s->p->get_extension(s->p, CLAP_EXT_STATE);
      s->setup = (ProcessSetup){0, V_F32, 1024, 44100};
      s->input = s->output[0] = s->notes = s->replies = true;
      s->output[1] = s->output[2] = false;
      if (s->gui && s->state && s->params && index_controls(s)) {
#ifdef MT_DIAGNOSTICS
         Steinberg_Vst_IHostApplication *app = NULL;
         if (context && !context->lpVtbl->queryInterface(context,Steinberg_Vst_IHostApplication_iid,(void **)&app) && app) {
            String128 name = {0};
            char text[512];
            if (!app->lpVtbl->getName(app,name) && from_utf16(text,name))
               mt_diag_host(mt_diag_instrument(s->p),text);
            app->lpVtbl->release(app);
         }
#endif
#if defined(__linux__)
         if (!s->context && context) s->context = host_loop(context);
#endif
         if (s->handler) start_clock(s);
         return OK;
      }
   }
   s->p->destroy(s->p);
   s->p = NULL;
   return NO;
}
static Result VCALL terminate(void *self) {
   Instrument *s = COMPONENT(self);
   if (!s->p) return NO;
   if (s->editor && s->editor->attached) detach(s->editor);
   if (s->active) active_set(self, 0);
   handler_set(&s->controller, NULL);
#if defined(__linux__)
   if (s->context) s->context->lpVtbl->release(s->context);
   s->context = NULL;
#endif
   s->p->destroy(s->p);
   s->p = NULL;
   return OK;
}
static Result VCALL controller_id(void *self, UID id) {
   (void)self;
   if (id) memset(id, 0, 16);
   return NO;  /* query the component for IEditController */
}
static Result VCALL io_mode(void *self, int32_t mode) { (void)self; (void)mode; return OK; }
static int32_t VCALL bus_count(void *self, int32_t type, int32_t dir) {
   (void)self;
   if (dir != V_IN && dir != V_OUT) return 0;
   return type == V_EVENT ? 1 : type != V_AUDIO ? 0 : dir == V_IN ? 1 : 3;
}
static Result VCALL bus_info(void *self, int32_t type, int32_t dir, int32_t i, BusInfo *out) {
   static const char *const names[3] = {"Out A/B", "Out C/D", "Out E/F"};
   if (!out || i < 0 || i >= bus_count(self, type, dir)) return INVALID;
   *out = (BusInfo){.mediaType = type, .direction = dir, .channelCount = type == V_AUDIO ? 2 : 16,
      .busType = i ? Steinberg_Vst_BusTypes_kAux : Steinberg_Vst_BusTypes_kMain,
      .flags = i ? 0 : Steinberg_Vst_BusInfo_BusFlags_kDefaultActive};
   to_utf16(out->name, type == V_EVENT ? (dir == V_IN ? "Notes" : "MIDI Out") : dir == V_IN ? "In A/B" : names[i]);
   return OK;
}
static Result VCALL route(void *self, RoutingInfo *in, RoutingInfo *out) {
   (void)self;
   if (!in || !out || in->busIndex || in->mediaType != V_AUDIO) return NO;
   *out = *in;
   return OK;
}
static Result VCALL bus_set(void *self, int32_t type, int32_t dir, int32_t i, VBool on) {
   Instrument *s = COMPONENT(self);
   if (i < 0 || i >= bus_count(self, type, dir)) return INVALID;
   bool *slot = type == V_AUDIO ? (dir == V_IN ? &s->input : &s->output[i]) : (dir == V_IN ? &s->notes : &s->replies);
   *slot = !!on;
   return OK;
}

/* The component chunk is the existing MTSU stream. Support partial
 * transfers and both conventions for a read at the end of a chunk. */
static int64_t stream_read(const clap_istream_t *stream, void *dst, uint64_t n) {
   IBStream *src = stream->ctx;
   int32_t want = (int32_t)(n > 65536 ? 65536 : n), got = 0;
   Result r = src->lpVtbl->read(src, dst, want, &got);
   if (got < 0 || got > want || (r != OK && r != NO && !got)) return -1;
   return got;
}
static int64_t stream_write(const clap_ostream_t *stream, const void *src, uint64_t n) {
   IBStream *dst = stream->ctx;
   int32_t want = (int32_t)(n > 65536 ? 65536 : n), put = 0;
   if (dst->lpVtbl->write(dst, (void *)src, want, &put) != OK || put <= 0 || put > want) return -1;
   return put;
}
static Result VCALL state_get(void *self, IBStream *stream) {
   Instrument *s = COMPONENT(self);
   if (!s->p || !stream) return INVALID;
   dispatch(s);
   const clap_ostream_t out = {stream, stream_write};
   return s->state->save(s->p, &out) ? OK : NO;
}
static Result VCALL state_set(void *self, IBStream *stream) {
   Instrument *s = COMPONENT(self);
   if (!s->p || !stream) return INVALID;
   dispatch(s);  /* finish posted editor moves before recalling a project */
   const clap_istream_t in = {stream, stream_read};
   if (!s->state->load(s->p, &in)) return NO;
   for (int i = 0; i < V_IDS; ++i) atomic_store(&s->control[i].pending, false);
   atomic_store(&s->callback, true);
   return OK;
}
/* Combined component and controller. The controller has no second
 * chunk and shares both the project and the initialized object. */
static Result VCALL ctrl_init(void *self, FUnknown *context) { (void)self; (void)context; return OK; }
static Result VCALL ctrl_term(void *self) { (void)self; return OK; }
static Result VCALL component_state(void *self, IBStream *state) { (void)self; (void)state; return OK; }
static Result VCALL no_state(void *self, IBStream *state) { (void)self; (void)state; return Steinberg_kNotImplemented; }

static uint32_t VCALL retain(void *self) { return atomic_fetch_add(&COMPONENT(self)->refs, 1) + 1; }
static uint32_t VCALL drop(void *self) {
   Instrument *s = COMPONENT(self);
   uint32_t n = atomic_fetch_sub(&s->refs, 1) - 1;
   if (!n) {
      if (s->p) terminate(self);
      handler_set(&s->controller, NULL);
#if defined(__linux__)
      if (s->context) s->context->lpVtbl->release(s->context);
#endif
      free(s);
   }
   return n;
}
static Result VCALL query(void *self, const UID iid, void **out) {
   if (!out) return INVALID;
   *out = NULL;
   if (!iid) return INVALID;
   Instrument *s = COMPONENT(self);
   if (UID_IS(iid, FUnknown) || UID_IS(iid, IPluginBase) || VST_IS(iid, IComponent)) *out = &s->component;
   else if (VST_IS(iid, IAudioProcessor)) *out = &s->processor;
   else if (VST_IS(iid, IEditController)) *out = &s->controller;
   else if (VST_IS(iid, IMidiMapping)) *out = &s->mapping;
   else if (VST_IS(iid, IUnitInfo)) *out = &s->groups;
   else if (VST_IS(iid, IProcessContextRequirements)) *out = &s->requirements;
   else return UNSUPPORTED;
   retain(self);
   return OK;
}
#define INTERFACE(member) \
   static Result VCALL member##_query(void *ptr, const UID iid, void **out) { return query(&OWNER(Instrument, ptr, member)->component, iid, out); } \
   static uint32_t VCALL member##_retain(void *ptr) { return retain(&OWNER(Instrument, ptr, member)->component); } \
   static uint32_t VCALL member##_drop(void *ptr) { return drop(&OWNER(Instrument, ptr, member)->component); }
INTERFACE(processor)
INTERFACE(controller)
INTERFACE(mapping)
INTERFACE(groups)
INTERFACE(requirements)
#undef INTERFACE

static Result VCALL create_instance(void *self, const char *cid, const char *iid, void **out) {
   (void)self;
   static Steinberg_Vst_IComponentVtbl base = {query, retain, drop, initialize, terminate, controller_id, io_mode, bus_count, bus_info,
                                                 route, bus_set, active_set, state_set, state_get};
   static Steinberg_Vst_IAudioProcessorVtbl audio = {processor_query, processor_retain, processor_drop, arrangements, arrangement,
                                                      precision, latency, setup, processing, process, tail};
   static Steinberg_Vst_IEditControllerVtbl edit = {controller_query, controller_retain, controller_drop, ctrl_init, ctrl_term,
      component_state, no_state, no_state, param_count, param_info, get_text, parse_text, to_plain, to_normal,
      get_normal, set_normal, handler_set, create_view};
   static Steinberg_Vst_IMidiMappingVtbl mapping = {mapping_query, mapping_retain, mapping_drop, cc_map};
   static Steinberg_Vst_IUnitInfoVtbl units = {groups_query,groups_retain,groups_drop,group_count,group_info,
      no_programs,no_list,no_program,no_attribute,no_pitches,no_pitch,selected_group,select_group,bus_group,no_unit_data};
   static Steinberg_Vst_IProcessContextRequirementsVtbl context = {requirements_query, requirements_retain, requirements_drop, requirements};
   if (!out) return INVALID;
   *out = NULL;
   if (!cid || !iid || memcmp(cid, mono_super_cid, 16)) return UNSUPPORTED;
   Instrument *s = calloc(1, sizeof *s);
   if (!s) return Steinberg_kOutOfMemory;
   s->component.lpVtbl = &base;
   s->processor.lpVtbl = &audio;
   s->controller.lpVtbl = &edit;
   s->mapping.lpVtbl = &mapping;
   s->groups.lpVtbl = &units;
   s->requirements.lpVtbl = &context;
#if defined(__linux__)
   s->context = ((Factory *)self)->context;
   if (s->context) s->context->lpVtbl->addRef(s->context);
#endif
   atomic_init(&s->refs, 1);
   Result result = query(&s->component, iid, out);
   drop(&s->component);
   return result;
}

/* Keep the host context local to the factory which received it. A host
 * can release that factory while its instruments are still running. */
static uint32_t VCALL factory_add(void *self) { return atomic_fetch_add(&((Factory *)self)->refs, 1) + 1; }
static uint32_t VCALL factory_drop(void *self) {
   Factory *f = self;
   uint32_t n = atomic_fetch_sub(&f->refs, 1) - 1;
   if (!n) {
#if defined(__linux__)
      if (f->context) f->context->lpVtbl->release(f->context);
#endif
      free(f);
   }
   return n;
}
static Result VCALL factory_query(void *self, const UID iid, void **out) {
   if (!out) return INVALID;
   *out = NULL;
   if (!iid || (!UID_IS(iid, FUnknown) && !UID_IS(iid, IPluginFactory) && !UID_IS(iid, IPluginFactory2) &&
                !UID_IS(iid, IPluginFactory3))) return UNSUPPORTED;
   factory_add(self);
   *out = self;
   return OK;
}
static Result VCALL factory_info(void *self, PFactoryInfo *out) {
   (void)self;
   if (!out) return INVALID;
   *out = (PFactoryInfo){.vendor = MT_VENDOR, .url = MT_REPO, .flags = Steinberg_PFactoryInfo_FactoryFlags_kUnicode};
   return OK;
}
static int32_t VCALL class_count(void *self) { (void)self; return 1; }
static Result VCALL class_info(void *self, int32_t index, PClassInfo *out) {
   (void)self;
   if (index || !out) return INVALID;
   *out = (PClassInfo){.cardinality = Steinberg_PClassInfo_ClassCardinality_kManyInstances,
                       .category = "Audio Module Class", .name = MT_NAME};
   memcpy(out->cid, mono_super_cid, sizeof out->cid);
   return OK;
}
static Result VCALL class_info2(void *self, int32_t index, PClassInfo2 *out) {
   PClassInfo info;
   if (!out || class_info(self, index, &info) != OK) return INVALID;
   *out = (PClassInfo2){.vendor = MT_VENDOR, .version = MT_VERSION};
   memcpy(out, &info, sizeof info);
   snprintf(out->subCategories, sizeof out->subCategories, "%s", Steinberg_Vst_PlugType_kInstrumentSynth);
   snprintf(out->sdkVersion, sizeof out->sdkVersion, "%s", Steinberg_Vst_SDKVersionString);
   return OK;
}
static Result VCALL class_unicode(void *self, int32_t index, PClassInfoW *out) {
   PClassInfo2 info;
   if (!out || class_info2(self,index,&info) != OK) return INVALID;
   *out = (PClassInfoW){.cardinality = info.cardinality, .classFlags = info.classFlags};
   memcpy(out->cid, info.cid, sizeof info.cid);
   memcpy(out->category, info.category, sizeof info.category);
   memcpy(out->subCategories, info.subCategories, sizeof info.subCategories);
   utf16(out->name,64,info.name);
   utf16(out->vendor,64,info.vendor);
   utf16(out->version,64,info.version);
   utf16(out->sdkVersion,64,info.sdkVersion);
   return OK;
}
static Result VCALL factory_context(void *self, FUnknown *context) {
#if defined(__linux__)
   Factory *f = self;
   Linux_IRunLoop *old = f->context;
   f->context = host_loop(context);
   if (old) old->lpVtbl->release(old);
#else
   (void)self; (void)context;
#endif
   return OK;
}
#ifdef _WIN32
#define VEXPORT __declspec(dllexport)
#else
#define VEXPORT __attribute__((visibility("default")))
#endif
VEXPORT IPluginFactory *VCALL GetPluginFactory(void) {
   static Steinberg_IPluginFactory3Vtbl methods = {factory_query, factory_add, factory_drop, factory_info,
      class_count, class_info, create_instance, class_info2, class_unicode, factory_context};
   if (!clap_entry.init(NULL)) return NULL;
   Factory *f = calloc(1,sizeof *f);
   if (!f) return NULL;
   f->factory.lpVtbl = &methods;
   atomic_init(&f->refs,1);
   return (IPluginFactory *)f;
}
#if defined(__APPLE__)
VEXPORT bool bundleEntry(CFBundleRef bundle) { (void)bundle; return clap_entry.init(NULL); }
VEXPORT bool bundleExit(void) { clap_entry.deinit(); return true; }
#elif defined(_WIN32)
VEXPORT bool InitDll(void) { return clap_entry.init(NULL); }
VEXPORT bool ExitDll(void) { clap_entry.deinit(); return true; }
#else
VEXPORT bool ModuleEntry(void *handle) { (void)handle; return clap_entry.init(NULL); }
VEXPORT bool ModuleExit(void) { clap_entry.deinit(); return true; }
#endif
