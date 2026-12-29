/* Physical rendering for a Windows host using DPI virtualization.
 * SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <d3d11.h>
#include <dxgi1_2.h>

/* A plug-in is a guest in the DAW. Match the parent's context while
 * creating or sizing the child, then restore the caller's context. */
static DPI_AWARENESS_CONTEXT enterWindowDpi(HWND window) {
   DPI_AWARENESS_CONTEXT dpi = GetWindowDpiAwarenessContext(window);
   return dpi ? SetThreadDpiAwarenessContext(dpi) : NULL;
}
static void leaveWindowDpi(DPI_AWARENESS_CONTEXT previous) {
   if (previous) SetThreadDpiAwarenessContext(previous);
}

typedef struct { UINT w, h; } PixelExtent;
static bool samePixels(PixelExtent a, PixelExtent b) { return a.w == b.w && a.h == b.h; }
static PixelExtent displayPixels(PixelExtent client, LONG w, LONG h, UINT dpi) {
   if (!client.w || !client.h || w < 1 || h < 1 || !dpi) return client;
   /* The two rounded corners can each contribute half a pixel of
    * error. Snap the inferred density to the nearest whole monitor DPI. */
   double ratio = client.w >= client.h ? (double)w / client.w : (double)h / client.h;
   double scale = round(dpi * ratio) / dpi;
   if (scale == 1 || scale < 0.5 || scale > 5) return client;
   double x = client.w * scale, y = client.h * scale;
   if (fabs(x-w) > 2 || fabs(y-h) > 2 || x > 16384 || y > 16384 || x*y > 33554432) return client;
   return (PixelExtent){(UINT)lround(x),(UINT)lround(y)};
}
static PixelExtent measureDisplay(HWND window, PixelExtent client) {
   /* This child has no non-client area. Its mouse coordinates and
    * host size stay unchanged even when Windows scales its surface. */
   RECT bounds;
   UINT dpi = GetDpiForWindow(window);
   if (!dpi || !GetWindowRect(window,&bounds)) return client;
   POINT a = {bounds.left,bounds.top}, b = {bounds.right,bounds.bottom};
   if (LogicalToPhysicalPointForPerMonitorDPI(window,&a) && LogicalToPhysicalPointForPerMonitorDPI(window,&b))
      return displayPixels(client,b.x-a.x,b.y-a.y,dpi);
   DPI_AWARENESS_CONTEXT previous = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE);
   if (!previous) return client;
   BOOL ok = GetWindowRect(window,&bounds);
   leaveWindowDpi(previous);
   return ok ? displayPixels(client,bounds.right-bounds.left,bounds.bottom-bounds.top,dpi) : client;
}

typedef struct {
   HDC dc;
   HBITMAP image;
   HGDIOBJ original;
   PixelExtent pixels;
   void *data;
} PixelBuffer;
static void discardBuffer(PixelBuffer *b) {
   if (b->original) SelectObject(b->dc,b->original);
   if (b->image) DeleteObject(b->image);
   if (b->dc) DeleteDC(b->dc);
   *b = (PixelBuffer){0};
}
static bool prepareBuffer(PixelBuffer *b, PixelExtent size) {
   if (b->dc && samePixels(b->pixels,size)) return true;
   discardBuffer(b);
   BITMAPINFO info = {0};
   info.bmiHeader = (BITMAPINFOHEADER){.biSize = sizeof(BITMAPINFOHEADER), .biWidth = (LONG)size.w,
      .biHeight = -(LONG)size.h, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB};
   b->dc = CreateCompatibleDC(NULL);
   if (b->dc) b->image = CreateDIBSection(b->dc,&info,DIB_RGB_COLORS,&b->data,NULL,0);
   if (b->image) b->original = SelectObject(b->dc,b->image);
   if (!b->original || !b->data) { discardBuffer(b); return false; }
   b->pixels = size;
   return true;
}

/* The MinGW dcomp.h declares overloaded C++ methods. These are the C
 * vtable prefixes of IDCompositionDevice, IDCompositionTarget,
 * IDCompositionVisual and IDCompositionSurface from the Windows SDK.
 * Matrix arguments passed by reference are pointers at the COM boundary. */
typedef struct CompositionDevice CompositionDevice;
typedef struct CompositionTarget CompositionTarget;
typedef struct CompositionVisual CompositionVisual;
typedef struct CompositionSurface CompositionSurface;
typedef void (WINAPI *UnusedComMethod)(void);
typedef struct {
   IUnknownVtbl base;
   HRESULT (WINAPI *commit)(CompositionDevice *);
   UnusedComMethod wait, statistics;
   HRESULT (WINAPI *target)(CompositionDevice *,HWND,BOOL,CompositionTarget **);
   HRESULT (WINAPI *visual)(CompositionDevice *,CompositionVisual **);
   HRESULT (WINAPI *surface)(CompositionDevice *,UINT,UINT,DXGI_FORMAT,DXGI_ALPHA_MODE,CompositionSurface **);
} CompositionDeviceMethods;
typedef struct {
   IUnknownVtbl base;
   HRESULT (WINAPI *root)(CompositionTarget *,CompositionVisual *);
} CompositionTargetMethods;
typedef struct {
   IUnknownVtbl base;
   UnusedComMethod offsetX[2], offsetY[2], transformObject;
   HRESULT (WINAPI *matrix)(CompositionVisual *,const float *);
   UnusedComMethod parent, effect;
   HRESULT (WINAPI *interpolation)(CompositionVisual *,int);
   UnusedComMethod border, clip[2];
   HRESULT (WINAPI *content)(CompositionVisual *,IUnknown *);
} CompositionVisualMethods;
typedef struct {
   IUnknownVtbl base;
   HRESULT (WINAPI *begin)(CompositionSurface *,const RECT *,REFIID,void **,POINT *);
   HRESULT (WINAPI *end)(CompositionSurface *);
} CompositionSurfaceMethods;
struct CompositionDevice { const CompositionDeviceMethods *ops; };
struct CompositionTarget { const CompositionTargetMethods *ops; };
struct CompositionVisual { const CompositionVisualMethods *ops; };
struct CompositionSurface { const CompositionSurfaceMethods *ops; };
WINOLEAPI DCompositionCreateDevice(IDXGIDevice *,REFIID,void **);

typedef struct {
   ID3D11Device *gpu;
   ID3D11DeviceContext *context;
   CompositionDevice *device;
   CompositionTarget *target;
   CompositionVisual *visual;
   CompositionSurface *surface;
   PixelExtent pixels;
} Presenter;

static void releaseObject(void *object) {
   IUnknown *u = (IUnknown *)object;
   if (u) u->lpVtbl->Release(u);
}
static void closePresenter(Presenter *p) {
   if (p->target) {
      p->target->ops->root(p->target,NULL);
      p->device->ops->commit(p->device);
   }
   releaseObject(p->surface);
   releaseObject(p->visual);
   releaseObject(p->target);
   releaseObject(p->device);
   releaseObject(p->context);
   releaseObject(p->gpu);
   *p = (Presenter){0};
}
static bool openPresenter(Presenter *p, HWND window, D3D_DRIVER_TYPE driver) {
   static const IID device_id = {0xc37ea93a,0xe7aa,0x450d,{0xb1,0x6f,0x97,0x46,0xcb,0x04,0x07,0xf3}};
   IDXGIDevice *dxgi = NULL;
   HRESULT hr = D3D11CreateDevice(NULL,driver,NULL,D3D11_CREATE_DEVICE_BGRA_SUPPORT,NULL,0,
                                  D3D11_SDK_VERSION,&p->gpu,NULL,&p->context);
   if (SUCCEEDED(hr)) hr = p->gpu->lpVtbl->QueryInterface(p->gpu,&IID_IDXGIDevice,(void **)&dxgi);
   if (SUCCEEDED(hr)) hr = DCompositionCreateDevice(dxgi,&device_id,(void **)&p->device);
   releaseObject(dxgi);
   if (SUCCEEDED(hr)) hr = p->device->ops->target(p->device,window,TRUE,&p->target);
   if (SUCCEEDED(hr)) hr = p->device->ops->visual(p->device,&p->visual);
   if (SUCCEEDED(hr)) hr = p->visual->ops->interpolation(p->visual,0); /* nearest neighbor */
   if (SUCCEEDED(hr)) hr = p->target->ops->root(p->target,p->visual);
   if (FAILED(hr)) closePresenter(p);
   return SUCCEEDED(hr);
}

/* Rasterize once at the final display resolution. The inverse transform
 * fits those pixels in the logical client without stretching a 96-DPI
 * bitmap. BeginDraw may give us a subrectangle of a larger allocation. */
static bool uploadPixels(Presenter *p, PixelExtent client, const PixelBuffer *b) {
   const PixelExtent size = b->pixels;
   if (!p->surface || !samePixels(size,p->pixels)) {
      releaseObject(p->surface);
      p->surface = NULL;
      if (FAILED(p->device->ops->surface(p->device,size.w,size.h,DXGI_FORMAT_B8G8R8A8_UNORM,
                                         DXGI_ALPHA_MODE_IGNORE,&p->surface))) return false;
      if (FAILED(p->visual->ops->content(p->visual,(IUnknown *)p->surface))) return false;
      p->pixels = size;
   }
   const float matrix[] = {(float)client.w / size.w,0,0,(float)client.h / size.h,0,0};
   if (FAILED(p->visual->ops->matrix(p->visual,matrix))) return false;
   IDXGISurface *drawing = NULL;
   ID3D11Texture2D *texture = NULL;
   POINT at = {0};
   if (FAILED(p->surface->ops->begin(p->surface,NULL,&IID_IDXGISurface,(void **)&drawing,&at))) return false;
   HRESULT hr = drawing->lpVtbl->QueryInterface(drawing,&IID_ID3D11Texture2D,(void **)&texture);
   if (SUCCEEDED(hr)) {
      D3D11_TEXTURE2D_DESC desc;
      texture->lpVtbl->GetDesc(texture,&desc);
      D3D11_BOX area = {(UINT)at.x,(UINT)at.y,0,(UINT)at.x+size.w,(UINT)at.y+size.h,1};
      if (at.x < 0 || at.y < 0 || area.right > desc.Width || area.bottom > desc.Height) hr = E_INVALIDARG;
      else {
         GdiFlush();
         p->context->lpVtbl->UpdateSubresource(p->context,(ID3D11Resource *)texture,0,&area,b->data,4*size.w,0);
#ifdef MT_CHECK_DISPLAY
         inspectUpload(p->gpu,p->context,texture,&area,matrix);
#endif
      }
   }
   releaseObject(texture);
   releaseObject(drawing);
   HRESULT end = p->surface->ops->end(p->surface);
   return SUCCEEDED(hr) && SUCCEEDED(end) && SUCCEEDED(p->device->ops->commit(p->device));
}
