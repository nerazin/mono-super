/* Bridge editor changes to the host on the main thread.
 * SPDX-License-Identifier: GPL-3.0-only */
static bool push_edit(const clap_output_events_t *out, const clap_event_header_t *h) {
   Instrument *s = out->ctx;
   IComponentHandler *handler = s->handler;
   if (h->type == CLAP_EVENT_PARAM_VALUE) {
      const clap_event_param_value_t *e = (const void *)h;
      Control *c = control(s, e->param_id);
      if (c && handler) {
         atomic_store(&c->pending, false);
         handler->lpVtbl->performEdit(handler, e->param_id, normalize(c, e->value));
      }
   } else if (h->type == CLAP_EVENT_PARAM_GESTURE_BEGIN || h->type == CLAP_EVENT_PARAM_GESTURE_END) {
      ParamID id = ((const clap_event_param_gesture_t *)h)->param_id;
      if (h->type == CLAP_EVENT_PARAM_GESTURE_BEGIN) {
         ++s->gestures;
         if (handler) handler->lpVtbl->beginEdit(handler, id);
      } else {
         if (handler) handler->lpVtbl->endEdit(handler, id);
         if (s->gestures) --s->gestures;
      }
   }
   return true;
}
static void send_edits(Instrument *s) {
   const clap_output_events_t out = {s, push_edit};
   mt_vst3_edits(s->p, &out);
}
/* Send beginEdit before the first move and the last pending value before
 * endEdit. Keep normal controller-rate updates in between. Never call
 * restartComponent on the mouse event's stack, or in the middle of a drag. */
void mt_vst3_boundary(const clap_host_t *host) {
   Instrument *s = host->host_data;
   if (s->dispatching || !s->p) { atomic_store(&s->edits,true); return; }
   retain(&s->component);
   s->dispatching = true;
   atomic_store(&s->edits,false);
   send_edits(s);
   s->dispatching = false;
   drop(&s->component);
}
static void dispatch(Instrument *s) {
   if (s->dispatching || !s->p) return;
   if (!atomic_load(&s->callback) && !atomic_load(&s->edits) && !atomic_load(&s->restart) && !atomic_load(&s->dirty)) return;
   /* restartComponent can synchronously close the view. */
   retain(&s->component);
   s->dispatching = true;
   if (atomic_exchange(&s->callback, false)) s->p->on_main_thread(s->p);
   if (atomic_exchange(&s->edits, false)) send_edits(s);
   IComponentHandler *handler = s->handler;
   if (handler && !s->gestures) {
      handler->lpVtbl->addRef(handler);
      int flags = atomic_exchange(&s->restart, 0);
      if (flags) handler->lpVtbl->restartComponent(handler, flags);
      if (atomic_exchange(&s->dirty, false)) {
         IComponentHandler2 *h = NULL;
         if (handler->lpVtbl->queryInterface(handler, Steinberg_Vst_IComponentHandler2_iid, (void **)&h) == OK && h) {
            h->lpVtbl->setDirty(h, 1);
            h->lpVtbl->release(h);
         }
      }
      handler->lpVtbl->release(handler);
   }
   s->dispatching = false;
   drop(&s->component);
}
static void request_callback(const clap_host_t *h) { Instrument *s = h->host_data; atomic_store(&s->callback, true); }
static void request_flush(const clap_host_t *h) { Instrument *s = h->host_data; atomic_store(&s->edits, true); }
static void state_dirty(const clap_host_t *h) { Instrument *s = h->host_data; atomic_store(&s->dirty, true); }
static void latency_changed(const clap_host_t *h) { Instrument *s = h->host_data; atomic_fetch_or(&s->restart, V_RESTART(LatencyChanged)); }
static void rescan(const clap_host_t *h, clap_param_rescan_flags f) {
   Instrument *s = h->host_data;
   int flags = 0;
   if (f & (CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_ALL)) flags |= V_RESTART(ParamValuesChanged);
   if (f & (CLAP_PARAM_RESCAN_INFO | CLAP_PARAM_RESCAN_TEXT | CLAP_PARAM_RESCAN_ALL)) flags |= V_RESTART(ParamTitlesChanged);
   atomic_fetch_or(&s->restart, flags);
}
static void clear(const clap_host_t *h, clap_id id, clap_param_clear_flags f) { (void)h; (void)id; (void)f; }
static bool request_resize(const clap_host_t *h, uint32_t w, uint32_t height) {
   Instrument *s = h->host_data;
   Editor *e = s->editor;
   if (!e || !e->frame || !e->attached) return false;
   ViewRect size = {0, 0, (int32_t)w, (int32_t)height};
   return e->frame->lpVtbl->resizeView(e->frame, &e->view, &size) == OK;
}
static bool no_window(const clap_host_t *h) { (void)h; return false; }
#if defined(__linux__)
static bool register_timer(const clap_host_t *h, uint32_t ms, clap_id *id) {
   (void)ms;
   Instrument *s = h->host_data;
   if (!id || s->timer) return false;
   *id = 1;
   s->timer = true;
   return true;
}
static bool unregister_timer(const clap_host_t *h, clap_id id) {
   Instrument *s = h->host_data;
   if (id != 1 || !s->timer) return false;
   s->timer = false;
   return true;
}
#endif
static const void *host_extension(const clap_host_t *h, const char *name) {
   (void)h;
   static const clap_host_params_t params = {rescan, clear, request_flush};
   static const clap_host_gui_t gui = {.request_resize = request_resize, .request_show = no_window, .request_hide = no_window};
   static const clap_host_state_t state = {state_dirty};
   static const clap_host_latency_t latency = {latency_changed};
   if (!strcmp(name, CLAP_EXT_PARAMS)) return &params;
   if (!strcmp(name, CLAP_EXT_STATE)) return &state;
   if (!strcmp(name, CLAP_EXT_GUI)) return &gui;
   if (!strcmp(name, CLAP_EXT_LATENCY)) return &latency;
#if defined(__linux__)
   static const clap_host_timer_support_t timers = {register_timer, unregister_timer};
   if (!strcmp(name, CLAP_EXT_TIMER_SUPPORT)) return &timers;
#endif
   return NULL;
}
static Result VCALL handler_set(void *self, IComponentHandler *h) {
   Instrument *s = CONTROLLER(self);
   IComponentHandler *old = s->handler;
   if (h) h->lpVtbl->addRef(h);
   s->handler = h;
   if (old) old->lpVtbl->release(old);
   /* Automation, kit changes and incoming SysEx need the main thread
    * even when the editor has never been opened. */
   if (s->p && h) start_clock(s);
   else if (!s->editor || !s->editor->attached) stop_clock(s);
   return OK;
}

static uint32_t VCALL view_retain(void *self) { return atomic_fetch_add(&((Editor *)self)->refs, 1) + 1; }
static Result VCALL frame_set(void *self, IPlugFrame *frame);
static bool ensure_gui(Editor *e) {
   Instrument *s = e->s;
   if (!s->p) return false;
   if (e->created) return true;
   bool floating = false;
   const char *api = NULL;
   if (!s->gui->get_preferred_api(s->p,&api,&floating) || floating || !s->gui->create(s->p,api,false)) return false;
   e->created = true;
#if !defined(__APPLE__)
   if (e->scale) s->gui->set_scale(s->p,e->scale);
#endif
   return true;
}
static uint32_t VCALL view_drop(void *self) {
   Editor *e = self;
   uint32_t refs = atomic_fetch_sub(&e->refs, 1) - 1;
   if (!refs) {
      Instrument *s = e->s;
      if (e->attached) detach(e);
      frame_set(e, NULL);
      if (e->created && s->p && s->editor == e) s->gui->destroy(s->p);
      s->editor = NULL;
      drop(&s->component);
      free(e);
   }
   return refs;
}
static Result VCALL view_query(void *self, const UID iid, void **out) {
   if (!out) return INVALID;
   *out = NULL;
   if (!iid) return UNSUPPORTED;
   if (UID_IS(iid, FUnknown) || UID_IS(iid, IPlugView)) *out = self;
#if !defined(__APPLE__)
   else if (UID_IS(iid,IPlugViewContentScaleSupport)) *out = &((Editor *)self)->density;
#endif
   else return UNSUPPORTED;
   view_retain(self);
   return OK;
}
#if !defined(__APPLE__)
static uint32_t VCALL density_add(void *ptr) { return view_retain(OWNER(Editor,ptr,density)); }
static uint32_t VCALL density_drop(void *ptr) { return view_drop(OWNER(Editor,ptr,density)); }
static Result VCALL density_query(void *ptr, const UID iid, void **out) {
   return view_query(OWNER(Editor,ptr,density),iid,out);
}
static Result VCALL density_set(void *ptr, float factor) {
   Editor *e = OWNER(Editor,ptr,density);
   if (!ensure_gui(e) || !e->s->gui->set_scale(e->s->p,factor)) return NO;
   e->scale = factor;
   return OK;
}
#endif

/* The audio thread only sets flags. Rebuilds and host gestures are
 * dispatched by the UI run loop. Windows timers use a private message
 * window so independent instances can share the same thread. */
#if defined(__APPLE__)
static void pulse(CFRunLoopTimerRef timer, void *info) { (void)timer; dispatch(info); }
static bool start_clock(Instrument *s) {
   if (s->timer) return true;
   CFRunLoopTimerContext ctx = {0, s, NULL, NULL, NULL};
   s->timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 0.02, 1.0 / 60, 0, 0, pulse, &ctx);
   if (!s->timer) return false;
   CFRunLoopAddTimer(CFRunLoopGetMain(), s->timer, kCFRunLoopCommonModes);
   return true;
}
static void stop_clock(Instrument *s) {
   if (!s->timer) return;
   CFRunLoopTimerInvalidate(s->timer);
   CFRelease(s->timer);
   s->timer = NULL;
}
#elif defined(_WIN32)
static LRESULT CALLBACK pulse(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
   if (msg == WM_TIMER) {
      Instrument *s = (Instrument *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
      if (s) dispatch(s);
      return 0;
   }
   return DefWindowProcW(hwnd,msg,w,l);
}
static bool start_clock(Instrument *s) {
   if (s->timer) return true;
   s->timer = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
   if (!s->timer) return false;
   SetWindowLongPtrW(s->timer, GWLP_USERDATA, (LONG_PTR)s);
   /* Leave no callback pointer in queued timer messages on unload. */
   if (SetWindowLongPtrW(s->timer,GWLP_WNDPROC,(LONG_PTR)pulse) && SetTimer(s->timer,1,16,NULL)) return true;
   stop_clock(s);
   return false;
}
static void stop_clock(Instrument *s) {
   if (!s->timer) return;
   KillTimer(s->timer, 1);
   SetWindowLongPtrW(s->timer, GWLP_USERDATA, 0);
   DestroyWindow(s->timer);
   s->timer = NULL;
}
#else
static Linux_IRunLoop *host_loop(FUnknown *host) {
   Linux_IRunLoop *loop = NULL;
   if (!host || host->lpVtbl->queryInterface(host,Steinberg_Linux_IRunLoop_iid,(void **)&loop) != OK)
      return NULL;
   return loop;
}
static uint32_t VCALL timer_add(void *ptr) { return retain(&OWNER(Instrument,ptr,tick)->component); }
static uint32_t VCALL timer_drop(void *ptr) { return drop(&OWNER(Instrument,ptr,tick)->component); }
static Result VCALL timer_query(void *ptr, const UID iid, void **out) {
   if (!out) return INVALID;
   *out = NULL;
   if (!iid || (!UID_IS(iid, FUnknown) && !UID_IS(iid, Linux_ITimerHandler))) return UNSUPPORTED;
   *out = ptr;
   timer_add(ptr);
   return OK;
}
static void VCALL pulse(void *ptr) {
   Instrument *s = OWNER(Instrument,ptr,tick);
   if (!s->p || !s->loop) return;
   timer_add(ptr);
   if (s->timer && s->editor && s->editor->attached) {
      const clap_plugin_timer_support_t *timer = s->p->get_extension(s->p, CLAP_EXT_TIMER_SUPPORT);
      timer->on_timer(s->p, 1);
   }
   dispatch(s);
   timer_drop(ptr);
}
static bool start_clock(Instrument *s) {
   static Steinberg_Linux_ITimerHandlerVtbl vt = {timer_query, timer_add, timer_drop, pulse};
   if (s->loop) return true;
   s->tick.lpVtbl = &vt;
   if (s->context && s->context->lpVtbl->registerTimer(s->context,&s->tick,16) == OK) {
      s->loop = s->context;
      s->loop->lpVtbl->addRef(s->loop);
      return true;
   }
   Linux_IRunLoop *loop = s->editor ? host_loop((FUnknown *)s->editor->frame) : NULL;
   if (!loop) return false;
   if (loop->lpVtbl->registerTimer(loop,&s->tick,16) != OK) { loop->lpVtbl->release(loop); return false; }
   s->loop = loop;
   return true;
}
static void stop_clock(Instrument *s) {
   Linux_IRunLoop *loop = s->loop;
   if (!loop) return;
   s->loop = NULL;
   loop->lpVtbl->unregisterTimer(loop,&s->tick);
   loop->lpVtbl->release(loop);
}
#endif
static void release_view_clock(Instrument *s) {
#if defined(__linux__)
   if (!s->handler || s->loop != s->context) stop_clock(s);
#else
   if (!s->handler) stop_clock(s);
#endif
}
static Result VCALL frame_set(void *self, IPlugFrame *frame) {
   Editor *e = self;
   if (e->frame == frame) return OK;
   if (frame) frame->lpVtbl->addRef(frame);
#if defined(__linux__)
   if (e->attached) release_view_clock(e->s);
#endif
   if (e->frame) e->frame->lpVtbl->release(e->frame);
   e->frame = frame;
#if defined(__linux__)
   if (frame && e->attached && !start_clock(e->s)) return NO;
#endif
   return OK;
}

static Result VCALL platform(void *self, const char *type) { (void)self; return type && !strcmp(type, VIEW_API) ? OK : NO; }
static Result VCALL attach(void *self, void *parent, const char *type) {
   Editor *e = self;
   Instrument *s = e->s;
   if (e->attached || !parent || platform(self, type) != OK || !ensure_gui(e)) return NO;
   const char *api = NULL;
   bool floating = false;
   if (!s->gui->get_preferred_api(s->p, &api, &floating)) return NO;
   clap_window_t w = {.api = api};
#if defined(__linux__)
   w.x11 = (unsigned long)(uintptr_t)parent;
#else
   w.ptr = parent;
#endif
   if (!start_clock(s)) return NO;
   if (!s->gui->set_parent(s->p, &w) || !s->gui->show(s->p)) {
      release_view_clock(s);
      s->gui->destroy(s->p);
      e->created = false;
      return NO;
   }
   e->attached = true;
   return OK;
}
static Result VCALL detach(void *self) {
   Editor *e = self;
   Instrument *s = e->s;
   if (!e->attached || !s->p) return NO;
   e->attached = false;
   release_view_clock(s);
   s->gui->hide(s->p);
   /* Recreate lazily if the host reuses this view with another parent. */
   s->gui->destroy(s->p);
   e->created = false;
   dispatch(s);
   return OK;
}
static Result VCALL size_get(void *self, ViewRect *r) {
   Instrument *s = ((Editor *)self)->s;
   uint32_t w, h;
   if (!r || !ensure_gui(self) || !s->gui->get_size(s->p, &w, &h)) return NO;
   *r = (ViewRect){0, 0, (int32_t)w, (int32_t)h};
   return OK;
}
static Result VCALL size_check(void *self, ViewRect *r) {
   Instrument *s = ((Editor *)self)->s;
   if (!r || r->right <= r->left || r->bottom <= r->top || !ensure_gui(self)) return INVALID;
   uint32_t w = (uint32_t)r->right - (uint32_t)r->left, h = (uint32_t)r->bottom - (uint32_t)r->top;
   if (!s->gui->adjust_size(s->p, &w, &h) || r->left > INT32_MAX - (int32_t)w || r->top > INT32_MAX - (int32_t)h) return NO;
   r->right = r->left + (int32_t)w;
   r->bottom = r->top + (int32_t)h;
   return OK;
}
static Result VCALL size_set(void *self, ViewRect *r) {
   Instrument *s = ((Editor *)self)->s;
   if (!r || r->right <= r->left || r->bottom <= r->top || !ensure_gui(self)) return INVALID;
   return s->gui->set_size(s->p, (uint32_t)r->right - (uint32_t)r->left, (uint32_t)r->bottom - (uint32_t)r->top) ? OK : NO;
}
static Result VCALL can_resize(void *self) { (void)self; return OK; }
#ifdef _WIN32
/* A host may consume the window message and deliver the key solely via
 * IPlugView. Resolve the current child on each call after track changes. */
static void *current_view(Editor *e) {
   return e->attached && e->s->p ? mt_vst3_window(e->s->p) : NULL;
}
static Result VCALL focus_view(void *self, VBool state) {
   mt_gui_host_focus(current_view(self),state != 0);
   return OK;
}
static Result VCALL wheel(void *self, float distance) {
   return mt_gui_host_wheel(current_view(self),distance) ? OK : NO;
}
static Result VCALL view_down(void *self, TChar k, int16_t code, int16_t mods) {
   return mt_gui_host_key(current_view(self),true,k,code,mods) ? OK : NO;
}
static Result VCALL view_up(void *self, TChar k, int16_t code, int16_t mods) {
   return mt_gui_host_key(current_view(self),false,k,code,mods) ? OK : NO;
}
#else
static Result VCALL focus_view(void *self, VBool state) { (void)self; (void)state; return OK; }
static Result VCALL wheel(void *self, float distance) { (void)self; (void)distance; return NO; }
static Result VCALL view_key(void *self, TChar k, int16_t code, int16_t mods) {
   (void)self; (void)k; (void)code; (void)mods;
   return NO; /* native editor handles keys while focused */
}
#define view_down view_key
#define view_up view_key
#endif
static IPlugView *VCALL create_view(void *self, const char *name) {
   static Steinberg_IPlugViewVtbl vt = {view_query, view_retain, view_drop, platform, attach, detach, wheel, view_down, view_up,
                                         size_get, size_set, focus_view, frame_set, can_resize, size_check};
   Instrument *s = CONTROLLER(self);
   if (!s->p || s->editor || !name || strcmp(name, "editor")) return NULL;
   Editor *e = calloc(1, sizeof *e);
   if (!e) return NULL;
   e->view.lpVtbl = &vt;
#if !defined(__APPLE__)
   static Steinberg_IPlugViewContentScaleSupportVtbl scale = {density_query, density_add, density_drop, density_set};
   e->density.lpVtbl = &scale;
#endif
   atomic_init(&e->refs, 1);
   e->s = s;
   s->editor = e;
   retain(&s->component);
   dispatch(s);
   if (!ensure_gui(e)) { view_drop(e); return NULL; }
   return &e->view;
}
