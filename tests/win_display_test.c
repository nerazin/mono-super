/* Test the physical image in Windows' composition surface on a real
 * 96-DPI child. Only the monitor transform and the choice of software
 * Direct3D are controlled by this test. No test hooks in the plug-ins.
 * SPDX-License-Identifier: GPL-3.0-only */
#include "settings.h"
#include <math.h>
#include <stdint.h>
#include <d3d11.h>
#define CHECK(expr, ...) do { if (!(expr)) { fprintf(stderr,"display, line %d: ",__LINE__); \
   fprintf(stderr,__VA_ARGS__); fputc('\n',stderr); exit(1); } } while (0)
enum { W = 1710, H = 690 };
static uint32_t upload[H][W], reference[H][W];
static int transfers;
static double virtualScale = 1;
static BOOL simulateDesktop(HWND window, POINT *pt) {
   CHECK(GetDpiForWindow(window) == 96,"expected a virtualized child");
   pt->x = (LONG)lround(pt->x * virtualScale);
   pt->y = (LONG)lround(pt->y * virtualScale);
   return TRUE;
}
static void inspectUpload(ID3D11Device *gpu, ID3D11DeviceContext *ctx, ID3D11Texture2D *texture,
                          const D3D11_BOX *area, const float *matrix) {
   CHECK(area->right - area->left == W && area->bottom - area->top == H,"texture area");
   CHECK(fabs(matrix[0] - 0.8) < 1e-6 && fabs(matrix[3] - 0.8) < 1e-6 &&
         !matrix[1] && !matrix[2] && !matrix[4] && !matrix[5],"inverse display transform");
   D3D11_TEXTURE2D_DESC desc = {.Width = W, .Height = H, .MipLevels = 1, .ArraySize = 1,
      .Format = DXGI_FORMAT_B8G8R8A8_UNORM, .SampleDesc = {1,0}, .Usage = D3D11_USAGE_STAGING,
      .CPUAccessFlags = D3D11_CPU_ACCESS_READ};
   ID3D11Texture2D *copy = NULL;
   CHECK(SUCCEEDED(gpu->lpVtbl->CreateTexture2D(gpu,&desc,NULL,&copy)),"staging texture");
   ctx->lpVtbl->CopySubresourceRegion(ctx,(ID3D11Resource *)copy,0,0,0,0,(ID3D11Resource *)texture,0,area);
   D3D11_MAPPED_SUBRESOURCE memory;
   CHECK(SUCCEEDED(ctx->lpVtbl->Map(ctx,(ID3D11Resource *)copy,0,D3D11_MAP_READ,0,&memory)),"map texture");
   for (int y = 0; y < H; ++y)
      memcpy(upload[y],(const char *)memory.pData + y*memory.RowPitch,sizeof upload[y]);
   ctx->lpVtbl->Unmap(ctx,(ID3D11Resource *)copy,0);
   copy->lpVtbl->Release(copy);
   ++transfers;
}
#define MT_CHECK_DISPLAY 1
#define LogicalToPhysicalPointForPerMonitorDPI simulateDesktop
#include "../source/mono_portable.c"
#undef LogicalToPhysicalPointForPerMonitorDPI

static int compare(const char *label) {
   int diff = 0, worst = 0;
   for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
      uint32_t a = reference[y][x], b = upload[y][x];
      if (!((a ^ b) & 0xffffff)) continue;
      ++diff;
      for (int c = 0; c < 24; c += 8) {
         int delta = abs((int)((a >> c)&255) - (int)((b >> c)&255));
         if (delta > worst) worst = delta;
      }
   }
   printf("%s: %d RGB pixels, %d differ, worst channel difference %d\n",label,W*H,diff,worst);
   return diff;
}
static void compareFile(const char *path) {
   FILE *file = fopen(path,"rb");
   BITMAPFILEHEADER head;
   BITMAPINFOHEADER info;
   CHECK(file && fread(&head,sizeof head,1,file) == 1 && fread(&info,sizeof info,1,file) == 1 &&
         head.bfType == 0x4d42 && info.biBitCount == 32 && info.biWidth == W && info.biHeight == H &&
         !fseek(file,head.bfOffBits,SEEK_SET),"read %s",path);
   for (int y = H-1; y >= 0; --y)
      CHECK(fread(reference[y],sizeof reference[y],1,file) == 1,"short bitmap");
   fclose(file);
   CHECK(!compare(path),"extracted module differs");
}
static void idle(const clap_host_t *h) { (void)h; }
static const void *none(const clap_host_t *h, const char *id) { (void)h; (void)id; return NULL; }
static const clap_host_t host = {CLAP_VERSION_INIT,NULL,"Display tests","Independent DSP",MT_REPO,MT_VERSION,none,idle,idle,idle};
int main(int argc, char **argv) {
   CHECK(temporary_settings() && clap_entry.init(""),"initialize");
   const clap_plugin_factory_t *f = clap_entry.get_factory(CLAP_PLUGIN_FACTORY_ID);
   const clap_plugin_t *p = f->create_plugin(f,&host,"works.reconstruction.monosuper");
   CHECK(p && p->init(p),"create instrument");
   DPI_AWARENESS_CONTEXT previous = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_UNAWARE);
   HWND parent = CreateWindowExW(0,L"STATIC",L"",WS_POPUP,-6000,-6000,W,H,NULL,NULL,NULL,NULL);
   CHECK(previous && parent,"create parent");
   ShowWindow(parent,SW_SHOWNOACTIVATE);
   const clap_plugin_gui_t *g = p->get_extension(p,CLAP_EXT_GUI);
   clap_window_t window = {.api = CLAP_WINDOW_API_WIN32, .win32 = parent};
   CHECK(g->create(p,window.api,false) && g->set_parent(p,&window) && g->show(p),"attach");
   HWND child = GetWindow(parent,GW_CHILD);
   View *v = (View *)GetWindowLongPtrW(child,GWLP_USERDATA);
   HDC dc = GetDC(child);
   CHECK(v && dc && v->width == MT_GUI_W && v->height == MT_GUI_H,"initial size");
   Platform *platform = v->platform;
   /* Check a range of DPI ratios and the possible one-pixel error
    * when rounding two corners in opposite directions. */
   PixelExtent native = {MT_GUI_W,MT_GUI_H};
   for (int dpi = 96; dpi <= 288; ++dpi) {
      LONG w = MulDiv(MT_GUI_W,dpi,96), h = MulDiv(MT_GUI_H,dpi,96);
      for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy) {
         PixelExtent actual = displayPixels(native,w+dx,h+dy,96);
         CHECK(actual.w == (UINT)w && actual.h == (UINT)h,"rounding at %d DPI (%d,%d)",dpi,dx,dy);
      }
   }
   /* Capture the true 125% rendering on a native-size child. */
   CHECK(g->set_size(p,W,H),"set reference size");
   repaint(v,dc,false);
   CHECK(!platform->presenter.device && platform->buffer.data,"native presentation");
   GdiFlush();
   memcpy(reference,platform->buffer.data,sizeof reference);
   CHECK(g->set_size(p,MT_GUI_W,MT_GUI_H),"restore 96-DPI size");
   virtualScale = 1.25;
   CHECK(openPresenter(&platform->presenter,child,D3D_DRIVER_TYPE_WARP),"start DirectComposition with WARP");
   repaint(v,dc,false);
   CHECK(transfers == 1 && platform->presenter.surface,"expected a committed physical texture");
   CHECK(!compare("virtualized vs native"),"physical pixels");
   CHECK(v->width == MT_GUI_W && v->height == MT_GUI_H,"host dimensions changed");
   for (int i = 1; i < argc; ++i) compareFile(argv[i]);
   virtualScale = 1;
   repaint(v,dc,false);
   CHECK(!platform->presenter.device && samePixels(platform->buffer.pixels,native),"back to native display");
   /* Negative control. A host stretching the 96-DPI rendering to 125%
    * with linear filtering must fail the exact-image comparison. */
   GdiFlush();
   const uint32_t *src = platform->buffer.data;
   for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
      double u = fmax(0,fmin(MT_GUI_W-1,(x+0.5)/1.25-0.5));
      double t = fmax(0,fmin(MT_GUI_H-1,(y+0.5)/1.25-0.5));
      int a = (int)u, b = (int)t, c = (int)ceil(u), d = (int)ceil(t);
      uint32_t color = 0;
      for (int k = 0; k < 24; k += 8) {
         double i = (src[b*MT_GUI_W+a] >> k)&255, j = (src[b*MT_GUI_W+c] >> k)&255;
         double m = (src[d*MT_GUI_W+a] >> k)&255, n = (src[d*MT_GUI_W+c] >> k)&255;
         double top = i+(j-i)*(u-a), bottom = m+(n-m)*(u-a);
         color |= (uint32_t)lround(top+(bottom-top)*(t-b)) << k;
      }
      reference[y][x] = color;
   }
   CHECK(compare("intentionally enlarged (negative control)") > 20000,"undetected bitmap stretch");
   ReleaseDC(child,dc);
   g->destroy(p);
   DestroyWindow(parent);
   SetThreadDpiAwarenessContext(previous);
   p->destroy(p);
   clap_entry.deinit();
   CHECK(clean_settings(),"clean display settings");
   puts("PASS virtualized Windows display at 125%, native fallback and scale rounding");
   return 0;
}
