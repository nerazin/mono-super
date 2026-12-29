/* GDI+ on a double-buffered Win32 child. The class and timer belong
 * to this view and are released before the module unloads.
 * SPDX-License-Identifier: GPL-3.0-only */
#include <objidl.h>
#include "win_surface.h"
#define Rect GdiRect
#define Point GdiPoint
#include <gdiplus/gdiplus.h>
#undef Point
#undef Rect
struct Platform {
   HWND window;
   HINSTANCE module;
   WCHAR className[96];
   ATOM atom;
   ULONG_PTR gdip;
   GpGraphics *graphics;
   GpFontFamily *family;
   GpFont *fonts[2][65];
   GpStringFormat *format[3];
   bool tracking;
   WCHAR surrogate;
   UINT dpi;
   PixelBuffer buffer;
   Presenter presenter;
   double checkMonitor, retry;
};
static double seconds(void) {
   LARGE_INTEGER ticks, hz;
   QueryPerformanceCounter(&ticks);
   QueryPerformanceFrequency(&hz);
   return (double)ticks.QuadPart / hz.QuadPart;
}
static ARGB argb(Canvas *c, Ink ink) {
   return ((ARGB)lround(255*fmin(1,fmax(0,c->alpha*ink.a))) << 24) | ink.rgb;
}
static GpPen *makePen(Canvas *c, bool dash) {
   GpPen *pen = NULL;
   if (GdipCreatePen1(argb(c,c->ink),(REAL)c->width,UnitPixel,&pen) != Ok) return NULL;
   GdipSetPenLineJoin(pen,LineJoinRound);
   GdipSetPenLineCap197819(pen,LineCapRound,LineCapRound,DashCapRound);
   if (dash) GdipSetPenDashStyle(pen,DashStyleDash);
   return pen;
}
static GpBrush *makeBrush(Canvas *c, Ink ink) {
   GpSolidFill *brush = NULL;
   if (GdipCreateSolidFill(argb(c,ink),&brush) != Ok) return NULL;
   return (GpBrush *)brush;
}
static void renderPath(Canvas *c, bool fill) {
   Platform *p = c->native;
   GpBrush *brush = fill ? makeBrush(c,c->ink) : NULL;
   GpPen *pen = fill ? NULL : makePen(c,false);
   GpPointF points[sizeof c->path / sizeof *c->path];
   for (int i = 0; i < c->n;) {
      int n = 0;
      do {
         points[n++] = (GpPointF){(REAL)c->path[i].p.x,(REAL)c->path[i].p.y};
         ++i;
      } while (i < c->n && !c->path[i].start);
      if (brush && n >= 3) GdipFillPolygon(p->graphics,brush,points,n,FillModeWinding);
      if (pen && n >= 2) GdipDrawLines(p->graphics,pen,points,n);
   }
   if (brush) GdipDeleteBrush(brush);
   if (pen) GdipDeletePen(pen);
}
static void paintRect(Canvas *c, Rect r) {
   Platform *p = c->native;
   GpBrush *brush = makeBrush(c,c->ink);
   if (!brush) return;
   GdipFillRectangle(p->graphics,brush,minX(r),minY(r),r.size.width,r.size.height);
   GdipDeleteBrush(brush);
}
static void renderOval(Canvas *c, Rect r, bool fill, bool dash) {
   Platform *p = c->native;
   if (fill) {
      GpBrush *brush = makeBrush(c,c->ink);
      if (!brush) return;
      GdipFillEllipse(p->graphics,brush,minX(r),minY(r),r.size.width,r.size.height);
      GdipDeleteBrush(brush);
   } else {
      GpPen *pen = makePen(c,dash);
      if (!pen) return;
      GdipDrawEllipse(p->graphics,pen,minX(r),minY(r),r.size.width,r.size.height);
      GdipDeletePen(pen);
   }
}
static void drawText(Canvas *c, const char *s, Rect r, double size, Weight w, Ink ink, Align align) {
   if (!s || !*s || r.size.width <= 0 || r.size.height <= 0) return;
   Platform *p = c->native;
   WCHAR text[PATH_CAP];
   int count = MultiByteToWideChar(CP_UTF8,0,s,-1,text,PATH_CAP);
   if (!count) return;
   bool bold = w >= SEMI;
   int index = (int)lround(fmin(32,size)*2);
   GpFont **font = &p->fonts[bold][index];
   if (!*font && GdipCreateFont(p->family,(REAL)(index*0.53),bold ? FontStyleBold : FontStyleRegular,
                                 UnitPixel,font) != Ok) return;
   GpBrush *brush = makeBrush(c,ink);
   if (!brush) return;
   RectF box = {(REAL)minX(r),(REAL)minY(r)-2,(REAL)r.size.width,(REAL)r.size.height+4};
   GdipDrawString(p->graphics,text,count-1,*font,&box,p->format[align],brush);
   GdipDeleteBrush(brush);
}
static bool paintBuffer(View *v, PixelExtent size) {
   Platform *p = v->platform;
   if (!prepareBuffer(&p->buffer,size) || GdipCreateFromHDC(p->buffer.dc,&p->graphics) != Ok) return false;
   GdipSetPageUnit(p->graphics,UnitPixel);
   GdipSetSmoothingMode(p->graphics,SmoothingModeAntiAlias);
   GdipSetTextRenderingHint(p->graphics,TextRenderingHintAntiAliasGridFit);
   GdipSetPixelOffsetMode(p->graphics,PixelOffsetModeHalf);
   GdipScaleWorldTransform(p->graphics,(REAL)size.w/MT_GUI_W,(REAL)size.h/MT_GUI_H,MatrixOrderPrepend);
   Canvas c = {.native = p};
   drawEditor(v,&c);
   GdipDeleteGraphics(p->graphics);
   p->graphics = NULL;
   return true;
}
static void repaint(View *v, HDC dest, bool print) {
   Platform *p = v->platform;
   PixelExtent client = {v->width,v->height};
   if (!print) {
      PixelExtent size = measureDisplay(p->window,client);
      if (samePixels(client,size)) {
         if (p->presenter.device) closePresenter(&p->presenter);
         p->retry = 0;
      } else if (seconds() >= p->retry) {
         bool ready = p->presenter.device ||
                      openPresenter(&p->presenter,p->window,D3D_DRIVER_TYPE_HARDWARE) ||
                      openPresenter(&p->presenter,p->window,D3D_DRIVER_TYPE_WARP);
         if (ready && paintBuffer(v,size) && uploadPixels(&p->presenter,client,&p->buffer)) return;
         closePresenter(&p->presenter);
         p->retry = seconds() + 5;
      }
   }
   if (paintBuffer(v,client)) BitBlt(dest,0,0,client.w,client.h,p->buffer.dc,0,0,SRCCOPY);
}
static void checkMonitor(View *v) {
   Platform *p = v->platform;
   double now = seconds();
   if (now < p->checkMonitor) return;
   p->checkMonitor = now + 0.25;
   UINT dpi = GetDpiForWindow(p->window);
   if (dpi && dpi != p->dpi) {
      p->dpi = dpi;
      mt_ui_monitor_scale(v->p,dpi/96.0);
   }
   /* A DPI-unaware child can move between monitors and remain at 96. */
   PixelExtent size = measureDisplay(p->window,(PixelExtent){v->width,v->height});
   if (!samePixels(size,p->buffer.pixels) && now >= p->retry) v->dirty = true;
}
static unsigned modifiers(void) {
   return (GetKeyState(VK_CONTROL) < 0 ? KEY_CTRL : 0) | (GetKeyState(VK_SHIFT) < 0 ? KEY_SHIFT : 0) |
          (GetKeyState(VK_MENU) < 0 ? KEY_ALT : 0) | ((GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0) ? KEY_SUPER : 0);
}
static int keyCode(WPARAM vk, LPARAM data) {
   switch (vk) {
   case VK_LEFT: return UI_LEFT;
   case VK_RIGHT: return UI_RIGHT;
   case VK_UP: return UI_UP;
   case VK_DOWN: return UI_DOWN;
   case VK_END: return UI_END;
   case VK_HOME: return UI_HOME;
   case VK_DELETE: return UI_DELETE;
   case VK_NEXT: return UI_NEXT;
   case VK_PRIOR: return UI_PREV;
   case VK_OEM_2: return '/';
   }
   unsigned sc = (data >> 16) & 255;
   if (sc >= 2 && sc <= 9) return '1' + sc-2;
   if (sc >= 16 && sc <= 23) return "QWERTYUI"[sc-16];
   if (sc >= 30 && sc <= 32) return "ASD"[sc-30];
   return vk < 128 ? (int)vk : 0;
}
static void winChar(View *v, WCHAR ch) {
   Platform *p = v->platform;
   if (ch >= 0xd800 && ch <= 0xdbff) { p->surrogate = ch; return; }
   WCHAR text[2] = {p->surrogate,ch};
   char utf[8];
   int n = WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,p->surrogate ? text : text+1,
                                p->surrogate ? 2 : 1,utf,sizeof utf-1,NULL,NULL);
   p->surrogate = 0;
   if (n > 0) { utf[n] = 0; typeText(v,utf); }
}
static LRESULT CALLBACK editorProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
   View *v = (View *)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
   if (msg == WM_NCCREATE) {
      v = ((CREATESTRUCTW *)l)->lpCreateParams;
      SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)v);
      v->platform->window = hwnd;
   }
   if (!v || !v->platform) return DefWindowProcW(hwnd,msg,w,l);
   Platform *p = v->platform;
   switch (msg) {
   case WM_NCDESTROY:
      SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);
      p->window = NULL;
      return DefWindowProcW(hwnd,msg,w,l);
   case WM_ERASEBKGND: return 1;
   case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(hwnd,&ps);
      if (v->visible) repaint(v,dc,false);
      EndPaint(hwnd,&ps);
      return 0;
   }
   case WM_PRINTCLIENT: if (v->visible && w) repaint(v,(HDC)w,true); return 0;
   case WM_DPICHANGED: case WM_DPICHANGED_AFTERPARENT: case WM_DISPLAYCHANGE:
      p->checkMonitor = p->retry = 0;
      v->dirty = true;
      break;
   case WM_TIMER:
      if (!v->visible || w != 1) return 0;
      checkMonitor(v);
      ui_tick(v);
      break;
   case WM_SETFOCUS: case WM_KILLFOCUS: focusChanged(v,msg == WM_SETFOCUS); break;
   case WM_GETDLGCODE: return DLGC_WANTALLKEYS | DLGC_WANTARROWS | DLGC_WANTCHARS;
   case WM_KEYDOWN: case WM_KEYUP: {
      UiEvent e = {.keyCode = keyCode(w,l),.modifierFlags = modifiers(),.isARepeat = (l & (1u<<30)) != 0};
      if (!handleKey(v,e,msg == WM_KEYDOWN) && !v->field && !v->panel.edit) return DefWindowProcW(hwnd,msg,w,l);
      break;
   }
   case WM_CHAR: winChar(v,(WCHAR)w); break;
   case WM_MOUSELEAVE:
      p->tracking = false;
      pointer(v,POINTER_LEAVE,0,(UiEvent){.pos = {-1,-1}});
      break;
   case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_LBUTTONUP:
   case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: case WM_RBUTTONUP: case WM_MOUSEWHEEL: {
      POINT pt = {GET_X_LPARAM(l),GET_Y_LPARAM(l)};
      if (msg == WM_MOUSEWHEEL) ScreenToClient(hwnd,&pt);
      UiEvent e = {.pos = toDesign(v,pt.x,pt.y), .modifierFlags = modifiers(),
                   .clickCount = msg == WM_LBUTTONDBLCLK || msg == WM_RBUTTONDBLCLK ? 2 : 1};
      if (msg == WM_MOUSEMOVE) {
         if (!p->tracking) {
            TRACKMOUSEEVENT track = {sizeof track,TME_LEAVE,hwnd,0};
            p->tracking = TrackMouseEvent(&track);
         }
         pointer(v,POINTER_MOVE,w & MK_LBUTTON ? 1 : w & MK_RBUTTON ? 3 : 0,e);
      } else if (msg == WM_MOUSEWHEEL) {
         e.scrollingDeltaY = (double)GET_WHEEL_DELTA_WPARAM(w)/WHEEL_DELTA;
         pointer(v,POINTER_WHEEL,0,e);
      } else if (msg == WM_LBUTTONUP || msg == WM_RBUTTONUP) {
         pointer(v,POINTER_UP,msg == WM_LBUTTONUP ? 1 : 3,e);
         if (GetCapture() == hwnd) ReleaseCapture();
      } else {
         SetFocus(hwnd);
         SetCapture(hwnd);
         pointer(v,POINTER_DOWN,msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK ? 1 : 3,e);
      }
      break;
   }
   default: return DefWindowProcW(hwnd,msg,w,l);
   }
   if (v->dirty && v->visible) InvalidateRect(hwnd,NULL,FALSE);
   return 0;
}
static void platformResize(View *v) {
   HWND h = v->platform->window;
   if (!h) return;
   DPI_AWARENESS_CONTEXT previous = enterWindowDpi(h);
   SetWindowPos(h,NULL,0,0,(int)v->width,(int)v->height,SWP_NOACTIVATE | SWP_NOZORDER);
   InvalidateRect(h,NULL,FALSE);
   leaveWindowDpi(previous);
}
static void platformVisible(View *v, bool show) {
   HWND h = v->platform->window;
   if (!h) return;
   ShowWindow(h,show ? SW_SHOWNOACTIVATE : SW_HIDE);
   if (show) InvalidateRect(h,NULL,FALSE);
}
static void platformClose(View *v) {
   Platform *p = v->platform;
   if (!p) return;
   closePresenter(&p->presenter);
   discardBuffer(&p->buffer);
   if (p->window) {
      KillTimer(p->window,1);
      SetWindowLongPtrW(p->window,GWLP_USERDATA,0);
      DestroyWindow(p->window);
   }
   if (p->atom) UnregisterClassW(p->className,p->module);
   for (int b = 0; b < 2; ++b) for (int i = 0; i <= 64; ++i)
      if (p->fonts[b][i]) GdipDeleteFont(p->fonts[b][i]);
   for (int i = 0; i < 3; ++i) if (p->format[i]) GdipDeleteStringFormat(p->format[i]);
   if (p->family) GdipDeleteFontFamily(p->family);
   if (p->gdip) GdiplusShutdown(p->gdip);
   free(p);
   v->platform = NULL;
}
bool mt_gui_set_parent(void *gui, void *parent) {
   View *v = gui;
   if (!parent || v->platform || !IsWindow((HWND)parent)) return false;
   Platform *p = v->platform = calloc(1,sizeof *p);
   if (!p) return false;
   static const WCHAR title[] = L"Mono Super";
   GdiplusStartupInput input = {.GdiplusVersion = 1};
   if (GdiplusStartup(&p->gdip,&input,NULL) != Ok) goto fail;
   if (GdipCreateFontFamilyFromName(L"Consolas",NULL,&p->family) != Ok &&
       GdipGetGenericFontFamilyMonospace(&p->family) != Ok) goto fail;
   /* GenericTypographic returns a shared format. Each alignment needs
    * an independently owned object, including across plug-in instances. */
   const INT flags = StringFormatFlagsNoWrap | StringFormatFlagsNoFitBlackBox;
   for (int i = 0; i < 3; ++i) {
      const StringAlignment align = i == CENTER ? StringAlignmentCenter : i == RIGHT ? StringAlignmentFar : StringAlignmentNear;
      if (GdipCreateStringFormat(flags,LANG_NEUTRAL,&p->format[i]) != Ok ||
          GdipSetStringFormatTrimming(p->format[i],StringTrimmingNone) != Ok ||
          GdipSetStringFormatAlign(p->format[i],align) != Ok ||
          GdipSetStringFormatLineAlign(p->format[i],StringAlignmentCenter) != Ok) goto fail;
   }
   if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           title,&p->module)) goto fail;
   swprintf(p->className,96,L"MonoSuper_%p_%p",(void *)p->module,(void *)p);
   WNDCLASSEXW wc = {.cbSize = sizeof wc, .style = CS_DBLCLKS, .lpfnWndProc = editorProc,
                     .hInstance = p->module, .hCursor = LoadCursorW(NULL,IDC_ARROW), .lpszClassName = p->className};
   p->atom = RegisterClassExW(&wc);
   if (!p->atom) goto fail;
   DPI_AWARENESS_CONTEXT previous = enterWindowDpi((HWND)parent);
   HWND child = CreateWindowExW(0,p->className,title,WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                                 0,0,v->width,v->height,parent,NULL,p->module,v);
   leaveWindowDpi(previous);
   if (!child) goto fail;
   if (!SetTimer(p->window,1,16,NULL)) goto fail;
   if (v->visible) platformVisible(v,true);
   return true;
fail:
   platformClose(v);
   return false;
}
