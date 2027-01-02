/* Back just the animated controls. Each update restores their clean
 * background and draws the controls whose signatures changed. A change
 * to anything else invalidates the background, including a DPI change.
 * SPDX-License-Identifier: GPL-3.0-only */
typedef struct {
   size_t offset, start, bytes;
   int lines;
} MotionPart;
typedef struct {
   uint8_t *data;
   size_t capacity;
   MotionPart part[MOTION_COUNT];
   PixelExtent pixels;
   bool valid;
} MotionRows;
static bool prepareMotion(View *v, MotionRows *r, PixelExtent size) {
   Rect boxes[MOTION_COUNT] = {0};
   for (int i = 0; i < v->n; ++i) {
      const Ctl *c = &v->c[i];
      int k = motionPart(c);
      if (k < 0 || !ui_visible(v,c)) continue;
      boxes[k] = boxes[k].size.width ? unite(boxes[k],c->r) : c->r;
   }
   size_t used = 0;
   double sx = (double)size.w/MT_GUI_W, sy = (double)size.h/MT_GUI_H;
   for (int k = 0; k < MOTION_COUNT; ++k) {
      Rect box = inset(boxes[k],-2,-4);  /* include outlines and dB labels */
      if (!boxes[k].size.width) { r->part[k] = (MotionPart){0}; continue; }
      int x = MAX(0,(int)floor(minX(box)*sx)), y = MAX(0,(int)floor(minY(box)*sy));
      int w = MIN((int)size.w,(int)ceil(maxX(box)*sx))-x;
      int h = MIN((int)size.h,(int)ceil(maxY(box)*sy))-y;
      if (w < 1 || h < 1) return false;
      r->part[k] = (MotionPart){used,4*((size_t)y*size.w+x),4*(size_t)w,h};
      used += 4*(size_t)w*h;
   }
   if (used > r->capacity) {
      uint8_t *p = realloc(r->data,used);
      if (!p) return false;
      r->data = p;
      r->capacity = used;
   }
   r->pixels = size;
   return true;
}
static void motionRows(MotionRows *r, PixelBuffer *b, bool save, unsigned changes) {
   GdiFlush();
   for (int k = 0; k < MOTION_COUNT; ++k) {
      if (!(changes & (1u << k))) continue;
      MotionPart a = r->part[k];
      for (int y = 0; y < a.lines; ++y) {
         uint8_t *image = (uint8_t *)b->data + a.start + (size_t)y*b->pixels.w*4;
         uint8_t *cached = r->data + a.offset + y*a.bytes;
         if (save) memcpy(cached,image,a.bytes);
         else memcpy(image,cached,a.bytes);
      }
   }
}
static void drawMotion(View *v, Canvas *g, unsigned changes) {
   v->canvas = g;
   g->alpha = g->width = 1;
   for (int i = 0; i < v->n; ++i) {
      int k = motionPart(&v->c[i]);
      if (k >= 0 && (changes & (1u << k)) && ui_visible(v,&v->c[i])) ui_drawCtl(v,i,g);
   }
   v->canvas = NULL;
}
