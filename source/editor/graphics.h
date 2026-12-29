/* Machine glyphs and LFO displays. SPDX-License-Identifier: GPL-3.0-only */
typedef struct { Rect area; int wave; const int8_t *rnd; LfoGate gate; } Curve;
static Point curvePoint(Curve c, double x) {
   Rect g = c.area;
   return point(minX(g) + x*g.size.width, midY(g) - (g.size.height/2 - 1.5)*lfoLevel(c.gate,c.wave,x,c.rnd));
}
static Ink blend(Ink a, unsigned b, double x) {
   unsigned rgb = 0;
   for (int i = 0; i <= 16; i += 8)
      rgb |= (unsigned)lround(((a.rgb >> i) & 255)*(1-x) + ((b >> i) & 255)*x) << i;
   return C(rgb, a.a);
}
static void drawLfoWave(Canvas *c, Curve at, double fast, Ink ink) {
   const Rect g = at.area;
   const LfoGate gate = at.gate;
   const double mid = midY(g);
   setWidth(c,1);
   setInk(c,C(MUTED,0.5));
   startPath(c);
   moveTo(c,minX(g),mid);
   lineTo(c,maxX(g),mid);
   strokePath(c);
   bool gap = gate.closed;
   double edge = gate.part ? gate.first : 2;
   moveTo(c,minX(g),gap ? mid : curvePoint(at,0).y);
   for (int i = 1; i <= 104; ++i) {
      const double x = fmin((double)i / 104, 0.9999);
      if (edge <= x) {
         const Point p = curvePoint(at,gap ? edge : nextafter(edge,0));
         lineTo(c,p.x,gap ? mid : p.y);
         lineTo(c,p.x,gap ? p.y : mid);
         gap = !gap;
         edge += gate.part;
      }
      const Point p = curvePoint(at,x);
      lineTo(c,p.x,gap ? mid : p.y);
   }
   if (gate.part) {
      int n = c->n;
      lineTo(c,maxX(g),mid);
      lineTo(c,minX(g),mid);
      setInk(c,C(PLUME,0.32));
      renderPath(c,true);
      c->n = n;
   }
   if (fast > 0) {
      setWidth(c,3.5);
      setInk(c,C(FAST,0.3*fast));
      renderPath(c,false);
   }
   setWidth(c,gate.part ? 1.25 : 1.5);
   setInk(c,blend(ink,FAST,fast));
   strokePath(c);
}
/* The outline drops to zero at halfway. HALF stops on the tip just
 * before that drop, so take the left limit only for the dot and trail. */
static void drawLfoDot(Canvas * ctx, Curve at, double x, double hz, double trail, unsigned face, bool rampStop) {
   if (rampStop) x = nextafter(0.5, 0);
   const Point p = curvePoint(at, x);
   setInk(ctx, C(face, 1));
   fillOval(ctx, rect(p.x - 3.75, p.y - 3.75, 7.5, 7.5));
   if (trail > 0) {
      const double tail = fmin(fmax(0.1 + hz * 0.12, 0.1), 0.45);
      enum { K = 12, T = 36 };
      Point q[T + 1];
      double qx[T + 1];
      for (int j = 0; j <= T; ++j) {
         qx[j] = x - tail * (1 - (double)j / T);
         if (qx[j] < 0) qx[j] += 1;
         q[j] = curvePoint(at, qx[j]);
      }
      for (int i = 0; i < K; ++i) {
         startPath(ctx);
         const int start = i * T / K;
         for (int j = start; j <= T; ++j)
            if (j == start || qx[j] < qx[j - 1]) moveTo(ctx, q[j].x, q[j].y);
            else lineTo(ctx, q[j].x, q[j].y);
         setWidth(ctx, 1 + 3.5 * i / K);
         setInk(ctx, C(PLUME, 0.16 * trail));
         strokePath(ctx);
      }
   }
   setInk(ctx, C(VALUE, 1));
   fillOval(ctx, rect(p.x - 2.5, p.y - 2.5, 5, 5));
}

static double phaser(double x) {
   double y = 2.5;
   for (int k = 0; k < 3; ++k) y += 11.5 * exp(-pow((x - 0.18 - 0.32 * k) / 0.035, 2));
   return y;
}
static void drawIcon(Canvas *g, int machine, Point o, Ink color) {
   startPath(g);
   setInk(g, color);
#define m(px,py) moveTo(g,o.x+(px),o.y+(py))
#define l(px,py) lineTo(g,o.x+(px),o.y+(py))
#define ring(px,py,r) addArc(g,point(o.x+(px),o.y+(py)),r,0,2*M_PI,true)
#define curve(expr) do { for (int i=0; i<=78; ++i) { const double x=i/78.0; addPoint(g,point(o.x+i/3.0,o.y+(expr)),i==0); } } while (0)
   double width = 1.5;
   switch (machine) {
   case 0: curve(8 - 6 * sin(2 * M_PI * x)); break;   /* GND SIN */
   case 1: {                                                                  /* GND NOIS */
      static const double n[14] = {8, 4, 11, 2, 9, 14, 5, 12, 1, 10, 6, 15, 3, 8};
      for (int i = 0; i < 14; ++i) if (i) l(2 * i, n[i]); else m(0, n[0]);
      break;
   }
   case 2: m(0, 14); l(13, 2); l(13, 14); l(26, 2); l(26, 14); break;         /* SWAVE SAW */
   case 3:                                                                    /* SWAVE PULS */
      m(0, 14); l(0, 2); l(4, 2); l(4, 14); l(13, 14); l(13, 2); l(17, 2); l(17, 14); l(26, 14);
      break;
   case 4:                                                                    /* SWAVE ENS: a chord of waves */
      for (int k = 0; k < 3; ++k) curve(3 + 5 * k - 1.8 * sin(2 * M_PI * (2 + k) * x));
      break;
   case 5: case 6: case 7: {   /* FM+ STAT, PAR, DYN: one operator of STAT (1) and DYN (2) feeds itself back; DYN's 1 has envelopes */
      const int ops = machine == 6 ? 3 : 2;
      for (int k = 0; k < ops; ++k) {
         const double y = ops == 3 ? 2 + 6 * k : 4 + 8 * k;
         ring(7, y, 2);
         if ((machine == 5 && k == 0) || (machine == 7 && k == 1)) ring(3, y, 2);
         m(9, y);
         if (machine == 7 && k == 0) {
            for (int i = 1; i <= 12; ++i) {
               double t = i / 12.0, s = 1-t;
               l(s*s*s*9+3*s*s*t*12+3*s*t*t*20+t*t*t*21,4-15*s*t);
            }
         }
         else l(18, 8);
      }
      fillOval(g, rect(o.x+17.5, o.y+4, 8, 8));
      width = 1.2;
      break;
   }
   case 8: m(1, 8); l(25, 8); m(20, 3.5); l(25, 8); l(20, 12.5); break;       /* FX THRU */
   case 9:                                                                    /* FX REVERB: echoes dying away */
      for (int k = 0; k < 9; ++k) { m(1 + 3 * k, 15); l(1 + 3 * k, 15 - 14 * exp(-k / 3.0)); }
      break;
   case 10:                                                                   /* FX CHORUS: the sound's three moving copies */
      for (int k = 0; k < 3; ++k) curve(8 - 6 * sin(2 * M_PI * (x - 0.11 * (k - 1))));
      width = 1.1;
      break;
   case 11: m(1, 1); l(1, 15); l(25, 15); m(1, 15); l(12, 5); l(25, 2.5); break;   /* FX DYNAMIX: out against in */
   case 12: m(0, 8); l(6.5, 8); ring(13, 8, 6.5); m(19.5, 8); l(26, 8); m(10, 5); l(16, 11); m(16, 5); l(10, 11); break;   /* FX RINGMOD */
   case 13:                                                                   /* FX PHASER: six all-pass stages, three notches */
      curve(phaser(x));
      break;
   case 14: curve(14.5 - 12.5 / (1 + 12 * pow(sin(4 * M_PI * (x - 0.125)), 2))); break;   /* FX FLANGER: a comb's peaks */
   case 15:                                                                   /* VO-6: a voice's formants */
      curve(14 - 11.5 * exp(-pow((x - 0.2) / 0.08, 2)) - 8 * exp(-pow((x - 0.52) / 0.07, 2)) - 4.5 * exp(-pow((x - 0.82) / 0.06, 2)));
      break;
   case 16: m(0, 14); l(0, 2); l(3, 2); l(3, 14); l(9, 14); l(9, 2); l(15, 2); l(15, 14); l(18, 14); l(18, 2); l(26, 2); l(26, 14); break;   /* SID 6581: a pulse whose width moves */
   case 17: curve(8 - 4 * sin(2 * M_PI * x) - 2.5 * sin(6 * M_PI * x)); break;   /* DPRO WAVE: one cycle of a waveform */
   case 18:                                                                   /* DPRO BBOX: a drum's hit */
      curve(8 - 7 * exp(-4 * x) * sin(2 * M_PI * 7 * x));
      break;
   case 19:                                                                   /* DPRO DDRW: two waveforms */
      curve(4.5 - 3 * sin(2 * M_PI * x) - 1.2 * sin(6 * M_PI * x));
      curve(11.5 - 3 * sin(2 * M_PI * x) + 1.2 * sin(4 * M_PI * x));
      break;
   case 20:                                                                   /* DPRO DENS: a chord of waveforms */
      for (int k = 0; k < 3; ++k) curve(3 + 5 * k - 1.3 * sin(2 * M_PI * (2 + k) * x) - 0.8 * sin(6 * M_PI * (2 + k) * x));
      break;
   case 21: m(0, 8); l(26, 8); break;                                         /* GND GND: nothing */
   }
#undef m
#undef l
#undef ring
#undef curve
   setWidth(g,width);
   strokePath(g);
}
