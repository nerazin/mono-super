/* Drawing in design coordinates. The native canvas supplies paths, ellipses and text.
 * SPDX-License-Identifier: GPL-3.0-only */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
typedef struct { double x, y; } Point;
typedef struct { Point origin; struct { double width, height; } size; } Rect;
static Point point(double x, double y) { return (Point){x,y}; }
static Rect rect(double x, double y, double w, double h) { return (Rect){{x,y},{w,h}}; }
static double minX(Rect r) { return r.origin.x; }
static double minY(Rect r) { return r.origin.y; }
static double midX(Rect r) { return minX(r) + r.size.width / 2; }
static double midY(Rect r) { return minY(r) + r.size.height / 2; }
static double maxX(Rect r) { return minX(r) + r.size.width; }
static double maxY(Rect r) { return minY(r) + r.size.height; }
static Rect inset(Rect r, double x, double y) { return rect(minX(r)+x, minY(r)+y, r.size.width-2*x, r.size.height-2*y); }
static Rect shiftRect(Rect r, double x, double y) { return rect(minX(r)+x, minY(r)+y, r.size.width, r.size.height); }
static Rect unite(Rect a, Rect b) {
   const double x = fmin(minX(a),minX(b)), y = fmin(minY(a),minY(b));
   return rect(x, y, fmax(maxX(a),maxX(b))-x, fmax(maxY(a),maxY(b))-y);
}
static bool contains(Point p, Rect r) { return p.x >= minX(r) && p.x < maxX(r) && p.y >= minY(r) && p.y < maxY(r); }
static bool equalPoint(Point a, Point b) { return a.x == b.x && a.y == b.y; }
typedef struct { unsigned rgb; double a; } Ink;
static Ink C(unsigned rgb, double alpha) { return (Ink){rgb,alpha}; }
typedef enum { REGULAR, MEDIUM, SEMI, BOLD } Weight;
typedef enum { LEFT, CENTER, RIGHT } Align;
typedef struct Platform Platform;
typedef struct {
   void *native;
   double alpha, saved, width;
   Ink ink;
   int n;
   struct { Point p; bool start; } path[1200];
} Canvas;
static void setAlpha(Canvas *c, double a) { c->alpha = a; }
static void saveAlpha(Canvas *c) { c->saved = c->alpha; }
static void restoreAlpha(Canvas *c) { c->alpha = c->saved; }
static void setWidth(Canvas *c, double w) { c->width = w; }
static void setInk(Canvas *c, Ink ink) { c->ink = ink; }
static void startPath(Canvas *c) { c->n = 0; }
static void addPoint(Canvas *c, Point p, bool start) {
   if ((size_t)c->n >= sizeof(c->path) / sizeof(*c->path)) return;
   c->path[c->n].start = start || c->n == 0;
   c->path[c->n++].p = p;
}
static void moveTo(Canvas *c, double x, double y) { addPoint(c, point(x,y), true); }
static void lineTo(Canvas *c, double x, double y) { addPoint(c, point(x,y), false); }
static void renderPath(Canvas *c, bool fill);
static void paintRect(Canvas *c, Rect r);
static void renderOval(Canvas *c, Rect r, bool fill, bool dash);
static void drawText(Canvas *c, const char *s, Rect r, double size, Weight w, Ink ink, Align align);
static void strokePath(Canvas *c) { if (c->n > 1) renderPath(c, false); startPath(c); }
static void fillPath(Canvas *c) { if (c->n > 1) renderPath(c, true); startPath(c); }
static void fillOval(Canvas *c, Rect r) { renderOval(c, r, true, false); }
static void strokeOval(Canvas *c, Rect r) { renderOval(c, r, false, false); }
static void circleOutline(Canvas *c, Rect r, bool dash) { renderOval(c, r, false, dash); }
static void addArc(Canvas *c, Point o, double r, double a, double b, bool start) {
   int steps = (int)fmin(160, ceil(fabs(b-a) * sqrt(fabs(r)*2))) + 1;
   for (int i = 0; i <= steps; ++i) {
      double t = a + (b-a)*i/steps;
      addPoint(c, point(o.x + r*cos(t),o.y + r*sin(t)), start && !i);
   }
}
static void roundPath(Canvas *c, Rect r, double radius) {
   const double d = fmin(radius, 0.5*fmin(r.size.width,r.size.height)), q = M_PI/2;
   startPath(c);
   addArc(c, point(maxX(r)-d, minY(r)+d), d, -q, 0, true);
   addArc(c, point(maxX(r)-d, maxY(r)-d), d, 0, q, false);
   addArc(c, point(minX(r)+d, maxY(r)-d), d, q, 2*q, false);
   addArc(c, point(minX(r)+d, minY(r)+d), d, 2*q, 3*q, false);
   lineTo(c, maxX(r)-d, minY(r));
}
static void fillRound(Canvas *c, Rect r, double radius, Ink ink) {
   if (r.size.width <= 0 || r.size.height <= 0) return;
   setInk(c,ink);
   if (!radius) { paintRect(c,r); return; }
   roundPath(c,r,radius);
   fillPath(c);
}
static void strokeRound(Canvas *c, Rect r, double radius, double width, Ink ink) {
   if (r.size.width < width || r.size.height < width) return;
   setInk(c,ink);
   setWidth(c,width);
   roundPath(c,inset(r,width/2,width/2),radius);
   strokePath(c);
}
static double knobAngle(double f) { return (135.0 + 270.0 * f) * M_PI / 180.0; }
static void arc(Canvas *c, Point o, double r, double f0, double f1, double width, Ink ink) {
   setInk(c,ink);
   setWidth(c,width);
   startPath(c);
   addArc(c,o,r,knobAngle(fmin(f0,f1)),knobAngle(fmax(f0,f1)),true);
   strokePath(c);
}
static void dot(Canvas *c, Point o, double r, double f, double size, Ink ink) {
   const double a = knobAngle(f);
   setInk(c,ink);
   fillOval(c,rect(o.x + r*cos(a) - size, o.y + r*sin(a) - size, 2*size, 2*size));
}
