/* Win32 only. The main thread drains an in-memory queue into a single
 * local file. Scanning a module or loading a set never starts a log.
 * SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <shellapi.h>

uint64_t mt_diag_clock(void) {
   LARGE_INTEGER t;
   QueryPerformanceCounter(&t);
   return (uint64_t)t.QuadPart;
}
void mt_diag_init(MtDiagnostics *d) {
   atomic_init(&d->state,0);
   atomic_init(&d->head,0);
   atomic_init(&d->tail,0);
   atomic_init(&d->dropped,0);
   LARGE_INTEGER hz;
   QueryPerformanceFrequency(&hz);
   d->hz = (uint64_t)hz.QuadPart;
}
/* Distinguish the three hosts in a shared test log. Do not retain an
 * arbitrary host string, version, path or window title. */
void mt_diag_host(MtDiagnostics *d, const char *name) {
   d->family = "other";
   if (!name) return;
   const char *const prefix[] = {"Ableton Live","Live","FL Studio","Reason"};
   const char *const family[] = {"Live","Live","FL-Studio","Reason"};
   for (unsigned i = 0; i < sizeof prefix/sizeof *prefix; ++i) {
      size_t n = strlen(prefix[i]);
      if (!_strnicmp(name,prefix[i],n) && (!name[n] || name[n] == ' ' || name[n] == '-')) {
         d->family = family[i];
         return;
      }
   }
}
static bool diagPath(const MtDiagnostics *d, WCHAR *dir) {
   DWORD len = GetEnvironmentVariableW(d->temp ? L"TEMP" : L"LOCALAPPDATA",dir,PATH_CAP);
   if (!len || len > PATH_CAP-64) return false;
   wcscat(dir,L"\\Mono Super Test");
   return CreateDirectoryW(dir,NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
}
static HANDLE diagFile(MtDiagnostics *d) {
   WCHAR path[PATH_CAP];
   if (!diagPath(d,path)) return INVALID_HANDLE_VALUE;
   wcscat(path,L"\\Mono Super Test.log");
   HANDLE f = CreateFileW(path,FILE_APPEND_DATA|GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                          NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
   if (f != INVALID_HANDLE_VALUE) {
      LARGE_INTEGER n;
      if (!GetFileSizeEx(f,&n) || n.QuadPart >= 8*1024*1024) {
         CloseHandle(f);
         return INVALID_HANDLE_VALUE;
      }
   }
   return f;
}
static bool diagLine(HANDLE f, const MtDiagnostics *d, uint64_t now, const char *fmt, ...) {
   char line[1024];
   int n = snprintf(line,sizeof line,"%08x +%.3fs ",d->id,(double)(now-d->origin)/d->hz);
   va_list args;
   va_start(args,fmt);
   int len = vsnprintf(line+n,sizeof line-n-2,fmt,args);
   va_end(args);
   if (len < 0 || (size_t)len >= sizeof line-n-2) return false;
   n += len;
   line[n++] = '\r';
   line[n++] = '\n';
   DWORD written;
   return WriteFile(f,line,n,&written,NULL) && written == (DWORD)n;
}
static unsigned diagPercentile(const MtTiming *t, unsigned percent) {
   unsigned seen = 0;
   for (unsigned i = 0; i < MT_DIAG_BUCKETS; ++i) {
      seen += t->hist[i];
      if (seen * 100 >= t->blocks * percent) return i;
   }
   return 100;
}
static void diagAudio(HANDLE f, const MtDiagnostics *d, const MtTiming *t) {
   if (!t->blocks) return;
   double scale = 100.0*t->rate / ((double)d->hz * t->frames);
   diagLine(f,d,t->end,
     "audio editor=%s offline=%d rate=%.0f bits=%u outs=%u block=%u..%u calls=%u playing=%u events=%u "
     "mean_us=%.2f buffer_pct=%.3f p50=%u p95=%u p99=%u peak_pct=%.2f over=%u adapter_pct=%.3f",
     t->visible ? "open" : "closed",t->offline,t->rate,t->bits,t->outputs,t->min,t->max,t->blocks,
     t->playing,t->events,1e6*t->ticks/d->hz/t->blocks,scale*t->ticks,diagPercentile(t,50),
     diagPercentile(t,95),diagPercentile(t,99),t->worst,t->overruns,scale*t->adapter);
}
static void diagUi(HANDLE f, MtDiagnostics *d, View *v, uint64_t now, const char *action) {
   MtUiTiming *u = &d->ui;
   Platform *p = v->platform;
   HWND h = p->window;
   PixelExtent physical = measureDisplay(h,(PixelExtent){v->width,v->height});
   int awareness = GetAwarenessFromDpiAwarenessContext(GetWindowDpiAwarenessContext(h));
   const char *path = p->presenter.device ? (p->warp ? "warp" : "hardware") : p->retry ? "fallback" : "dib";
   diagLine(f,d,now,
      "ui %s ms=%.0f dpi=%u awareness=%d zoom=%.1f client=%ux%u physical=%ux%u drawn=%ux%u path=%s font=%s "
      "ticks=%u tick_ms=%.2f paints=%u partial=%u paint_ms=%.2f worst_ms=%.2f capture=%d focused=%d child_focus=%d panel=%d clicks=%u",
      action,1e3*(now-d->last)/d->hz,GetDpiForWindow(h),awareness,100.0*mt_ui_logical_width(v->p)/MT_GUI_W,
      v->width,v->height,physical.w,physical.h,p->buffer.pixels.w,p->buffer.pixels.h,path,p->fallback ? "fallback" : "Consolas",
      u->ticks,u->tickMs,u->paints,u->reused,u->paintMs,u->maxPaint,v->keys,v->focused,GetFocus()==h,v->panel.mode,u->clicks);
   if (u->switches || u->refreshes || u->focusLost || u->repaints)
      diagLine(f,d,now,"view track_switches=%u other_refreshes=%u lost_child_focus=%u redraws=%u",
               u->switches,u->refreshes,u->focusLost,u->repaints);
   if (u->focusIn || u->focusOut || u->hostFocus || u->presses[0] || u->presses[1] || u->releases[0] ||
       u->releases[1] || u->unknown || u->captures || u->grid || u->cancel || u->applied)
      diagLine(f,d,now,
         "keys focus_in=%u focus_out=%u host_focus=%u native_down=%u native_up=%u native_handled_down=%u "
         "host_down=%u host_up=%u host_handled_down=%u unknown=%u repeat=%u capture_changes=%u kit_open=%u kit_cancel=%u kit_apply=%u "
         "reserved=%u shortcut_down=%u shortcut_up=%u shortcut_repeat=%u anonymous_up=%u unknown_up=%u",
         u->focusIn,u->focusOut,u->hostFocus,u->presses[0],u->releases[0],u->took[0],u->presses[1],u->releases[1],
         u->took[1],u->unknown,u->repeats,u->captures,u->grid,u->cancel,u->applied,
         u->reserved,u->shortcutDown,u->shortcutUp,u->shortcutRepeat,u->anonymousUp,u->unknownUp);
   if (u->nativeWheel || u->hostWheel || u->horizontal)
      diagLine(f,d,now,
         "wheel native=%u host=%u horizontal=%u accepted=%u fractional=%u opposite=%u filtered=%u accelerated=%u abs_in=%.3f abs_out=%.3f max_in=%.3f max_gain=%.2f",
         u->nativeWheel,u->hostWheel,u->horizontal,u->accepted,u->partial,u->reverse,u->held,u->fast,u->raw,u->motion,u->maxDelta,u->maxGain);
   if (u->setSize || u->resize[0] || u->resize[1] || u->resize[2] || u->resize[3])
      diagLine(f,d,now,
         "size width=%u height=%u corner=%u fit=%u last_request=%ux%u adjusted=%ux%u applied=%u off_ratio=%u at=%ux%u",
         u->resize[1],u->resize[2],u->resize[3],u->resize[0],u->requestW,u->requestH,u->resultW,u->resultH,u->setSize,u->distorted,v->width,v->height);
   *u = (MtUiTiming){0};
   d->last = now;
}
static void diagWrite(MtDiagnostics *d, View *v, const char *action, bool stopped) {
   uint64_t now = mt_diag_clock();
   d->next = now + d->hz;
   HANDLE f = diagFile(d);
   if (f == INVALID_HANDLE_VALUE && !d->started && !d->temp) {
      d->temp = true;
      f = diagFile(d);
   }
   d->written = f != INVALID_HANDLE_VALUE;
   if (!d->written) return;
   if (!d->started) {
#ifdef MT_VST3
      const char *format = "VST3";
#else
      const char *format = "CLAP";
#endif
      d->started = diagLine(f,d,now,"%s %s build=%d %s %s x64 daw=%s | wall time per buffer, percentiles in whole %% capped at 100",
                             MT_NAME,MT_VERSION,MT_BUILD,MT_COMMIT,format,d->family);
   }
   unsigned tail = atomic_load_explicit(&d->tail,memory_order_relaxed);
   unsigned head = atomic_load_explicit(&d->head,memory_order_acquire);
   while (tail != head) {
      diagAudio(f,d,&d->queue[tail]);
      tail = (tail+1) % MT_DIAG_QUEUE;
      atomic_store_explicit(&d->tail,tail,memory_order_release);
   }
   if (stopped) {
      /* Only deactivate/destroy can take the unfinished audio record. */
      diagAudio(f,d,&d->accumulating);
      d->accumulating = (MtTiming){0};
   }
   unsigned drops = atomic_exchange_explicit(&d->dropped,0,memory_order_relaxed);
   if (drops) diagLine(f,d,now,"audio queue full, omitted=%u",drops);
   if (v) diagUi(f,d,v,now,action);
   else diagLine(f,d,now,"%s",action);
   CloseHandle(f);
}
void mt_diag_stop(MtDiagnostics *d) {
   if (atomic_load_explicit(&d->state,memory_order_relaxed)) diagWrite(d,NULL,"stopped",true);
}
static void diagVisible(View *v, bool show) {
   MtDiagnostics *d = v->diag;
   if (!d || !v->platform->window) return;
   unsigned old = atomic_load_explicit(&d->state,memory_order_relaxed);
   if (!show && old != 2) return;
   if (!old) {
      d->last = d->origin = mt_diag_clock();
      d->id = (unsigned)d->origin;
   }
   atomic_store_explicit(&d->state,show ? 2 : 1,memory_order_release);
   if (show != (old == 2)) diagWrite(d,v,show ? "opened" : "closed",false);
}
bool mt_diag_folder(void *gui) {
   View *v = gui;
   MtDiagnostics *d = v->diag;
   WCHAR path[PATH_CAP];
   if (!d) return false;
   diagWrite(d,v,"show-log",false);
   return d->written && diagPath(d,path) &&
          (INT_PTR)ShellExecuteW(v->platform->window,L"open",path,NULL,NULL,SW_SHOWNORMAL) > 32;
}
