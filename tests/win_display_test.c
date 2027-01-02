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
/* These checks also run without a DirectComposition device. */
static void check_keys(View *v) {
   HWND h = v->platform->window;
   CHECK(v->keys && !v->field && !v->panel.mode,"initial capture");
   winFocus(v,true);
   CHECK(!keyCode(VK_F1,0) && !keyCode(VK_F12,0) && !keyCode(VK_INSERT,0),"function or system key became text");
   CHECK(!winKey(v,'J',KEY_CTRL,true,false,false,0) && !winKey(v,kSpace,0,true,false,false,0),"host shortcut");
   const int keys[] = {'J','K','L','Z','X','C','V','B','N','M',VK_OEM_COMMA,VK_OEM_PERIOD,VK_OEM_1};
   for (unsigned i = 0; i < sizeof keys/sizeof *keys; ++i) {
      int key = keyCode(keys[i],0);
      SendMessageW(h,WM_KEYDOWN,keys[i],1);
      CHECK(key && v->platform->pressed[key] == KEY_RESERVED,"native key leaked %d",keys[i]);
      SendMessageW(h,WM_KEYUP,keys[i],1);
      CHECK(!v->platform->pressed[key] && !v->heldKey,"stale held key %d",keys[i]);
   }
   for (int i = 0; i < 4; ++i) {
      int slash = i < 2 ? VK_OEM_2 : VK_DIVIDE;
      SendMessageW(h,WM_KEYDOWN,slash,1);
      SendMessageW(h,WM_KEYDOWN,slash,(1u<<30)|1);
      SendMessageW(h,WM_KEYUP,slash,1);
      CHECK(v->keys == (i%2 != 0),"native toggle or repeat %d",i);
      if (!v->keys) CHECK(!winKey(v,'J',0,true,false,false,0),"J claimed with capture off");
   }
   SendMessageW(h,WM_KEYDOWN,'K',1);
   winFocus(v,false);
   CHECK(!v->platform->pressed['K'] && !winKey(v,'K',0,true,false,false,0),"key retained without focus");
   puts("PASS native typing keys, capture on/off, repeats and focus loss");
}
static void check_wheel(void) {
   WinWheel wheel = {0};
   CHECK(wheelMotion(&wheel,1,1,1,true) == 1,"first detent");
   for (int i = 1; i < 10; ++i) {
      double m = wheelMotion(&wheel,1+.03*i,1,1,true);
      CHECK(m == (i < 5 ? i+1 : 5),"wheel ramp %d %g",i,m);
   }
   CHECK(wheelMotion(&wheel,1.3,1,-1,true) == -1,"reverse");
   CHECK(wheelMotion(&wheel,1.31,2,-1,true) == -1,"control change");
   CHECK(wheelMotion(&wheel,1.32,2,-1,false) == -1,"fine");
   CHECK(wheelMotion(&wheel,1.33,2,-1,true) == -1,"fine to fast");
   CHECK(wheelMotion(&wheel,2,2,-1,true) == -1,"idle");
   double sum = 0;
   for (int i = 0; i < 120; ++i) sum += wheelMotion(&wheel,3+.002*i,3,1.0/120,true);
   CHECK(fabs(sum-1) < 1e-10,"fractional motion %g",sum);
   CHECK(!wheelMotion(&wheel,3.3,3,-.05,true) && wheelMotion(&wheel,3.31,3,.1,true) == .1,"bounce");
   CHECK(!wheelMotion(&wheel,3.32,3,-.1,true) && fabs(wheelMotion(&wheel,3.33,3,-.1,true)+.2) < 1e-10,"reverse travel");
   CHECK(!wheelMotion(&wheel,4,0,NAN,true),"invalid wheel");
}
static void check_frame(View *v, PixelExtent size, bool focused) {
   const uint32_t *pixels = v->platform->buffer.data;
   GdiFlush();
   const unsigned n = MAX(1,(unsigned)lround((double)size.h/MT_GUI_H));
   for (unsigned y = 0; y < size.h; ++y) {
      for (unsigned x = 0; x < size.w; ++x) {
         if (x >= n && y >= n && x < size.w-n && y < size.h-n) continue;
         uint32_t rgb = pixels[(size_t)y*size.w+x] & 0xffffff;
         bool lit = (rgb >> 16) >= 112 && ((rgb >> 8)&255) >= 112 && (rgb&255) >= 112;
         CHECK(focused ? lit : rgb == BG,"focus %d at %ux%u pixel %u,%u is %06x",focused,size.w,size.h,x,y,rgb);
      }
   }
}
/* The old frame must remain intact until the new one can be shown.
 * Also check the composition surface when the Windows WARP test runs. */
static void check_switches(const clap_plugin_t *instrument, View *v, HWND child, HDC dc) {
   Platform *platform = v->platform;
   winFocus(v,true);
   ui_setKeys(v,false);
   v->meter[3][0] = .37;
   repaint(v,dc,false);
   const PixelBuffer before = platform->buffer;
   const Presenter presentation = platform->presenter;
   size_t bytes = (size_t)before.pixels.w*before.pixels.h*4;
   void *copy = malloc(bytes);
   CHECK(copy && before.data && v->track == 0,"initial frame for track switch");
   for (int i = 1; i <= SU_TRACKS; ++i) {
      int next = i%SU_TRACKS;
      MtUi *old = v->ui;
      GdiFlush();
      memcpy(copy,before.data,bytes);
      mt_ui_show_track(v->p,next,-1);
      instrument->on_main_thread(instrument);
      CHECK((View *)GetWindowLongPtrW(child,GWLP_USERDATA) == v && v->platform == platform &&
            v->track == next && mt_ui_track(v->p) == next,"window changed or stale track %d",next);
      CHECK(v->focused && !v->keys && !atomic_load(&old->learn_input) && atomic_load(&v->ui->learn_input),
            "keyboard focus or MIDI learning did not follow track %d",next);
      CHECK(v->meter[3][0] == .37 && v->dirty && !platform->rows.valid,"meter reset or stale animation cache");
      CHECK(platform->buffer.image == before.image && platform->buffer.data == before.data &&
            !memcmp(copy,before.data,bytes),"previous frame discarded before repaint");
      repaint(v,dc,false);
      GdiFlush();
      CHECK(platform->buffer.image == before.image && platform->buffer.data == before.data &&
            platform->presenter.device == presentation.device && platform->presenter.surface == presentation.surface &&
            memcmp(copy,before.data,bytes),"backing store changed or new controls missing");
      check_frame(v,before.pixels,true);
   }
   free(copy);
   ui_setKeys(v,true);
   winFocus(v,false);
   memset(v->meter,0,sizeof v->meter);
   puts("PASS six track switches, continuous backing image, meters and keyboard routing");
}
static void check_motion(View *v) {
   Platform *p = v->platform;
   const PixelExtent sizes[] = {{684,276},{1026,414},{1283,518},{1368,552},{1710,690},{2052,828}};
   for (unsigned i = 0; i < sizeof sizes/sizeof *sizes; ++i) {
      PixelExtent size = sizes[i];
      size_t bytes = (size_t)size.w*size.h*4;
      void *copy = malloc(bytes);
      winFocus(v,true);
      ui_setKeys(v,false);
      CHECK(copy && paintBuffer(v,size) && p->rows.valid,"initial backing pixels");
      check_frame(v,size,true);
      ui_setKeys(v,true);
      CHECK(paintBuffer(v,size),"capture on frame");
      check_frame(v,size,true);
      for (int frame = 0; frame < 7; ++frame) {
         if (frame < 3) {
            v->animate = ~0u;
            atomic_store(&v->ui->step,frame == 2 ? 15 : frame*7);
            for (int j = 0; j < 3; ++j) v->seenPos[j] = (j*360531+frame*1058109)%8388608;
            for (int t = 0; t < 6; ++t) {
               v->meter[t][0] = frame == 1 ? 1 : .16*t;
               v->meter[t][1] = frame == 2 ? 0 : .12*(6-t);
            }
         } else if (frame == 3) {
            v->animate = 1u << motionPart(&(Ctl){.kind=C_TAB,.id=1});
            v->seenPos[1] = 6524932;
         } else if (frame == 4 || frame == 6) {
            v->animate = 1u << motionPart(&(Ctl){.kind=C_METER,.id=3});
            v->meter[3][0] = frame == 4 ? .89 : 0;
            v->meter[3][1] = frame == 4 ? 1 : 0;
         } else {
            v->animate = (1u << motionPart(&(Ctl){.kind=C_PAGE,.id=0})) |
                         (1u << motionPart(&(Ctl){.kind=C_PAD,.id=15})) |
                         (1u << motionPart(&(Ctl){.kind=C_PAD,.id=0}));
            atomic_store(&v->ui->step,0);
         }
         CHECK(!v->dirty && paintBuffer(v,size),"motion redraw");
         check_frame(v,size,true);
         GdiFlush();
         memcpy(copy,p->buffer.data,bytes);
         v->dirty = true;
         CHECK(paintBuffer(v,size),"full redraw");
         GdiFlush();
         CHECK(!memcmp(copy,p->buffer.data,bytes),"stale pixels at %ux%u, frame %d",size.w,size.h,frame);
      }
      winFocus(v,false);
      CHECK(paintBuffer(v,size),"focus loss");
      check_frame(v,size,false);
      free(copy);
   }
   atomic_store(&v->ui->step,-1);
   memset(v->meter,0,sizeof v->meter);
   memset(v->seenPos,0,sizeof v->seenPos);
   v->dirty = true;
   puts("PASS focus frame on all four edges at six sizes, wheel ramps, reversal, partial deltas and 42 partial vs full repaints");
}
static void idle(const clap_host_t *h) { (void)h; }
static const void *none(const clap_host_t *h, const char *id) { (void)h; (void)id; return NULL; }
static const clap_host_t host = {CLAP_VERSION_INIT,NULL,"Display tests","Independent DSP",MT_REPO,MT_VERSION,none,idle,idle,idle};
int main(int argc, char **argv) {
   CHECK(temporary_settings() && clap_entry.init(""),"initialize");
   const clap_plugin_factory_t *f = clap_entry.get_factory(CLAP_PLUGIN_FACTORY_ID);
   const clap_plugin_t *p = f->create_plugin(f,&host,MT_CLAP_ID);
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
   if (argc == 2 && !strcmp(argv[1],"--raster")) {
      check_keys(v);
      check_switches(p,v,child,dc);
      check_wheel();
      check_motion(v);
      goto cleanup;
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
   check_switches(p,v,child,dc);
   CHECK(platform->presenter.surface && transfers == 8,"lost DirectComposition during track changes");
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
   puts("PASS virtualized Windows display at 125%, native fallback and scale rounding");
cleanup:
   ReleaseDC(child,dc);
   g->destroy(p);
   DestroyWindow(parent);
   SetThreadDpiAwarenessContext(previous);
   p->destroy(p);
   clap_entry.deinit();
   CHECK(clean_settings(),"clean display settings");
   return 0;
}
