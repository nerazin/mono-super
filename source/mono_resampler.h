/* Stereo sample-rate conversion with a windowed sinc.
 * SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define HISTORY 4096        /* resampler input ring */
#define PHASES 128
typedef struct { double x[2]; } Frame;
typedef struct {
   float *kernel;
   Frame history[HISTORY];
   double ratio, offset;   /* output n is the input at n x ratio - offset */
   int half, taps;
   int64_t last, last_nonzero;
   uint64_t index;
} Resampler;

static bool rs_prepare(Resampler *r, double from, double to) {
   r->ratio = from / to;
   r->offset = 0;
   r->half = (int)ceil(40.0 * fmax(1.0, r->ratio));
   r->taps = 2 * r->half;
   if (r->taps + 2 >= HISTORY) return false;
   r->kernel = calloc((size_t)(PHASES + 1) * r->taps, sizeof(float));
   if (!r->kernel) return false;
   const double cutoff = 0.95 * fmin(1.0, to / from), pi = 3.14159265358979323846;
   for (int p = 0; p <= PHASES; ++p) {
      float *k = r->kernel + (size_t)p * r->taps;
      double sum = 0.0;
      for (int i = 0; i < r->taps; ++i) {
         const double d = (double)(i - r->half + 1) - (double)p / PHASES, x = d / r->half, u = pi * cutoff * d;
         const double window = fabs(x) <= 1.0 ? 0.42 + 0.5 * cos(pi * x) + 0.08 * cos(2.0 * pi * x) : 0.0;
         k[i] = (float)(cutoff * (fabs(u) < 1e-14 ? 1.0 : sin(u) / u) * window);
         sum += k[i];
      }
      for (int i = 0; i < r->taps; ++i) k[i] /= (float)sum;
   }
   return true;
}
static void rs_reset(Resampler *r) {
   memset(r->history, 0, sizeof r->history);
   r->last = r->last_nonzero = -1;
   r->index = 0;
}
static void rs_push(Resampler *r, Frame f) {
   r->history[(size_t)(++r->last) & (HISTORY - 1)] = f;
   if (f.x[0] != 0 || f.x[1] != 0) r->last_nonzero = r->last;
}
static double rs_pos(const Resampler *r) { return (double)r->index * r->ratio - r->offset; }
static bool rs_ready(const Resampler *r) { return (int64_t)floor(rs_pos(r)) + r->half <= r->last; }
static Frame rs_pop(Resampler *r) {
   const double pos = rs_pos(r);
   r->index++;
   const int64_t base = (int64_t)floor(pos);
   /* Empty inputs and unused buses still advance on the same timeline.
    * Retain the entire FIR tail, including the fractional phase at its end. */
   const int64_t first = base - r->half + 1;
   if (r->last_nonzero < 0 || first > r->last_nonzero) return (Frame){{0, 0}};
   const double pp = (pos - floor(pos)) * PHASES;
   const int phase = (int)fmin(PHASES - 1, (int)pp);
   const float *a = r->kernel + (size_t)phase * r->taps, *b = a + r->taps;
   Frame out = {{0, 0}};
   for (int i = 0; i < r->taps; ++i) {
      const int64_t at = base - r->half + 1 + i;
      if (at < 0) continue;
      const Frame *f = &r->history[(size_t)at & (HISTORY - 1)];
      const double w = a[i] + (b[i] - a[i]) * (pp - phase);
      for (int c = 0; c < 2; ++c) out.x[c] += f->x[c] * w;
   }
   return out;
}
