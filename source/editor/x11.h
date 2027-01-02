/* One private X connection per child. Only the host's main thread touches
 * Xlib and Cairo. The optional helper only requests CLAP main callbacks.
 * SPDX-License-Identifier: GPL-3.0-only */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/XKBlib.h>
#include <cairo/cairo-xlib.h>
#include <pthread.h>
struct Platform {
   Display *display;
   Window child, parent;
   Atom embed, info;
   cairo_surface_t *target, *buffer;
   const clap_host_t *host;
   const clap_host_timer_support_t *timers;
   clap_id timer;
   pthread_t worker;
   _Atomic bool stop, awake;
   bool started, keys[256];
   int lastX, lastY;
   Time click;
};
#include "portal.h"
static double seconds(void) {
   struct timespec ts;
   clock_gettime(CLOCK_MONOTONIC,&ts);
   return ts.tv_sec + ts.tv_nsec*1e-9;
}
static void sourceColor(Canvas *c, Ink ink) {
   unsigned u = ink.rgb;
   cairo_set_source_rgba(c->native,((u>>16)&255)/255.0,((u>>8)&255)/255.0,(u&255)/255.0,c->alpha*ink.a);
}
static void renderPath(Canvas *c, bool fill) {
   cairo_t *cr = c->native;
   sourceColor(c,c->ink);
   cairo_new_path(cr);
   for (int i = 0; i < c->n; ++i) {
      Point p = c->path[i].p;
      if (c->path[i].start) cairo_move_to(cr,p.x,p.y);
      else cairo_line_to(cr,p.x,p.y);
   }
   if (fill) cairo_fill(cr);
   else { cairo_set_line_width(cr,c->width); cairo_stroke(cr); }
}
static void paintRect(Canvas *c, Rect r) {
   cairo_t *cr = c->native;
   sourceColor(c,c->ink);
   cairo_rectangle(cr,minX(r),minY(r),r.size.width,r.size.height);
   cairo_fill(cr);
}
static void renderOval(Canvas *c, Rect r, bool fill, bool dash) {
   if (r.size.width <= 0 || r.size.height <= 0) return;
   cairo_t *cr = c->native;
   sourceColor(c,c->ink);
   cairo_save(cr);
   cairo_translate(cr,midX(r),midY(r));
   cairo_scale(cr,r.size.width/2,r.size.height/2);
   cairo_arc(cr,0,0,1,0,2*M_PI);
   cairo_restore(cr);
   if (fill) cairo_fill(cr);
   else {
      const double gaps[] = {3,3};
      if (dash) cairo_set_dash(cr,gaps,2,0);
      cairo_set_line_width(cr,c->width);
      cairo_stroke(cr);
      if (dash) cairo_set_dash(cr,NULL,0,0);
   }
}
/* A filename can contain arbitrary bytes on Linux. Avoid poisoning the
 * entire Cairo context with an invalid UTF-8 entry. */
static bool validText(const char *text) {
   const unsigned char *p = (const unsigned char *)text;
   while (*p) {
      unsigned a = *p++;
      if (a < 0x80) continue;
      if (a < 0xc2 || a > 0xf4 || (a == 0xe0 && *p < 0xa0) || (a == 0xed && *p >= 0xa0) ||
          (a == 0xf0 && *p < 0x90) || (a == 0xf4 && *p >= 0x90)) return false;
      int extra = a < 0xe0 ? 1 : a < 0xf0 ? 2 : 3;
      while (extra--) if ((*p++ & 0xc0) != 0x80) return false;
   }
   return true;
}
static void drawText(Canvas *c, const char *s, Rect r, double size, Weight w, Ink ink, Align align) {
   if (!s || !*s || r.size.width <= 0 || r.size.height <= 0) return;
   if (!validText(s)) s = "[unreadable name]";
   cairo_t *cr = c->native;
   cairo_save(cr);
   cairo_select_font_face(cr,"DejaVu Sans Mono",CAIRO_FONT_SLANT_NORMAL,w >= SEMI ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
   cairo_set_font_size(cr,size);
   cairo_text_extents_t ext;
   cairo_text_extents(cr,s,&ext);
   const double x = align == CENTER ? midX(r)-ext.x_advance/2 : align == RIGHT ? maxX(r)-ext.x_advance : minX(r);
   if (ext.x_advance > r.size.width) {
      cairo_rectangle(cr,minX(r)-0.25,minY(r)-0.5,r.size.width+0.5,r.size.height+1);
      cairo_clip(cr);
   }
   sourceColor(c,ink);
   cairo_move_to(cr,x,midY(r)+size*0.36);
   cairo_show_text(cr,s);
   cairo_restore(cr);
}
static void repaint(View *v) {
   Platform *p = v->platform;
   if (!p->child || !v->visible || !v->dirty || !p->buffer) return;
   cairo_t *cr = cairo_create(p->buffer);
   cairo_scale(cr,(double)v->width/MT_GUI_W,(double)v->height/MT_GUI_H);
   cairo_set_line_join(cr,CAIRO_LINE_JOIN_ROUND);
   cairo_set_line_cap(cr,CAIRO_LINE_CAP_ROUND);
   cairo_font_options_t *options = cairo_font_options_create();
   cairo_font_options_set_hint_metrics(options,CAIRO_HINT_METRICS_OFF);
   cairo_font_options_set_hint_style(options,CAIRO_HINT_STYLE_SLIGHT);
   cairo_set_font_options(cr,options);
   cairo_font_options_destroy(options);
   Canvas c = {.native = cr};
   drawEditor(v,&c);
   cairo_destroy(cr);
   cr = cairo_create(p->target);
   cairo_set_source_surface(cr,p->buffer,0,0);
   cairo_set_operator(cr,CAIRO_OPERATOR_SOURCE);
   cairo_paint(cr);
   cairo_destroy(cr);
   cairo_surface_flush(p->target);
   XFlush(p->display);
}
static unsigned modifiers(unsigned state) {
   return ((state & ShiftMask) ? KEY_SHIFT : 0) | ((state & ControlMask) ? KEY_CTRL : 0) |
          ((state & Mod1Mask) ? KEY_ALT : 0) | ((state & Mod4Mask) ? KEY_SUPER : 0);
}
static int keyCode(KeySym s) {
   switch (s) {
   case XK_Left: return UI_LEFT;
   case XK_Right: return UI_RIGHT;
   case XK_Up: return UI_UP;
   case XK_Down: return UI_DOWN;
   case XK_Page_Up: return UI_PREV;
   case XK_Page_Down: return UI_NEXT;
   case XK_End: return UI_END;
   case XK_Delete: return UI_DELETE;
   case XK_BackSpace: return 8;
   case XK_Escape: return 27;
   case XK_Return: case XK_KP_Enter: return 13;
   case XK_Tab: return 9;
   default: return s < 128 ? toupper((int)s) : 0;
   }
}
static void xKey(View *v, XKeyEvent *key, bool down) {
   Platform *p = v->platform;
   int index = key->keycode & 255;
   KeySym s = XLookupKeysym(key,0);
   UiEvent e = {.modifierFlags = modifiers(key->state), .keyCode = keyCode(s), .isARepeat = p->keys[index]};
   p->keys[index] = down;
   if (handleKey(v,e,down)) return;
   if (down && (v->field || v->panel.edit) && !(e.modifierFlags & (KEY_CTRL|KEY_ALT|KEY_SUPER))) {
      char text[32];
      int n = XLookupString(key,text,sizeof text-1,&s,NULL);
      if (n > 0) { text[n] = 0; if (validText(text)) typeText(v,text); }
   }
}
static void xEvent(View *v, XEvent *event) {
   Platform *p = v->platform;
   if (event->xany.window != p->child) return;
   switch (event->type) {
   case Expose: v->dirty = true; break;
   case DestroyNotify: p->child = 0; v->visible = false; ui_closeEditing(v); break;
   case FocusIn: focusChanged(v,true); break;
   case FocusOut:
      /* Switching from implicit pointer focus to explicit keyboard
       * focus on this same child must not close the just-opened menu. */
      if (event->xfocus.detail == NotifyPointer) {
         Window focus;
         int revert;
         XGetInputFocus(p->display,&focus,&revert);
         if (focus == p->child) break;
      }
      memset(p->keys,0,sizeof p->keys);
      focusChanged(v,false);
      break;
   case ClientMessage:
      if (event->xclient.message_type == p->embed) {
         if (event->xclient.data.l[1] == 4) focusChanged(v,true);
         if (event->xclient.data.l[1] == 5) focusChanged(v,false);
      }
      break;
   case KeyPress: case KeyRelease: xKey(v,&event->xkey,event->type == KeyPress); break;
   case LeaveNotify: pointer(v,POINTER_LEAVE,0,(UiEvent){.pos = {-1,-1}}); break;
   case MotionNotify: {
      XMotionEvent *m = &event->xmotion;
      UiEvent e = {.pos = toDesign(v,m->x,m->y), .modifierFlags = modifiers(m->state)};
      pointer(v,POINTER_MOVE,m->state & Button1Mask ? 1 : m->state & Button3Mask ? 3 : 0,e);
      break;
   }
   case ButtonPress: case ButtonRelease: {
      XButtonEvent *b = &event->xbutton;
      if (v->panel.mode == D_PICKER) break;
      bool down = event->type == ButtonPress;
      UiEvent e = {.pos = toDesign(v,b->x,b->y), .modifierFlags = modifiers(b->state), .clickCount = 1};
      if (b->button == 4 || b->button == 5) {
         e.scrollingDeltaY = b->button == 4 ? 1 : -1;
         if (down) pointer(v,POINTER_WHEEL,0,e);
         break;
      }
      if (b->button != 1 && b->button != 3) break;
      if (down) {
         XSetInputFocus(p->display,p->child,RevertToParent,CurrentTime);
         if (b->button == 1 && p->click && b->time-p->click < 400 && abs(p->lastX-b->x) <= 5 && abs(p->lastY-b->y) <= 5) e.clickCount = 2;
         p->click = b->button == 1 && e.clickCount == 1 ? b->time : 0;
         p->lastX = b->x; p->lastY = b->y;
      }
      pointer(v,down ? POINTER_DOWN : POINTER_UP,b->button,e);
      break;
   }
   }
}
void mt_gui_pump(void *gui, clap_id timer) {
   View *v = gui;
   Platform *p = v ? v->platform : NULL;
   if (!p || p->timer != timer) return;
   if (p->started) atomic_store(&p->awake,v->visible);
   for (int i = 0; i < 512 && XPending(p->display); ++i) {
      XEvent event;
      XNextEvent(p->display,&event);
      xEvent(v,&event);
   }
   if (v->visible) { pollFiles(v); ui_tick(v); repaint(v); }
}
static void *wakeHost(void *arg) {
   Platform *p = arg;
   while (!atomic_load(&p->stop)) {
      if (atomic_exchange(&p->awake,false)) p->host->request_callback(p->host);
      struct timespec pause = {0,16666667};
      nanosleep(&pause,NULL);
   }
   return NULL;
}
static void platformResize(View *v) {
   Platform *p = v->platform;
   if (!p->child) return;
   XResizeWindow(p->display,p->child,v->width,v->height);
   cairo_xlib_surface_set_size(p->target,(int)v->width,(int)v->height);
   if (p->buffer) cairo_surface_destroy(p->buffer);
   p->buffer = cairo_image_surface_create(CAIRO_FORMAT_RGB24,(int)v->width,(int)v->height);
   XFlush(p->display);
}
static void platformVisible(View *v, bool show) {
   Platform *p = v->platform;
   if (!p->child) return;
   unsigned long info[2] = {0,show ? 1u : 0u};
   XChangeProperty(p->display,p->child,p->info,p->info,32,PropModeReplace,(unsigned char *)info,2);
   if (show) XMapWindow(p->display,p->child);
   else XUnmapWindow(p->display,p->child);
   if (p->started) atomic_store(&p->awake,show);
   repaint(v);
   XFlush(p->display);
}
static void platformClose(View *v) {
   Platform *p = v->platform;
   if (!p) return;
   v->platform = NULL;
   if (p->timer != CLAP_INVALID_ID) p->timers->unregister_timer(p->host,p->timer);
   if (p->started) { atomic_store(&p->stop,true); pthread_join(p->worker,NULL); }
   if (p->buffer) cairo_surface_destroy(p->buffer);
   if (p->target) cairo_surface_destroy(p->target);
   /* Closing this connection also destroys its child, even if the
    * host destroyed the parent before calling removed(). */
   if (p->display) XCloseDisplay(p->display);
   free(p);
}
bool mt_gui_set_parent(void *gui, void *parent) {
   View *v = gui;
   if (!parent || v->platform) return false;
   Platform *p = v->platform = calloc(1,sizeof *p);
   if (!p) return false;
   p->timer = CLAP_INVALID_ID;
   p->host = mt_ui_host(v->p);
   p->parent = (Window)(uintptr_t)parent;
   p->display = XOpenDisplay(NULL);
   XWindowAttributes attr;
   if (!p->display || !XGetWindowAttributes(p->display,p->parent,&attr)) goto fail;
   p->child = XCreateSimpleWindow(p->display,p->parent,0,0,v->width,v->height,0,BG,BG);
   if (!p->child) goto fail;
   p->info = XInternAtom(p->display,"_XEMBED_INFO",False);
   p->embed = XInternAtom(p->display,"_XEMBED",False);
   XStoreName(p->display,p->child,MT_NAME);
   XSelectInput(p->display,p->child,ExposureMask | StructureNotifyMask | ButtonPressMask | ButtonReleaseMask |
                PointerMotionMask | LeaveWindowMask | KeyPressMask | KeyReleaseMask | FocusChangeMask);
   Bool supported;
   XkbSetDetectableAutoRepeat(p->display,True,&supported);
   p->target = cairo_xlib_surface_create(p->display,p->child,attr.visual,v->width,v->height);
   if (cairo_surface_status(p->target) != CAIRO_STATUS_SUCCESS) goto fail;
   platformResize(v);
   if (cairo_surface_status(p->buffer) != CAIRO_STATUS_SUCCESS) goto fail;
   p->timers = p->host->get_extension ? p->host->get_extension(p->host,CLAP_EXT_TIMER_SUPPORT) : NULL;
   clap_id id = CLAP_INVALID_ID;
   if (p->timers && p->timers->register_timer && p->timers->unregister_timer &&
       p->timers->register_timer(p->host,16,&id) && id != CLAP_INVALID_ID) p->timer = id;
   else {
      if (!p->host->request_callback || pthread_create(&p->worker,NULL,wakeHost,p)) goto fail;
      p->started = true;
   }
   platformVisible(v,v->visible);
   return true;
fail:
   platformClose(v);
   return false;
}
