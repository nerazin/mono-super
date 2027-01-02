/* No synthetic desktop input. Send events directly to our embedded child.
 * SPDX-License-Identifier: GPL-3.0-only */
#include "window.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
int editor_test(int argc, char **argv);
int main(int argc, char **argv) { return editor_test(argc,argv); }

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static HWND parent;
static DPI_AWARENESS_CONTEXT caller;
void *parent_open(void) {
   /* Some DAWs ask for a per-monitor child from a 96-DPI thread. */
   caller = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_UNAWARE);
   DPI_AWARENESS_CONTEXT prior = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
   parent = CreateWindowExW(0,L"STATIC",L"",WS_POPUP,-6000,-6000,1368,552,NULL,NULL,NULL,NULL);
   if (parent) ShowWindow(parent,SW_SHOWNOACTIVATE);
   if (!caller || !prior || !SetThreadDpiAwarenessContext(prior)) abort();
   return parent;
}
void parent_close(void) {
   DestroyWindow(parent);
   parent = NULL;
   if (!SetThreadDpiAwarenessContext(caller)) abort();
}
static HWND child(void) { return GetWindow(parent,GW_CHILD); }
void *child_window(void) { return child(); }
void child_double_click(int x, int y) {
   HWND h = child();
   RECT r;
   if (!h || !GetClientRect(h,&r)) abort();
   LPARAM pt = MAKELPARAM(x*r.right/1368,y*r.bottom/552);
   SendMessageW(h,WM_LBUTTONDBLCLK,MK_LBUTTON,pt);
   SendMessageW(h,WM_LBUTTONUP,0,pt);
}
void child_wheel(int x, int y, int delta, bool fine) {
   HWND h = child();
   RECT r;
   if (!h || !GetClientRect(h,&r)) abort();
   POINT pt = {x*r.right/1368,y*r.bottom/552};
   if (!ClientToScreen(h,&pt)) abort();
   SendMessageW(h,WM_MOUSEWHEEL,MAKEWPARAM(fine ? MK_SHIFT : 0,delta),MAKELPARAM(pt.x,pt.y));
}
void parent_size(int w, int h) {
   DPI_AWARENESS_CONTEXT prev = SetThreadDpiAwarenessContext(GetWindowDpiAwarenessContext(parent));
   if (!SetWindowPos(parent,NULL,0,0,w,h,SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE)) abort();
   SetThreadDpiAwarenessContext(prev);
}
bool child_size(int w, int h) {
   HWND hwin = child();
   RECT r;
   return hwin && AreDpiAwarenessContextsEqual(GetWindowDpiAwarenessContext(hwin),GetWindowDpiAwarenessContext(parent))
          && AreDpiAwarenessContextsEqual(GetThreadDpiAwarenessContext(),DPI_AWARENESS_CONTEXT_UNAWARE)
          && GetClientRect(hwin,&r) && r.right == w && r.bottom == h;
}
int child_count(void) {
   int n = 0;
   for (HWND h = child(); h; h = GetWindow(h,GW_HWNDNEXT)) ++n;
   return n;
}
void parent_idle(void) {
   for (int i = 0; i < 4; ++i) {
      Sleep(10);
      MSG msg;
      for (int j = 0; j < 80 && PeekMessageW(&msg,NULL,0,0,PM_REMOVE); ++j) {
         TranslateMessage(&msg);
         DispatchMessageW(&msg);
      }
   }
}
void parent_input(int type, int x, int y) {
   HWND h = child();
   if (!h) abort();
   if (type == KEY_DOWN || type == KEY_UP) {
      SendMessageW(h,type == KEY_DOWN ? WM_KEYDOWN : WM_KEYUP,x,1);
      return;
   }
   static const UINT msg[] = {WM_LBUTTONDOWN,WM_MOUSEMOVE,WM_LBUTTONUP,WM_RBUTTONDOWN,WM_RBUTTONUP};
   RECT r;
   GetClientRect(h,&r);
   SendMessageW(h,msg[type],type == DRAG || type == DOWN ? MK_LBUTTON : type == RIGHT_DOWN ? MK_RBUTTON : 0,
                MAKELPARAM(x*r.right/1368,y*r.bottom/552));
}
void parent_capture(const char *file) {
   HWND h = child();
   RECT r;
   if (!h || !GetClientRect(h,&r) || r.right < 684 || r.bottom < 276) abort();
   HDC dc = GetDC(h), mem = CreateCompatibleDC(dc);
   BITMAPINFO dib = {0};
   dib.bmiHeader = (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),r.right,r.bottom,1,32,BI_RGB};
   uint32_t *pixels = NULL;
   HBITMAP image = CreateDIBSection(dc,&dib,DIB_RGB_COLORS,(void **)&pixels,NULL,0);
   if (!image || !pixels) abort();
   HGDIOBJ last = SelectObject(mem,image);
   SendMessageW(h,WM_PRINTCLIENT,(WPARAM)mem,PRF_CLIENT);
   GdiFlush();
   int n = 0;
   for (int i = 0; i < r.right*r.bottom; ++i) n += (pixels[i]&0xffffff) != (pixels[0]&0xffffff);
   if (n < 40000) abort();
   /* The left-aligned version and centered first pad should both have
    * visible ink. A shared GDI+ string format once shifted both right. */
   if (file && strstr(file,"-panel") && r.right == 1368 && r.bottom == 552) {
      int label = 0, pad = 0;
      for (int y = 1; y < 14; ++y)
         for (int x = 15; x < 90; ++x)
            label += (pixels[(551-y)*1368+x] & 255) > 50;
      for (int y = 365; y < 382; ++y)
         for (int x = 38; x <= 48; ++x)
            pad += (pixels[(551-y)*1368+x] & 255) > 70;
      if (label < 10 || pad < 3) {
         fprintf(stderr,"misaligned text: version %d, pad %d\n",label,pad);
         abort();
      }
   }
   if (file) {
      char name[4096];
      snprintf(name,sizeof name,"%s.bmp",file);
      FILE *out = fopen(name,"wb");
      if (!out) abort();
      DWORD offset = sizeof(BITMAPFILEHEADER)+sizeof(BITMAPINFOHEADER);
      BITMAPFILEHEADER header = {0x4d42,offset+(DWORD)(4*r.right*r.bottom),0,0,offset};
      fwrite(&header,sizeof header,1,out);
      fwrite(&dib.bmiHeader,sizeof dib.bmiHeader,1,out);
      fwrite(pixels,4,(size_t)r.right*r.bottom,out);
      if (ferror(out) || fclose(out)) abort();
   }
   SelectObject(mem,last);
   DeleteObject(image);
   DeleteDC(mem);
   ReleaseDC(h,dc);
}
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <cairo/cairo.h>
static Display *display;
static Window parent, current;
static Time stamp;
static void close_display(void) { XCloseDisplay(display); }
void *parent_open(void) {
   /* Like a DAW, keep the host's display connection for its lifetime.
    * Xvfb can otherwise reset between the two native editor windows. */
   if (!display) {
      display = XOpenDisplay(NULL);
      if (!display) return NULL;
      atexit(close_display);
   }
   parent = XCreateSimpleWindow(display,DefaultRootWindow(display),0,0,1368,552,0,0,0);
   XMapWindow(display,parent);
   XSync(display,False);
   return (void *)(uintptr_t)parent;
}
void parent_close(void) { XDestroyWindow(display,parent); XSync(display,False); parent = current = 0; }
void parent_size(int w, int h) { XResizeWindow(display,parent,w,h); XSync(display,False); }
bool child_size(int w, int h) {
   XWindowAttributes attr;
   return child_count() == 1 && XGetWindowAttributes(display,current,&attr) && attr.width == w && attr.height == h;
}
int child_count(void) {
   unsigned n = 0;
   Window root, par, *list = NULL;
   if (!XQueryTree(display,parent,&root,&par,&list,&n)) abort();
   current = n ? list[0] : 0;
   if (list) XFree(list);
   return (int)n;
}
void parent_idle(void) { XSync(display,False); }
/* A WM can give the host focus while the pointer lies over the child.
 * The child's first click then produces this pair on the same window. */
void pointer_focus_transition(void) {
   XEvent e = {0};
   e.xfocus = (XFocusChangeEvent){.type=FocusOut,.window=current,.mode=NotifyNormal,.detail=NotifyPointer};
   if (!XSendEvent(display,current,False,FocusChangeMask,&e)) abort();
   e.xfocus.type = FocusIn;
   e.xfocus.detail = NotifyAncestor;
   if (!XSendEvent(display,current,False,FocusChangeMask,&e)) abort();
   XSync(display,False);
}
void parent_input(int type, int x, int y) {
   XWindowAttributes attr;
   if (child_count() != 1 || !XGetWindowAttributes(display,current,&attr)) abort();
   XEvent e = {0};
   x = type >= KEY_DOWN ? x : x*attr.width/1368;
   y = y*attr.height/552;
   long mask;
   if (type == KEY_DOWN || type == KEY_UP) {
      if (x == 27) x = 0xff1b;  /* Escape */
      if (x == 13) x = 0xff0d;  /* Return */
      mask = type == KEY_DOWN ? KeyPressMask : KeyReleaseMask;
      e.xkey = (XKeyEvent){.type = type == KEY_DOWN ? KeyPress : KeyRelease, .display = display, .window = current,
         .keycode = XKeysymToKeycode(display,x), .same_screen = True};
   } else if (type == DRAG) {
      mask = PointerMotionMask;
      e.xmotion = (XMotionEvent){.type = MotionNotify, .display = display, .window = current, .x = x, .y = y,
                                 .state = Button1Mask, .same_screen = True};
   } else {
      bool down = type == DOWN || type == RIGHT_DOWN;
      mask = down ? ButtonPressMask : ButtonReleaseMask;
      e.xbutton = (XButtonEvent){.type = down ? ButtonPress : ButtonRelease, .display = display, .window = current,
         .button = type >= RIGHT_DOWN ? 3 : 1, .x = x, .y = y, .time = (stamp += 500), .same_screen = True};
   }
   if (!XSendEvent(display,current,False,mask,&e)) abort();
   XSync(display,False);
}
void parent_capture(const char *file) {
   XWindowAttributes a;
   if (child_count() != 1 || !XGetWindowAttributes(display,current,&a) || a.width < 684 || a.height < 276) abort();
   int w = a.width, h = a.height;
   if (w > DisplayWidth(display,DefaultScreen(display))) w = DisplayWidth(display,DefaultScreen(display));
   XImage *xs = XGetImage(display,current,0,0,w,h,AllPlanes,ZPixmap);
   if (!xs) abort();
   cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24,w,h);
   unsigned char *data = cairo_image_surface_get_data(s);
   int n = 0;
   for (int y = 0; y < h; ++y) {
      uint32_t *row = (uint32_t *)(data+y*cairo_image_surface_get_stride(s));
      for (int x = 0; x < w; ++x) {
         row[x] = XGetPixel(xs,x,y);
         n += row[x] != XGetPixel(xs,0,0);
      }
   }
   if (n < 40000) abort();
   if (file) {
      char name[4096];
      snprintf(name,sizeof name,"%s.png",file);
      cairo_surface_mark_dirty(s);
      if (cairo_surface_write_to_png(s,name)) abort();
   }
   cairo_surface_destroy(s);
   XDestroyImage(xs);
}
#endif
